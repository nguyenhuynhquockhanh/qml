// Qt Quick logic tests; no CAN interface, motor command or rendered window.
#include <QGuiApplication>
#include <QColor>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QEventLoop>
#include <QTimer>
#include <QElapsedTimer>
#include <QDir>
#include <QDebug>
#include <cmath>
#include <memory>
#include <cstdlib>
#include <functional>
#include <limits>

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
void eventually(const std::function<bool()> &condition, const char *message)
{
    QElapsedTimer elapsed;
    elapsed.start();
    // QML timers follow Qt's animation clock. Poll the result instead of
    // assuming every CI/offscreen run dispatches its first tick within 40 ms.
    while (!condition() && elapsed.elapsed() < 1000) waitMs(10);
    require(condition(), message);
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
    eventually([&] { return mode->property("displayName") == "CC" && mode->property("confirmed").toBool(); },
            "Confirmed CC must display CC");
    mode->setProperty("aebState", 2);
    waitMs(40);
    require(mode->property("displayName") == "CC", "AEB warning must not steal CC label");
    mode->setProperty("requestedModes", 5);
    mode->setProperty("ccState", 0);
    mode->setProperty("accState", 3);
    eventually([&] { return mode->property("displayName") == "ACC"; }, "ACC follow must display ACC despite warning");
    mode->setProperty("accState", 4);
    require(mode->property("displayName") == "ACC" && mode->property("confirmed").toBool(),
            "Temporary acceleration must keep ACC confirmed");
    mode->setProperty("aebState", 3);
    require(mode->property("displayName") == "AEB", "Emergency AEB must display without debounce");
    mode->setProperty("aebState", 4);
    require(mode->property("displayName") == "AEB", "AEB recovery must retain priority");
    mode->setProperty("aebState", 1);
    eventually([&] { return mode->property("displayName") == "ACC"; }, "ACC label must return after AEB");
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
    eventually([&] { return mode->property("displayName") == "ADAS"; }, "Long outage must release held mode");
    mode->setProperty("requestedModes", 6);
    waitMs(5);
    mode->setProperty("requestedModes", 4);
    eventually([&] { return mode->property("displayName") == "AEB"; }, "Transient selection must not survive debounce");
    mode->setProperty("requestedModes", 0);
    eventually([&] { return mode->property("displayName") == "ADAS"; }, "Explicit OFF must clear mode");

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
    road->setProperty("motionValid", true);
    for (int speed : {0, 50, 120, 240}) {
        road->setProperty("speedKmh", speed);
        const double expected = speed == 0 ? 0 : 0.3 + 8.1 * speed / 240;
        require(std::abs(road->property("targetDashRate").toDouble() - expected) < 0.000001,
                "Road speed must preserve the calibrated dash rate in km/h");
    }
    // Reproduce the receive gap through the real cluster wiring. Freshness
    // expires at 350ms but the gauge sample remains display-valid for 5s.
    auto cluster = load(engine, base, "Giao_dien_cum_dong_ho.qml");
    cluster->setProperty("motionValid", true);
    cluster->setProperty("motionFresh", true);
    cluster->setProperty("speedVal", 120);
    cluster->setProperty("rpmVal", 500);
    QObject *movingRoad = cluster->findChild<QObject *>("roadMotion");
    require(movingRoad, "Road must be wired into the cluster");
    cluster->setProperty("rpmVal", 1000);
    require(std::abs(movingRoad->property("targetDashRate").toDouble() - 4.35) < 0.000001,
            "RPM alone must not accelerate the road");
    movingRoad->setProperty("displayedDashRate", 4.35);
    movingRoad->setProperty("lastLaneUpdateMs", 1000.0);
    movingRoad->setProperty("lanePhase", 0.13);
    cluster->setProperty("motionFresh", false);
    require(movingRoad->property("targetDashRate").toDouble() > 0,
            "Short CAN expiry must not stop road motion while gauges hold the sample");
    for (int i = 1; i <= 60; ++i) advance(movingRoad, 1000.0 + i * 50);
    require(std::abs(movingRoad->property("lanePhase").toDouble() - 0.18) < 0.000001,
            "Three-second receive gap must advance continuously using the held speed");
    const double beforeAcceleration = movingRoad->property("lanePhase").toDouble();
    cluster->setProperty("speedVal", 240);
    require(movingRoad->property("lanePhase").toDouble() == beforeAcceleration,
            "Speed change must not reset phase");
    advance(movingRoad, 4050.0);
    const double acceleratingRate = movingRoad->property("displayedDashRate").toDouble();
    require(acceleratingRate > 4.35 && acceleratingRate < 5.2,
            "Road velocity must ease toward new speed instead of jumping");
    cluster->setProperty("speedVal", 0);
    require(movingRoad->property("laneMoving").toBool(), "A real zero sample must decelerate smoothly");
    for (int i = 1; i <= 32; ++i) advance(movingRoad, 4050.0 + i * 100);
    require(!movingRoad->property("laneMoving").toBool(), "Valid zero must eventually stop the road");
    cluster->setProperty("speedVal", 240);
    movingRoad->setProperty("displayedDashRate", 8.4);
    movingRoad->setProperty("lastLaneUpdateMs", 6000.0);
    cluster->setProperty("motionValid", false);
    for (int i = 1; i <= 32; ++i) advance(movingRoad, 6000.0 + i * 100);
    require(!movingRoad->property("laneMoving").toBool(), "Expired display hold must also ease to a stop");

    auto average = load(engine, base, "Gia_tri_hien_thi_muot.qml");
    average->setProperty("visible", false); // deterministic clock; no live timer
    average->setProperty("targetValue", 240);
    average->setProperty("valueValid", true);
    average->setProperty("previousUpdateMs", 1000.0);
    advance(average.get(), 1016.0);
    require(std::abs(average->property("displayedValue").toDouble() - 24) < 0.000001,
            "EMA must use 90 percent previous value and 10 percent target at 16ms");
    advance(average.get(), 1032.0);
    require(std::abs(average->property("displayedValue").toDouble() - 45.6) < 0.000001,
            "EMA must retain floating-point state between steps");
    average->setProperty("displayedValue", 0);
    average->setProperty("previousUpdateMs", 1000.0);
    advance(average.get(), 1032.0);
    require(std::abs(average->property("displayedValue").toDouble() - 45.6) < 0.000001,
            "A 32ms update must match two 16ms EMA steps");
    average->setProperty("newSampleWeight", 0.05);
    average->setProperty("displayedValue", 0);
    average->setProperty("previousUpdateMs", 1000.0);
    advance(average.get(), 1016.0);
    require(std::abs(average->property("displayedValue").toDouble() - 12) < 0.000001,
            "A 5 percent new-sample weight must give stronger smoothing");
    average->setProperty("newSampleWeight", 0.10);
    for (int i = 1; i <= 10000; ++i) {
        const double target = i % 2 ? 240 : 0;
        const double previous = average->property("displayedValue").toDouble();
        average->setProperty("targetValue", target);
        average->setProperty("previousUpdateMs", 1000.0 + (i - 1) * 16);
        advance(average.get(), 1000.0 + i * 16);
        const double filtered = average->property("displayedValue").toDouble();
        require(std::isfinite(filtered) && filtered >= std::min(previous, target)
                && filtered <= std::max(previous, target),
                "Ten thousand abrupt throttle reversals must remain finite and never overshoot");
    }
    average->setProperty("valueValid", false);
    const double heldAverage = average->property("displayedValue").toDouble();
    advance(average.get(), 200000.0);
    require(average->property("displayedValue").toDouble() == heldAverage,
            "Invalid data must freeze EMA");
    average->setProperty("targetValue", std::numeric_limits<double>::quiet_NaN());
    average->setProperty("valueValid", true);
    advance(average.get(), 200016.0);
    require(average->property("displayedValue").toDouble() == heldAverage,
            "Nonfinite target must not poison EMA state");

    auto gauges = load(engine, base, "Cum_hai_dong_ho.qml");
    gauges->setProperty("imagePrefix", QUrl::fromLocalFile(base + "/images/").toString());
    QObject *speedGauge = gauges->findChild<QObject *>("speedGauge");
    QObject *rpmGauge = gauges->findChild<QObject *>("rpmGauge");
    require(speedGauge && rpmGauge, "Both gauge presentations must exist");
    QObject *speedLabel = speedGauge->findChild<QObject *>("gaugeValueLabel");
    require(speedLabel, "Speed number must be present");
    gauges->setProperty("speedVal", 240);
    require(rpmGauge->property("maxValue").toInt() == 1200
            && rpmGauge->property("majorStep").toInt() == 200
            && rpmGauge->property("dangerStart").toInt() == 1000,
            "JGB37-520 tachometer must retain headroom above 1000 rpm");
    gauges->setProperty("rpmVal", 1000);
    gauges->setProperty("speedValid", true);
    gauges->setProperty("rpmValid", true);
    require(speedGauge->property("displayedValue").toDouble() == 0
            && rpmGauge->property("displayedValue").toDouble() == 0,
            "A sudden full-throttle sample must not snap either gauge to maximum");
    double previousSpeed = 0;
    for (int i = 0; i < 15; ++i) {
        waitMs(25);
        const double speed = speedGauge->property("displayedValue").toDouble();
        const double rpm = rpmGauge->property("displayedValue").toDouble();
        require(speed >= previousSpeed && speed - previousSpeed < 60 && speed < 240,
                "Full-throttle sweep must traverse intermediate readings without a large step");
        require(speed / 240 <= rpm / 1000 + 0.02,
                "Speed must respond more slowly than RPM after the same normalized step");
        require(std::abs(speedGauge->property("progress").toDouble() - speed / 240) < 0.000001,
                "Arc must use the same displayed value as the gauge number");
        require(speedLabel->property("text").toString() == QString::number(speed, 'f', 0),
                "Number must follow the interpolated reading, not jump to raw CAN target");
        previousSpeed = speed;
    }
    require(previousSpeed > 0, "Gauge animation must actually move");
    require(rpmGauge->property("displayedValue").toDouble() / 1000 - previousSpeed / 240 > 0.10,
            "Speed must have noticeably more smoothing than the unchanged RPM gauge");
    waitMs(2200);
    require(speedGauge->property("displayedValue").toDouble() == 240
            && rpmGauge->property("displayedValue").toDouble() == 1000,
            "A held full-scale target must reach the exact reading");
    QObject *rpmLabel = rpmGauge->findChild<QObject *>("gaugeValueLabel");
    require(rpmLabel && rpmLabel->property("text").toString() == "1000"
            && rpmLabel->property("paintedWidth").toDouble() < rpmGauge->property("dialSize").toDouble() * 0.40
            && std::abs(rpmGauge->property("progress").toDouble() - 1000.0 / 1200) < 0.000001,
            "Four-digit RPM must fit between ticks and match the arc at 240 km/h");

    // Retarget in mid-sweep without jumping or restarting from zero.
    gauges->setProperty("speedVal", 0);
    waitMs(120);
    const double reversingAt = speedGauge->property("displayedValue").toDouble();
    require(reversingAt > 0 && reversingAt < 240, "Sudden throttle release must also interpolate");
    gauges->setProperty("speedVal", 240);
    require(speedGauge->property("displayedValue").toDouble() == reversingAt,
            "New target during a sweep must preserve the current position");
    waitMs(80);
    require(speedGauge->property("displayedValue").toDouble() > reversingAt,
            "Throttle reapplied during deceleration must smoothly reverse toward the new target");

    // Expired validity must hide and freeze the presentation immediately.
    gauges->setProperty("speedVal", 0);
    waitMs(80);
    gauges->setProperty("speedValid", false);
    const double frozenAt = speedGauge->property("displayedValue").toDouble();
    require(speedLabel->property("text").toString() == QString::fromUtf8("—"),
            "Expired motion must show a dash immediately");
    gauges->setProperty("speedVal", 123);
    waitMs(100);
    require(speedGauge->property("displayedValue").toDouble() == frozenAt,
            "No interpolation may continue or retarget while the sample is invalid");
    gauges->setProperty("speedValid", true);
    require(speedGauge->property("displayedValue").toDouble() == frozenAt,
            "Recovery must resume from the previous displayed value");
    waitMs(2000);
    require(speedGauge->property("displayedValue").toDouble() == 123,
            "Recovered valid target must settle exactly");

    // CAN keeps publishing while the sweep runs; it must not reset its easing
    // on every 50 ms sample and stall far behind a gradual throttle increase.
    previousSpeed = 123;
    for (int target = 135; target <= 240; target += 15) {
        gauges->setProperty("speedVal", target);
        require(speedGauge->property("displayedValue").toDouble() == previousSpeed,
                "A new CAN target must never immediately overwrite the animated value");
        waitMs(50);
        const double speed = speedGauge->property("displayedValue").toDouble();
        require(speed >= previousSpeed && speed <= target,
                "Repeated targets must advance the presentation without reversing or overshooting");
        previousSpeed = speed;
    }
    require(previousSpeed > 160, "Continuous CAN updates must not restart easing and stall the sweep");
    waitMs(2200);
    require(speedGauge->property("displayedValue").toDouble() == 240,
            "The last target in a rapid stream must settle exactly");

    // Fuel/coolant have independent validity, including when speed/RPM expire.
    gauges->setProperty("speedValid", false);
    gauges->setProperty("rpmValid", false);
    QObject *fuelFilter = speedGauge->findChild<QObject *>("subGaugePresentation");
    QObject *coolantFilter = rpmGauge->findChild<QObject *>("subGaugePresentation");
    QObject *fuelSweep = speedGauge->findChild<QObject *>("subSweep");
    QObject *coolantSweep = rpmGauge->findChild<QObject *>("subSweep");
    require(fuelFilter && coolantFilter && fuelSweep && coolantSweep,
            "Both sub-gauges must have an EMA presentation and visible sweep");
    fuelFilter->setProperty("visible", false);
    coolantFilter->setProperty("visible", false);
    gauges->setProperty("fuelPercent", 80);
    gauges->setProperty("coolantC", 70);
    gauges->setProperty("fuelValid", true);
    gauges->setProperty("coolantValid", true);
    require(speedGauge->property("subProgress").toDouble() == 0
            && rpmGauge->property("subProgress").toDouble() == 0,
            "Fuel/coolant steps must not jump straight to raw CAN values");
    fuelFilter->setProperty("previousUpdateMs", 1000.0);
    coolantFilter->setProperty("previousUpdateMs", 1000.0);
    advance(fuelFilter, 1016.0);
    advance(coolantFilter, 1016.0);
    require(std::abs(speedGauge->property("subProgress").toDouble() - 0.04) < 0.000001
            && std::abs(rpmGauge->property("subProgress").toDouble() - 0.035) < 0.000001,
            "Both sub-gauges must use 95/5 EMA independently of expired speed/RPM");
    for (int i = 2; i <= 160; ++i) {
        advance(fuelFilter, 1000.0 + i * 16);
        advance(coolantFilter, 1000.0 + i * 16);
    }
    require(speedGauge->property("subProgress").toDouble() == 0.8
            && rpmGauge->property("subProgress").toDouble() == 0.7,
            "Fuel/coolant bars must settle exactly at their CAN targets");
    gauges->setProperty("coolantC", 71);
    coolantFilter->setProperty("previousUpdateMs", 5000.0);
    advance(coolantFilter, 5016.0);
    require(std::abs(rpmGauge->property("subProgress").toDouble() - 0.7005) < 0.000001,
            "Even a one-degree temperature change must interpolate rather than snap");

    gauges->setProperty("fuelValid", false);
    const double heldFuel = speedGauge->property("subProgress").toDouble();
    gauges->setProperty("fuelPercent", 20);
    advance(fuelFilter, 6000.0);
    require(!fuelSweep->property("visible").toBool()
            && speedGauge->property("subProgress").toDouble() == heldFuel
            && coolantSweep->property("visible").toBool(),
            "Invalid fuel must hide/freeze immediately without invalidating coolant");
    gauges->setProperty("fuelValid", true);
    require(speedGauge->property("subProgress").toDouble() == heldFuel,
            "Recovered fuel must resume from its held position");
    fuelFilter->setProperty("previousUpdateMs", 6000.0);
    advance(fuelFilter, 6016.0);
    require(speedGauge->property("subProgress").toDouble() > 0.2
            && speedGauge->property("subProgress").toDouble() < heldFuel,
            "Recovered fuel must descend toward the new value smoothly");

    // Smoothing position must not defer the real warning threshold.
    gauges->setProperty("coolantC", 95);
    require(rpmGauge->property("subProgress").toDouble() < 0.88
            && rpmGauge->property("subColor").value<QColor>()
               == rpmGauge->property("dangerColor").value<QColor>(),
            "Overheat head color must follow raw coolant immediately, before EMA reaches the zone");
    gauges->setProperty("coolantValid", false);
    const double heldCoolant = rpmGauge->property("subProgress").toDouble();
    gauges->setProperty("coolantC", 0);
    advance(coolantFilter, 6116.0);
    require(!coolantSweep->property("visible").toBool()
            && rpmGauge->property("subProgress").toDouble() == heldCoolant,
            "Invalid coolant must also hide and freeze immediately");
    gauges->setProperty("coolantValid", true);
    gauges->setProperty("fuelPercent", 0);
    fuelFilter->setProperty("previousUpdateMs", 7000.0);
    coolantFilter->setProperty("previousUpdateMs", 7000.0);
    for (int i = 1; i <= 200; ++i) {
        advance(fuelFilter, 7000.0 + i * 16);
        advance(coolantFilter, 7000.0 + i * 16);
    }
    require(speedGauge->property("subProgress").toDouble() == 0
            && rpmGauge->property("subProgress").toDouble() == 0
            && fuelSweep->property("visible").toBool() && coolantSweep->property("visible").toBool(),
            "Valid zero must remain visible and settle exactly for both sub-gauges");

    auto window = load(engine, base, "../main.qml");
    window->setProperty("visible", false);
    require(window->findChild<QObject *>("adasModeLabel"), "Complete cluster must load new components");
    qInfo() << "PASS QML: speed/RPM and fuel/coolant EMA, validity/recovery, warnings, mode, ODO, road, full cluster";
}
