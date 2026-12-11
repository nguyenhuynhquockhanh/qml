#include "nguon_du_lieu_can.h"
#include "du_lieu_cum_dong_ho.h"
#include "bo_dem_can.h"
#include "giai_ma_can.h"
#include <QSocketNotifier>

#include <QDebug>
#include <QElapsedTimer>
#include <array>
#include <cerrno>
#include <cstring>
#include <linux/can/raw.h>
#include <linux/can/error.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr int reconnectMs = 2000;
constexpr int receiveCheckMs = 100;
constexpr int silentSocketMs = 2000;
constexpr int staleBrakeMs = 250;
constexpr int staleFastTelemetryMs = 350;
constexpr int motionDisplayHoldMs = 5000;
constexpr int staleFuelCoolantMs = 2500;
constexpr canid_t standardDataFrameMask = CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG;
}

class CanTelemetryWorker final : public QObject
{
    friend class CanTelemetryWorkerTest;
public:
    CanTelemetryWorker(CanSnapshotBuffer *buffer, const QString &interfaceName);
    ~CanTelemetryWorker() override;
    void start();
private:
    void connectSocket();
    void readAvailable();
    void disconnectSocket(const QString &reason);
    void logTimeout(canid_t id, const char *group, int limitMs);
    void recordFrame(const can_frame &frame, bool accepted);
    void serviceReceive();
    void publish() { m_buffer->store(m_model->snapshot()); }
    EcuDataModel m_receiveModel;
    EcuDataModel *m_model;
    CanSnapshotBuffer *m_buffer;
    QString m_interfaceName;
    CanTelemetryDecoder m_decoder;
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnectTimer, m_receiveWatchdog;
    QTimer m_adasBrakeStaleTimer, m_ecmBrakeStaleTimer;
    QTimer m_motionStaleTimer, m_motionDisplayTimer, m_blindStaleTimer, m_turnStaleTimer;
    QTimer m_modeStaleTimer, m_statusStaleTimer;
    QTimer m_fuelStaleTimer, m_coolantStaleTimer;
    QString m_lastError;
    struct RecentFrame {
        canid_t id = 0;
        qint64 receivedAt = -1, acceptedAt = -1;
        quint64 received = 0, rejected = 0;
        can_frame frame = {};
    };
    std::array<RecentFrame, 8> m_recent;
    QElapsedTimer m_receiveClock;
    qint64 m_lastDataAt = -1, m_boundAt = -1, m_lastErrorLogAt = -1000;
    qint64 m_lastFallbackLogAt = -1000;
    quint64 m_errorFrames = 0, m_dataFrames = 0;
};

CanTelemetryWorker::CanTelemetryWorker(
        CanSnapshotBuffer *buffer, const QString &interfaceName)
    : m_receiveModel(this), m_model(&m_receiveModel), m_buffer(buffer),
      m_interfaceName(interfaceName), m_decoder(m_model)
{
    const canid_t ids[] = {0x010, 0x011, 0x021, 0x030, 0x050, 0x051, 0x060, 0x070};
    for (std::size_t i = 0; i < m_recent.size(); ++i)
        m_recent[i].id = ids[i];
    m_reconnectTimer.setParent(this);
    m_reconnectTimer.setInterval(reconnectMs);
    connect(&m_reconnectTimer, &QTimer::timeout,
            this, &CanTelemetryWorker::connectSocket);
    m_receiveWatchdog.setParent(this);
    m_receiveWatchdog.setInterval(receiveCheckMs);
    m_receiveWatchdog.setTimerType(Qt::PreciseTimer);
    connect(&m_receiveWatchdog, &QTimer::timeout,
            this, &CanTelemetryWorker::serviceReceive);

    const auto configureStaleTimer = [this](QTimer &timer, int intervalMs,
                                            void (EcuDataModel::*clear)(),
                                            canid_t id, const char *group) {
        timer.setParent(this);
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(intervalMs);
        connect(&timer, &QTimer::timeout, this, [this, clear, id, group, intervalMs] {
            logTimeout(id, group, intervalMs);
            (m_model->*clear)();
            publish();
        });
    };
    configureStaleTimer(m_adasBrakeStaleTimer, staleBrakeMs, &EcuDataModel::clearAdasBrake, 0x010, "ADAS brake");
    configureStaleTimer(m_ecmBrakeStaleTimer, staleBrakeMs, &EcuDataModel::clearEcmBrake, 0x011, "ECM brake");
    configureStaleTimer(m_motionStaleTimer, staleFastTelemetryMs, &EcuDataModel::markMotionStale, 0x021, "speed/RPM freshness");
    configureStaleTimer(m_motionDisplayTimer, motionDisplayHoldMs, &EcuDataModel::clearMotion, 0x021, "speed/RPM display hold");
    configureStaleTimer(m_blindStaleTimer, staleFastTelemetryMs, &EcuDataModel::clearBlindSpots, 0x030, "proximity");
    configureStaleTimer(m_turnStaleTimer, staleFastTelemetryMs, &EcuDataModel::clearTurnSignals, 0x060, "turn signals");
    configureStaleTimer(m_modeStaleTimer, 500, &EcuDataModel::clearRequestedModes, 0x050, "mode request");
    configureStaleTimer(m_statusStaleTimer, 500, &EcuDataModel::clearAdasStatus, 0x051, "ADAS status");
    configureStaleTimer(m_fuelStaleTimer, staleFuelCoolantMs, &EcuDataModel::clearFuel, 0x070, "fuel");
    configureStaleTimer(m_coolantStaleTimer, staleFuelCoolantMs, &EcuDataModel::clearCoolant, 0x070, "coolant");
}

