#include "nguon_du_lieu_can.h"
#include "du_lieu_cum_dong_ho.h"

#include <QDebug>
#include <cerrno>
#include <cstring>
#include <linux/can/raw.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
constexpr int reconnectMs = 2000;
constexpr int staleBrakeMs = 250;
constexpr int staleFastTelemetryMs = 350;
constexpr int staleFuelCoolantMs = 2500;
constexpr canid_t standardDataFrameMask = CAN_SFF_MASK | CAN_EFF_FLAG | CAN_RTR_FLAG;
}

CanTelemetrySource::CanTelemetrySource(
        EcuDataModel *model, const QString &interfaceName, QObject *parent)
    : QObject(parent), m_model(model), m_interfaceName(interfaceName),
      m_decoder(model)
{
    m_reconnectTimer.setInterval(reconnectMs);
    connect(&m_reconnectTimer, &QTimer::timeout,
            this, &CanTelemetrySource::connectSocket);

    const auto configureStaleTimer = [this](QTimer &timer, int intervalMs,
                                            void (EcuDataModel::*clear)()) {
        timer.setSingleShot(true);
        timer.setTimerType(Qt::PreciseTimer);
        timer.setInterval(intervalMs);
        connect(&timer, &QTimer::timeout, m_model, clear);
    };
    configureStaleTimer(m_adasBrakeStaleTimer, staleBrakeMs, &EcuDataModel::clearAdasBrake);
    configureStaleTimer(m_ecmBrakeStaleTimer, staleBrakeMs, &EcuDataModel::clearEcmBrake);
    configureStaleTimer(m_motionStaleTimer, staleFastTelemetryMs, &EcuDataModel::clearMotion);
    configureStaleTimer(m_blindStaleTimer, staleFastTelemetryMs, &EcuDataModel::clearBlindSpots);
    configureStaleTimer(m_turnStaleTimer, staleFastTelemetryMs, &EcuDataModel::clearTurnSignals);
    configureStaleTimer(m_modeStaleTimer, 500, &EcuDataModel::clearRequestedModes);
    configureStaleTimer(m_statusStaleTimer, 500, &EcuDataModel::clearAdasStatus);
    configureStaleTimer(m_fuelStaleTimer, staleFuelCoolantMs, &EcuDataModel::clearFuel);
    configureStaleTimer(m_coolantStaleTimer, staleFuelCoolantMs, &EcuDataModel::clearCoolant);
}

CanTelemetrySource::~CanTelemetrySource()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

void CanTelemetrySource::start()
{
    connectSocket();
    m_reconnectTimer.start();
}

void CanTelemetrySource::connectSocket()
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
    sockaddr_can address = {};
    address.can_family = AF_CAN;
    address.can_ifindex = int(index);
    if (::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_FILTER, filters,
                     sizeof(filters)) == 0
            && ::bind(fd, reinterpret_cast<sockaddr *>(&address),
                      sizeof(address)) == 0) {
        m_fd = fd;
        m_lastError.clear();
        m_notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(m_notifier, &QSocketNotifier::activated,
                this, &CanTelemetrySource::readAvailable);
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

void CanTelemetrySource::readAvailable()
{
    for (int i = 0; i < 32; ++i) {
        can_frame frame = {};
        const ssize_t count = ::read(m_fd, &frame, sizeof(frame));
        if (count == ssize_t(sizeof(frame))) {
            switch (m_decoder.applyFrame(frame)) {
            case CanTelemetryDecoder::Motion:
                m_motionStaleTimer.start();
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

void CanTelemetrySource::disconnectSocket(const QString &reason)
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
    m_model->clear();
}
