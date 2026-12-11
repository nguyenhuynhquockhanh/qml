// Qt Quick logic tests; no CAN interface, motor command or rendered window.
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QEventLoop>
#include <QTimer>
#include <QDir>
#include <QDebug>
#include <cmath>
#include <memory>
#include <cstdlib>

namespace {
void require(bool condition, const char *message)
{
    if (!condition) { qCritical() << "FAIL:" << message; std::exit(1); }
}
void waitMs(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}
std::unique_ptr<QObject> load(QQmlEngine &engine, const QString &base, const char *file)
{
    QQmlComponent component(&engine, QUrl::fromLocalFile(base + "/qml/" + file));
    auto *object = component.create();
    if (!object) qCritical() << component.errors();
    require(object, "Cannot load QML component");
    return std::unique_ptr<QObject>(object);
}
void advance(QObject *odo, double ms)
{
    require(QMetaObject::invokeMethod(odo, "advanceTo", Q_ARG(QVariant, QVariant(ms))),
            "Cannot invoke component clock");
}
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    const QString base = QDir(argc > 1 ? argv[1] : "BasicApp").absolutePath();
    auto mode = load(engine, base, "Che_do_hien_thi.qml");
    mode->setProperty("holdMs", 100);
    mode->setProperty("debounceMs", 15);
    mode->setProperty("requestedModes", 6);
    mode->setProperty("ccState", 2);
    mode->setProperty("aebState", 1);
    waitMs(40);
    require(mode->property("displayName") == "CC" && mode->property("confirmed").toBool(),
            "Confirmed CC must display CC");
    mode->setProperty("aebState", 2);
    waitMs(40);
    require(mode->property("displayName") == "CC", "AEB warning must not steal CC label");
    mode->setProperty("requestedModes", 5);
    mode->setProperty("ccState", 0);
    mode->setProperty("accState", 3);
    waitMs(40);
    require(mode->property("displayName") == "ACC", "ACC follow must display ACC despite warning");
    mode->setProperty("aebState", 3);
    require(mode->property("displayName") == "AEB", "Emergency AEB must display without debounce");
    mode->setProperty("aebState", 4);
    require(mode->property("displayName") == "AEB", "AEB recovery must retain priority");
    mode->setProperty("aebState", 1);
    waitMs(40);
    require(mode->property("displayName") == "ACC", "ACC label must return after AEB");
    mode->setProperty("requestedModes", -1);
    mode->setProperty("accState", 9);
    waitMs(40);
    require(mode->property("displayName") == "ACC" && !mode->property("confirmed").toBool(),
            "ACC fault must stay an unconfirmed ACC selection, not become AEB");
    mode->setProperty("accState", -1);
    mode->setProperty("ccState", -1);
    mode->setProperty("aebState", -1);
    waitMs(35);
    require(mode->property("displayName") == "ACC" && !mode->property("confirmed").toBool(),
            "Short status gap must hold mode without claiming active control");
    mode->setProperty("requestedModes", 5);
    waitMs(90);
    require(mode->property("displayName") == "ACC", "Fresh request must cancel old expiry");
    mode->setProperty("requestedModes", -1);
    waitMs(135);
    require(mode->property("displayName") == "ADAS", "Long outage must release held mode");
    mode->setProperty("requestedModes", 6);
    waitMs(5);
    mode->setProperty("requestedModes", 4);
    waitMs(40);
    require(mode->property("displayName") == "AEB", "Transient selection must not survive debounce");
    mode->setProperty("requestedModes", 0);
    waitMs(40);
    require(mode->property("displayName") == "ADAS", "Explicit OFF must clear mode");