void CanTelemetryWorker::recordFrame(const can_frame &frame, bool accepted)
{
    const qint64 now = m_receiveClock.elapsed();
    m_lastDataAt = now;
    ++m_dataFrames;
    for (auto &recent : m_recent) {
        if (recent.id != frame.can_id)
            continue;
        recent.receivedAt = now;
        recent.frame = frame;
        ++recent.received;
        if (accepted)
            recent.acceptedAt = now;
        else
            ++recent.rejected;
        break;
    }
}

void CanTelemetryWorker::serviceReceive()
{
    if (m_fd < 0)
        return;
    const qint64 now = m_receiveClock.elapsed();
    const qint64 reference = qMax(m_boundAt, m_lastDataAt);
    const qint64 gap = now - reference;
    if (gap < receiveCheckMs)
        return;

    // Doc nonblocking du phong neu Qt khong bao readable. Gioi han 32 frame/lan
    // nhu duong notifier; khong busy-loop va khong phat frame len CAN.
    const quint64 previous = m_dataFrames;
    readAvailable();
    if (m_fd < 0)
        return;
    if (m_dataFrames != previous) {
        if (gap >= 200 && now - m_lastFallbackLogAt >= 1000) {
            m_lastFallbackLogAt = now;
            qWarning() << "CAN backup read recovered queued data:" << m_interfaceName
                       << "gap_ms=" << gap << "frames=" << m_dataFrames - previous;
        }
        return;
    }
    if (gap >= silentSocketMs) {
        // Socket van bind khong co nghia la dang nhan. Chi mo lai socket doc,
        // khong down/up can0 va khong thay doi listen-only/bitrate.
        disconnectSocket(QStringLiteral("no subscribed CAN data for %1 ms; reopening receive socket").arg(gap));
        connectSocket();
    }
}

void CanTelemetryWorker::logTimeout(canid_t id, const char *group, int limitMs)
{
    const qint64 now = m_receiveClock.elapsed();
    for (const auto &recent : m_recent) {
        if (recent.id != id)
            continue;
        const QByteArray payload(reinterpret_cast<const char *>(recent.frame.data),
                                 qMin(int(recent.frame.can_dlc), CAN_MAX_DLEN));
        // Mot log cho moi lan het han. Khong log theo tung frame CAN.
        qWarning().noquote() << "CAN data expired:" << group
            << "id=" + QString::number(id, 16).rightJustified(3, '0')
            << "limit_ms=" << limitMs
            << "last_rx_ms_ago=" << (recent.receivedAt < 0 ? -1 : now - recent.receivedAt)
            << "last_accepted_frame_ms_ago=" << (recent.acceptedAt < 0 ? -1 : now - recent.acceptedAt)
            << "last_subscribed_data_ms_ago=" << (m_lastDataAt < 0 ? -1 : now - m_lastDataAt)
            << "received=" << recent.received << "rejected=" << recent.rejected
            << "last_dlc=" << recent.frame.can_dlc << "last_payload=" << payload.toHex(' ');
        return;
    }
}

CanTelemetryWorker::~CanTelemetryWorker()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

