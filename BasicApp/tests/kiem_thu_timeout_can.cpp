// Socketpair chi mo phong duong nhan; test khong mo CAN va khong phat len bus.
#include "../ma_nguon/nguon_du_lieu_can.cpp"
#include <QCoreApplication>
#include <QEventLoop>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
QStringList messages;
void capture(QtMsgType, const QMessageLogContext &, const QString &message)
{
    messages.append(message);
}
void require(bool condition, const char *message)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
void waitMs(int ms)
{
    QEventLoop loop;
    QTimer timer;
    timer.setTimerType(Qt::PreciseTimer);
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(ms);
    loop.exec();
}
bool logged(const QString &text)
{
    for (const auto &message : messages)
        if (message.contains(text)) return true;
    return false;
}
}

class CanTelemetryWorkerTest
{
public:
    static void run()
    {
        int sockets[2];
        require(::socketpair(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK, 0, sockets) == 0,
                "Cannot create receive simulation");
        CanSnapshotBuffer buffer;
        CanTelemetryWorker worker(&buffer, "test-only");
        worker.m_fd = sockets[0];
        worker.m_receiveClock.start();
        const auto receive = [&](canid_t id, std::initializer_list<quint8> bytes) {
            can_frame frame = {};
            frame.can_id = id;
            frame.can_dlc = bytes.size();
            std::copy(bytes.begin(), bytes.end(), frame.data);
            require(::write(sockets[1], &frame, sizeof(frame)) == sizeof(frame), "Cannot queue test input");
            worker.readAvailable();
        };
        // Mau candump nguoi dung cung cap ngay khi man hinh dang OFFLINE.
        receive(0x021, {0x09, 0x4E});
        receive(0x051, {4, 0, 0, 1, 0, 0, 0, 0});
        receive(0x070, {0, 0x1C, 0x3A, 6, 0, 0x40, 0x40, 7});
        receive(0x030, {0, 0xB0, 0, 0xAF, 0, 0xB0});
        require(worker.m_model->speed() == 78 && worker.m_model->rpm() == 90
                && worker.m_model->aebState() == 1 && worker.m_model->fuelValid()
                && worker.m_model->coolantC() == 28, "Live offline capture must decode as fresh telemetry");
        receive(0x051, {4, 2, 0, 1, 0, 50, 50, 0});
        receive(0x070, {62, 80});
        require(worker.m_model->motionValid() && worker.m_model->ccState() == 2,
                "Valid frames must reach model");
        // Loi driver chi duoc chan doan; khong gia lam mau telemetry hop le.
        receive(CAN_ERR_FLAG | CAN_ERR_BUSOFF, {0,0,0,0,0,0,0,0});
        require(logged("bus_off= true"), "Missing bus-off diagnostic");
        require(worker.m_model->motionValid(), "Error notification must not erase fresh motion");
        receive(0x021, {0xFF, 0xFF});
        waitMs(420);
        require(!worker.m_model->motionFresh() && worker.m_model->motionValid()
                && worker.m_model->speed() == 78 && worker.m_model->rpm() == 90,
                "Short gap must mark stale but retain the last displayed speed/RPM");
        EcuDataSnapshot held;
        quint64 revision = 0;
        require(buffer.take(held, revision) && held.motionValid && !held.motionFresh
                && held.speed == 78 && held.rpm == 90,
                "GUI buffer must contain the held numbers and independent freshness");
        require(logged("id=021") && logged("rejected= 1") && logged("ff ff"),
                "Timeout must identify rejected payload");
        waitMs(170);
        require(worker.m_model->aebState() == -1, "Missing ADAS heartbeat must become offline");
        waitMs(2000);
        require(!worker.m_model->fuelValid() && !worker.m_model->coolantValid(),
                "Silent receiver must eventually invalidate fuel/coolant");
        // Bam CC/ACC chi doi du lieu; cac timer khong khoa nguon nhan sau timeout.
        receive(0x050, {5});
        receive(0x051, {4, 0, 2, 1, 0, 50, 50, 0});
        receive(0x021, {27, 240});
        receive(0x070, {63, 81});
        require(worker.m_model->accState() == 2 && worker.m_model->motionValid()
                && worker.m_model->motionFresh()
                && worker.m_model->speed() == 240 && worker.m_model->fuelValid(),
                "Fresh ACC/motion/fuel must recover without restarting app");
        // Du lieu da vao socket nhung khong co callback QSocketNotifier.
        // Watchdog phai doc duoc mau nay truoc khi timer freshness het han.
        waitMs(120);
        can_frame queued = {};
        queued.can_id = 0x021;
        queued.can_dlc = 2;
        queued.data[0] = 9;
        queued.data[1] = 78;
        require(::write(sockets[1], &queued, sizeof(queued)) == sizeof(queued), "Cannot queue fallback input");
        const quint64 previous = worker.m_dataFrames;
        worker.serviceReceive();
        require(worker.m_dataFrames == previous + 1 && worker.m_motionStaleTimer.isActive(),
                "Backup read must drain data even without a notifier callback");
        // Mo phong socket im lang keo dai; reconnect chi truy van interface
        // test-only khong ton tai, khong tac dong can0 hay bat ky bus that nao.
        worker.m_notifier = new QSocketNotifier(worker.m_fd, QSocketNotifier::Read, &worker);
        worker.m_notifier->setEnabled(false);
        worker.m_boundAt = worker.m_lastDataAt = worker.m_receiveClock.elapsed() - silentSocketMs;
        worker.serviceReceive();
        require(worker.m_fd == -1 && logged("reopening receive socket"),
                "Silent socket must close and attempt a fresh bind");
        require(worker.m_model->motionValid() && !worker.m_model->motionFresh()
                && worker.m_model->speed() == 240 && worker.m_motionDisplayTimer.isActive(),
                "Socket reconnect must preserve the bounded display hold, without freshness");
        // Doi timer giu so that (5 giay), khong rut ngan timeout trong production.
        waitMs(motionDisplayHoldMs + 50);
        require(!worker.m_model->motionValid() && !worker.m_model->motionFresh(),
                "Extended outage must expire held numbers instead of faking live speed");
        require(buffer.take(held, revision) && !held.motionValid && !held.motionFresh,
                "Display expiry must be published even while the socket is closed");
        ::close(sockets[1]);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto previous = qInstallMessageHandler(capture);
    CanTelemetryWorkerTest::run();
    qInstallMessageHandler(previous);
    std::puts("PASS CAN receive: short-gap hold, 5s expiry, fresh recovery, buffer, reconnect, backup read");
}