    auto panel = load(engine, base, "Thong_tin_phia_tren.qml");
    require(panel->findChild<QObject *>("adasModeLabel"), "Mode label must exist in header");
    auto odo = load(engine, base, "Quang_duong_mo_phong.qml");
    odo->setProperty("speedKmh", 36);
    odo->setProperty("motionFresh", true);
    odo->setProperty("previousMs", 1000.0);
    odo->setProperty("previousSpeed", 36.0);
    odo->setProperty("previousFresh", true);
    odo->setProperty("totalKm", 12580.0);
    for (int i = 1; i <= 10; ++i) advance(odo.get(), 1000.0 + i * 1000);
    require(std::abs(odo->property("totalKm").toDouble() - 12580.1) < 0.000001,
            "36 km/h for 10 seconds must add 0.1 km");
    odo->setProperty("motionFresh", false);
    const double stoppedAt = odo->property("totalKm").toDouble();
    advance(odo.get(), 5000000000000.0);
    require(odo->property("totalKm").toDouble() == stoppedAt,
            "Held speed must not accumulate stale odometer distance");
    odo->setProperty("speedKmh", 0);
    odo->setProperty("motionFresh", true);
    advance(odo.get(), 5000000001000.0);
    require(odo->property("totalKm").toDouble() == stoppedAt, "Zero speed must stop ODO");
    odo->setProperty("speedKmh", 36);
    odo->setProperty("previousMs", 5000.0);
    odo->setProperty("previousSpeed", 36.0);
    odo->setProperty("previousFresh", true);
    const double beforeClockJump = odo->property("totalKm").toDouble();
    advance(odo.get(), 4000.0);
    require(odo->property("totalKm").toDouble() == beforeClockJump, "Backward clock must not subtract distance");
    advance(odo.get(), 64000.0);
    require(std::abs(odo->property("totalKm").toDouble() - beforeClockJump - 0.01) < 0.000001,
            "Clock/suspend jump must not integrate a minute of stale speed");
    odo->setProperty("motionFresh", false);

    auto road = load(engine, base, "Canh_duong.qml");
    for (int rpm : {0, 100, 300, 3000}) {
        road->setProperty("rpmVal", rpm);
        require(std::abs(road->property("dashSpacingsPerSecond").toDouble()
                         - 2 * (0.1 + rpm * 0.01)) < 0.000001,
                "Road dash rate must be exactly twice the previous rate");
    }
    // Reproduce the receive gap through the real cluster wiring. Freshness
    // expires at 350ms but the gauge sample remains display-valid for 5s.
    auto cluster = load(engine, base, "Giao_dien_cum_dong_ho.qml");
    cluster->setProperty("motionValid", true);
    cluster->setProperty("motionFresh", true);
    cluster->setProperty("rpmVal", 100);
    QObject *movingRoad = cluster->findChild<QObject *>("roadMotion");
    require(movingRoad, "Road must be wired into the cluster");
    movingRoad->setProperty("displayedDashRate", 2.2);
    movingRoad->setProperty("lastLaneUpdateMs", 1000.0);
    movingRoad->setProperty("lanePhase", 0.13);
    cluster->setProperty("motionFresh", false);
    require(movingRoad->property("targetDashRate").toDouble() > 0,
            "Short CAN expiry must not stop road motion while gauges hold the sample");
    for (int i = 1; i <= 60; ++i) advance(movingRoad, 1000.0 + i * 50);
    require(std::abs(movingRoad->property("lanePhase").toDouble() - 0.73) < 0.000001,
            "Three-second receive gap must advance continuously using the held RPM");
    const double beforeAcceleration = movingRoad->property("lanePhase").toDouble();
    cluster->setProperty("rpmVal", 300);
    require(movingRoad->property("lanePhase").toDouble() == beforeAcceleration,
            "RPM change must not reset phase");
    advance(movingRoad, 4050.0);
    const double acceleratingRate = movingRoad->property("displayedDashRate").toDouble();
    require(acceleratingRate > 2.2 && acceleratingRate < 6.2,
            "Road velocity must ease toward new RPM instead of jumping");
    cluster->setProperty("rpmVal", 0);
    require(movingRoad->property("laneMoving").toBool(), "A real zero sample must decelerate smoothly");
    for (int i = 1; i <= 16; ++i) advance(movingRoad, 4050.0 + i * 100);
    require(!movingRoad->property("laneMoving").toBool(), "Valid zero must eventually stop the road");
    cluster->setProperty("rpmVal", 300);
    movingRoad->setProperty("displayedDashRate", 6.2);
    movingRoad->setProperty("lastLaneUpdateMs", 6000.0);
    cluster->setProperty("motionValid", false);
    for (int i = 1; i <= 16; ++i) advance(movingRoad, 6000.0 + i * 100);
    require(!movingRoad->property("laneMoving").toBool(), "Expired display hold must also ease to a stop");
    auto window = load(engine, base, "../main.qml");
    window->setProperty("visible", false);
    require(window->findChild<QObject *>("adasModeLabel"), "Complete cluster must load new components");
    qInfo() << "PASS QML: mode, ODO, 3s road gap continuity, smooth acceleration/stop, full cluster load";
}