void CanTelemetryWorker::start()
{
    m_receiveClock.start();
    connectSocket();
    m_reconnectTimer.start();
    m_receiveWatchdog.start();
    qInfo() << "CAN receive recovery enabled: backup check" << receiveCheckMs
            << "ms; silent socket reopen" << silentSocketMs << "ms";
}

void CanTelemetryWorker::connectSocket()
{
    if (m_fd >= 0)
        return;

    const QByteArray name = m_interfaceName.toLocal8Bit();
    const unsigned int index = ::if_nametoindex(name.constData());
    if (!index) {
        const QString error = QString::fromLocal8Bit(std::strerror(errno));
        if (error != m_lastError) {
            m_lastError = error;
            qWarning() << "CAN interface unavailable:" << m_interfaceName << error;
        }
        return;
    }

    const int fd = ::socket(PF_CAN, SOCK_RAW | SOCK_NONBLOCK | SOCK_CLOEXEC,
                            CAN_RAW);
    if (fd < 0) {
        const QString error = QString::fromLocal8Bit(std::strerror(errno));
        if (error != m_lastError) {
            m_lastError = error;
            qWarning() << "Cannot open CAN socket:" << error;
        }
        return;
    }

    // bind() co the thanh cong ca khi can0 dang DOWN. Khong bao ket noi
    // thanh cong roi lap lai connect/disconnect khi Pi chua bat CAN.
    ifreq interface = {};
    std::strncpy(interface.ifr_name, name.constData(), IFNAMSIZ - 1);
    const int flagsResult = ::ioctl(fd, SIOCGIFFLAGS, &interface);
    if (flagsResult < 0 || !(interface.ifr_flags & IFF_UP)) {
        const QString error = flagsResult < 0
                ? QString::fromLocal8Bit(std::strerror(errno))
                : QStringLiteral("CAN interface is down; configure can0 before launching");
        ::close(fd);
        if (error != m_lastError) {
            m_lastError = error;
            qWarning() << "CAN interface unavailable:" << m_interfaceName << error;
        }
        return;
    }

    const can_filter filters[] = {
        { 0x010, standardDataFrameMask },
        { 0x011, standardDataFrameMask },
        { 0x021, standardDataFrameMask },
        { 0x030, standardDataFrameMask },
        { 0x050, standardDataFrameMask },
        { 0x051, standardDataFrameMask },
        { 0x060, standardDataFrameMask },
        { 0x070, standardDataFrameMask }
    };
    // Chi dang ky nhan thong bao loi tu driver, khong gui ACK/frame hay doi mode.
    const can_err_mask_t errorMask = CAN_ERR_MASK;
    if (::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_ERR_FILTER, &errorMask,
                     sizeof(errorMask)) < 0)
        qWarning() << "Cannot subscribe to CAN error notifications:" << std::strerror(errno);
    sockaddr_can address = {};
    address.can_family = AF_CAN;
    address.can_ifindex = int(index);
    if (::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, filters,
                     sizeof(filters)) == 0
            && ::bind(fd, reinterpret_cast<sockaddr *>(&address),
                      sizeof(address)) == 0) {
        m_fd = fd;
        m_boundAt = m_receiveClock.elapsed();
        m_lastError.clear();
        m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated,
                this, &CanTelemetryWorker::readAvailable);
        qInfo() << "CAN socket bound:" << m_interfaceName;
        return;
    }

    const QString error = QString::fromLocal8Bit(std::strerror(errno));
    ::close(fd);
    if (error != m_lastError) {
        m_lastError = error;
        qWarning() << "Cannot bind CAN interface:" << m_interfaceName << error;
    }
}

void CanTelemetryWorker::readAvailable()
{
    for (int i = 0; i < 32; ++i) {
        can_frame frame = {};
        const ssize_t count = ::read(m_fd, &frame, sizeof(frame));
        if (count == ssize_t(sizeof(frame))) {
            if (frame.can_id & CAN_ERR_FLAG) {
                ++m_errorFrames;
                const qint64 now = m_receiveClock.elapsed();
                if (now - m_lastErrorLogAt >= 1000) {
                    m_lastErrorLogAt = now;
                    qWarning().noquote() << "CAN controller error:" << m_interfaceName
                        << "flags=0x" + QString::number(frame.can_id & CAN_ERR_MASK, 16)
                        << "bus_off=" << bool(frame.can_id & CAN_ERR_BUSOFF)
                        << "restarted=" << bool(frame.can_id & CAN_ERR_RESTARTED)
                        << "error_frames=" << m_errorFrames
                        << "data=" << QByteArray(reinterpret_cast<const char *>(frame.data),
                                                 qMin(int(frame.can_dlc), CAN_MAX_DLEN)).toHex(' ');
                }
                continue;
            }
            const auto kind = m_decoder.applyFrame(frame);
            recordFrame(frame, kind != CanTelemetryDecoder::Ignored);
            switch (kind) {
            case CanTelemetryDecoder::Motion:
                m_motionStaleTimer.start();
                m_motionDisplayTimer.start();
                break;
            case CanTelemetryDecoder::AdasBrake:
                m_adasBrakeStaleTimer.start();
                break;
            case CanTelemetryDecoder::EcmBrake:
                m_ecmBrakeStaleTimer.start();
                break;
            case CanTelemetryDecoder::BlindSpots:
                m_blindStaleTimer.start();
                break;
            case CanTelemetryDecoder::TurnSignals:
                m_turnStaleTimer.start();
                break;
            case CanTelemetryDecoder::RequestedMode:
                m_modeStaleTimer.start();
                break;
            case CanTelemetryDecoder::AdasStatus:
                m_statusStaleTimer.start();
                break;
            case CanTelemetryDecoder::Fuel:
                m_fuelStaleTimer.start();
                break;
            case CanTelemetryDecoder::Coolant:
                m_coolantStaleTimer.start();
                break;
            case CanTelemetryDecoder::FuelCoolant:
                m_fuelStaleTimer.start();
                m_coolantStaleTimer.start();
                break;
            case CanTelemetryDecoder::Ignored:
                break;
            }
            if (kind != CanTelemetryDecoder::Ignored) publish();
            continue;
        }
        if (count < 0 && errno == EINTR)
            continue;
        if (count < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return;
        if (count > 0)
            continue;
        const QString reason = count == 0
                ? QStringLiteral("read returned zero bytes")
                : QString::fromLocal8Bit(std::strerror(errno));
        disconnectSocket(reason);
        return;
    }
}

void CanTelemetryWorker::disconnectSocket(const QString &reason)
{
    qWarning() << "CAN telemetry disconnected:" << m_interfaceName << reason;
    m_notifier->setEnabled(false);
    m_notifier->deleteLater();
    m_notifier = nullptr;
    ::close(m_fd);
    m_fd = -1;
    m_motionStaleTimer.stop();
    m_adasBrakeStaleTimer.stop();
    m_ecmBrakeStaleTimer.stop();
    m_blindStaleTimer.stop();
    m_turnStaleTimer.stop();
    m_modeStaleTimer.stop();
    m_statusStaleTimer.stop();
    m_fuelStaleTimer.stop();
    m_coolantStaleTimer.stop();
    // Giu gia tri cuoi tren dong ho qua reconnect. Timer display hold van chay
    // theo moc mau 021 hop le cuoi; khong gia lap lai freshness hoac quang duong.
    m_model->clearConnection();
    publish();
}

CanTelemetrySource::CanTelemetrySource(
        EcuDataModel *model, const QString &interfaceName, QObject *parent)
    : QObject(parent), m_model(model), m_interfaceName(interfaceName),
      m_buffer(new CanSnapshotBuffer)
{
    m_receiveThread.setObjectName(QStringLiteral("CAN receive"));
    m_displayTimer.setInterval(33);
    m_displayTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_displayTimer, &QTimer::timeout, this, [this] {
        EcuDataSnapshot state;
        if (m_buffer->take(state, m_displayRevision)) m_model->applySnapshot(state);
    });
}

CanTelemetrySource::~CanTelemetrySource()
{
    m_displayTimer.stop();
    m_receiveThread.quit();
    m_receiveThread.wait(); // Buffer outlives the receiver.
}

void CanTelemetrySource::start()
{
    if (m_receiveThread.isRunning()) return;
    auto *worker = new CanTelemetryWorker(m_buffer.get(), m_interfaceName);
    worker->moveToThread(&m_receiveThread);
    connect(&m_receiveThread, &QThread::started, worker, [worker] { worker->start(); });
    connect(&m_receiveThread, &QThread::finished, worker, &QObject::deleteLater);
    m_receiveThread.start();
    m_displayTimer.start();
}
