#include "../ma_nguon/giai_ma_can.h"
#include "../ma_nguon/du_lieu_cum_dong_ho.h"

#include <QCoreApplication>
#include <QDebug>
#include <algorithm>
#include <cstdint>
#include <initializer_list>

static can_frame makeFrame(canid_t id, std::initializer_list<std::uint8_t> bytes)
{
    can_frame frame = {};
    frame.can_id = id;
    frame.can_dlc = static_cast<std::uint8_t>(bytes.size());
    std::copy(bytes.begin(), bytes.end(), frame.data);
    return frame;
}

#define CHECK(condition) do {                                              \
    if (!(condition)) {                                                   \
        qCritical() << "Line" << __LINE__ << "failed:" << #condition;       \
        return 1;                                                         \
    }                                                                     \
} while (false)

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    EcuDataModel model;
    CanTelemetryDecoder decoder(&model);
    using Kind = CanTelemetryDecoder;

    // Real ECM Cluster payload: encoded RPM and simulated km/h are independent.
    CHECK(!model.motionValid());
    // JGB37-520: ECM rounds RPM/10 and model km/h independently.
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0x32})) == Kind::Motion);
    CHECK(model.rpm() == 210 && model.speed() == 50);
    model.clearMotion();
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x64, 0xF0})) == Kind::Motion);
    CHECK(model.rpm() == 1000 && model.speed() == 240);
    model.clearMotion();
    // Historical captures from the previous motor still use the same wire format.
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9})) == Kind::Motion);
    CHECK(model.motionValid() && model.rpm() == 210 && model.speed() == 185);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9, 40, 0, 0x80, 0x06, 60, 65})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9, 0xFF, 1})) == Kind::Ignored);
    CHECK(model.motionValid() && model.rpm() == 210 && model.speed() == 185);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9, 40, 0, 0})) == Kind::Ignored);
    model.clearMotion();
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9})) == Kind::Motion);
    CHECK(model.motionValid() && model.rpm() == 210 && model.speed() == 185);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x1B, 0xF0})) == Kind::Motion);
    CHECK(model.rpm() == 210 && model.speed() == 185); // one noisy sample
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x1B, 0xF0})) == Kind::Motion);
    CHECK(model.rpm() == 270 && model.speed() == 240);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xF1})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0x00, 0x00})) == Kind::Ignored);
    for (const canid_t flag : {CAN_EFF_FLAG, CAN_RTR_FLAG, CAN_ERR_FLAG})
        CHECK(decoder.applyFrame(makeFrame(0x021 | flag, {0, 0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x080, {0xD0, 0x00})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x023, {0x15, 0xB9})) == Kind::Ignored);
    CHECK(model.motionValid() && model.rpm() == 270 && model.speed() == 240);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0, 0})) == Kind::Motion);
    CHECK(model.speed() == 240);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0, 0})) == Kind::Motion);
    CHECK(model.motionValid() && model.speed() == 0 && model.rpm() == 0);
    model.clearMotion();
    CHECK(!model.motionValid());

    // Release or expiry of one brake source must not clear the other source.
    CHECK(decoder.applyFrame(makeFrame(0x020, {0x07, 0x3C})) == Kind::Ignored);
    CHECK(!model.braking());
    CHECK(decoder.applyFrame(makeFrame(0x010, {1})) == Kind::AdasBrake);
    CHECK(model.braking());
    CHECK(decoder.applyFrame(makeFrame(0x011, {0})) == Kind::EcmBrake);
    CHECK(model.braking());
    CHECK(decoder.applyFrame(makeFrame(0x011, {1})) == Kind::EcmBrake);
    CHECK(decoder.applyFrame(makeFrame(0x010, {0})) == Kind::AdasBrake);
    CHECK(model.braking());
    CHECK(decoder.applyFrame(makeFrame(0x011, {2})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x011, {0, 0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x010, {})) == Kind::Ignored);
    model.clearAdasBrake();
    CHECK(model.braking());
    CHECK(decoder.applyFrame(makeFrame(0x010, {1})) == Kind::AdasBrake);
    model.clearEcmBrake();
    CHECK(model.braking());
    model.clearAdasBrake();
    CHECK(!model.braking());

    // 030 uses 10/20/50 cm. Clear, contradictory, and missing sides stay dark.
    CHECK(decoder.applyFrame(makeFrame(0x030, {3,50,2,20,1,10})) == Kind::BlindSpots);
    CHECK(model.blindLeft() && model.blindRight() && model.frontWarning());
    CHECK(decoder.applyFrame(makeFrame(0x030, {0,51,0,100,0,254})) == Kind::BlindSpots);
    CHECK(!model.blindLeft() && !model.blindRight() && !model.frontWarning());
    CHECK(decoder.applyFrame(makeFrame(0x030, {2,20,1,10,3,21})) == Kind::BlindSpots);
    CHECK(model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {3,20,0,100,2,21})) == Kind::BlindSpots);
    CHECK(!model.blindLeft() && !model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {1,11,0,100,1,2})) == Kind::BlindSpots);
    CHECK(!model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {255,255,3,30,1,1})) == Kind::BlindSpots);
    CHECK(!model.blindLeft() && !model.blindRight() && model.frontWarning());
    CHECK(decoder.applyFrame(makeFrame(0x030, {3,50,2,20,1,10,0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x030, {3,5,7})) == Kind::Ignored);

    // The middle sensor drives the new front warning independently of the sides.
    for (unsigned cm = 2; cm <= 50; ++cm) {
        const std::uint8_t level = cm <= 10 ? 1 : cm <= 20 ? 2 : 3;
        CHECK(decoder.applyFrame(makeFrame(0x030, {255,255,level,
                static_cast<std::uint8_t>(cm),255,255})) == Kind::BlindSpots);
        CHECK(model.frontWarning() && !model.blindLeft() && !model.blindRight());
    }
    for (const auto pair : {std::initializer_list<std::uint8_t>{0,51},
                           {255,255}, {1,1}, {1,11}, {2,21}, {3,20}, {3,51}}) {
        can_frame frame = makeFrame(0x030, {1,8,0,0,2,15});
        std::copy(pair.begin(), pair.end(), frame.data + 2);
        CHECK(decoder.applyFrame(frame) == Kind::BlindSpots);
        CHECK(!model.frontWarning() && model.blindLeft() && model.blindRight());
    }
    decoder.applyFrame(makeFrame(0x030, {0,100,1,8,0,100}));
    CHECK(model.frontWarning());
    model.clearBlindSpots(); // The existing sonar timeout clears all three warnings.
    CHECK(!model.frontWarning() && !model.blindLeft() && !model.blindRight());

    CHECK(decoder.applyFrame(makeFrame(0x060, {0x01})) == Kind::TurnSignals);
    CHECK(model.turnLeft() && !model.turnRight() && !model.hazard());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x04})) == Kind::TurnSignals);
    CHECK(!model.turnLeft() && model.turnRight() && !model.hazard());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x07})) == Kind::TurnSignals);
    CHECK(model.turnLeft() && model.turnRight() && model.hazard());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x02})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x060, {0, 0})) == Kind::Ignored);
    CHECK(model.turnLeft() && model.turnRight() && model.hazard());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x00})) == Kind::TurnSignals);
    CHECK(!model.turnLeft() && !model.turnRight() && !model.hazard());
    decoder.applyFrame(makeFrame(0x060, {0x07}));
    model.clearTurnSignals(); // Existing 060 expiry must also hide the hazard icon.
    CHECK(!model.hazard() && !model.turnLeft() && !model.turnRight());
    model.setTurnSignals(true, true, true);
    model.setTurnSignals(true, true, false); // Same arrows, changed hazard only.
    CHECK(!model.hazard() && model.turnLeft() && model.turnRight());

    CHECK(decoder.applyFrame(makeFrame(0x070, {72, 95, 0x80, 0x06, 0, 60, 65, 7})) == Kind::FuelCoolant);
    CHECK(model.fuelValid() && model.fuelPercent() == 72);
    CHECK(model.coolantValid() && model.coolantC() == 95);
    CHECK(decoder.applyFrame(makeFrame(0x070, {0xFF, 94})) == Kind::Coolant);
    CHECK(model.fuelValid() && model.fuelPercent() == 72 && model.coolantValid());
    CHECK(decoder.applyFrame(makeFrame(0x070, {0, 0xFF})) == Kind::Fuel);
    CHECK(model.fuelPercent() == 72 && model.coolantValid()); // isolated spike
    CHECK(decoder.applyFrame(makeFrame(0x070, {0, 0xFF})) == Kind::Fuel);
    CHECK(model.fuelValid() && model.fuelPercent() == 0);
    CHECK(decoder.applyFrame(makeFrame(0x070, {0xFF, 0xFF})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x070, {101, 101})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x070, {0xFF, 0xFF, 0})) == Kind::Ignored);
    model.clearFuel(); // stale fuel, coolant still fresh
    CHECK(!model.fuelValid() && model.coolantValid());
    model.clearCoolant();
    CHECK(!model.coolantValid());
    CHECK(decoder.applyFrame(makeFrame(0x070, {100, 1})) == Kind::FuelCoolant);
    CHECK(model.coolantC() == 1 && model.fuelPercent() == 100);
    CHECK(decoder.applyFrame(makeFrame(0x070, {100, 100})) == Kind::FuelCoolant);
    CHECK(model.coolantC() == 1);
    CHECK(decoder.applyFrame(makeFrame(0x070, {100, 100})) == Kind::FuelCoolant);
    CHECK(model.coolantC() == 100);

    CHECK(model.ccState() < 0);
    CHECK(decoder.applyFrame(makeFrame(0x051, {1, 2, 0, 1, 1, 60, 60, 0})) == Kind::AdasStatus);
    CHECK(model.ccState() == 2 && model.accState() == 0 && model.aebState() == 1);
    CHECK(decoder.applyFrame(makeFrame(0x051, {1, 0, 9, 5, 32, 0, 0, 6})) == Kind::AdasStatus);
    CHECK(model.accState() == 9 && model.aebState() == 5 && model.adasReason() == 6);
    CHECK(decoder.applyFrame(makeFrame(0x051, {1, 0, 10, 0, 0, 0, 0, 0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x051, {1, 0, 0})) == Kind::Ignored);
    CHECK(model.accState() == 9);
    CHECK(decoder.applyFrame(makeFrame(0x051, {2, 0, 9, 5, 0, 0, 0, 13})) == Kind::AdasStatus);
    CHECK(model.accState() == 9 && model.adasReason() == 13);
    CHECK(decoder.applyFrame(makeFrame(0x051, {3, 0, 6, 1, 1, 50, 0, 0})) == Kind::AdasStatus);
    CHECK(model.accState() == 6);
    CHECK(decoder.applyFrame(makeFrame(0x051, {3, 0, 7, 1, 1, 50, 0, 0})) == Kind::AdasStatus);
    CHECK(model.accState() == 7);
    CHECK(decoder.applyFrame(makeFrame(0x051, {5, 0, 0, 0, 0, 0, 0, 0})) == Kind::Ignored);

    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 0, 5, 32, 2, 0, 14})) == Kind::AdasStatus);
    CHECK(model.adasReason() == 14);
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 2, 2, 5, 50, 50, 0})) == Kind::AdasStatus);
    CHECK(model.accState() == 2 && model.aebState() == 2);
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 2, 3, 0x80, 50, 50, 0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 2, 3, 2, 241, 50, 8})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 2, 3, 2, 50, 255, 8})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 2, 3, 2, 50, 0, 15})) == Kind::Ignored);
    CHECK(model.accState() == 2 && model.aebState() == 2); // rejected frames cannot manufacture AEB.
    CHECK(decoder.applyFrame(makeFrame(0x051, {4, 0, 8, 3, 2, 50, 0, 8})) == Kind::AdasStatus);
    CHECK(model.aebState() == 3); // real emergency still reaches the UI immediately.

    CHECK(decoder.applyFrame(makeFrame(0x040, {0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x050, {6})) == Kind::RequestedMode);
    CHECK(model.requestedModes() == 6 && model.ccState() == 0);
    CHECK(decoder.applyFrame(makeFrame(0x050, {7})) == Kind::Ignored);
    CHECK(model.requestedModes() == 6);
    CHECK(decoder.applyFrame(makeFrame(0x051, {0, 0, 0, 0, 0, 0, 0, 0})) == Kind::Ignored);
    decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9}));
    decoder.applyFrame(makeFrame(0x010, {1}));
    decoder.applyFrame(makeFrame(0x011, {1}));
    decoder.applyFrame(makeFrame(0x030, {3, 50, 2, 15, 1, 8}));
    decoder.applyFrame(makeFrame(0x060, {0x07}));
    decoder.applyFrame(makeFrame(0x070, {72, 95}));
    CHECK(model.frontWarning() && model.hazard());
    model.clear();
    CHECK(!model.motionValid() && model.speed() == 0 && model.rpm() == 0);
    CHECK(!model.braking() && !model.blindLeft() && !model.blindRight() && !model.frontWarning());
    CHECK(!model.turnLeft() && !model.turnRight() && !model.hazard());
    CHECK(!model.fuelValid() && !model.coolantValid());
    CHECK(model.ccState() == -1 && model.accState() == -1 && model.aebState() == -1);

    // The receive-side model filters every sample. Publishing the latest snapshot
    // must not run those filtered values through another median on the GUI side.
    EcuDataModel incoming, displayed;
    incoming.setMotion(0, 0);
    incoming.setFuelCoolant(10, true, 1, true);
    displayed.applySnapshot(incoming.snapshot());
    CHECK(displayed.motionValid() && displayed.speed() == 0 && displayed.rpm() == 0);
    CHECK(displayed.fuelPercent() == 10 && displayed.coolantC() == 1);
    incoming.setMotion(100, 200);
    incoming.setFuelCoolant(80, true, 90, true);
    displayed.applySnapshot(incoming.snapshot());
    CHECK(displayed.speed() == 0 && displayed.rpm() == 0); // one noisy input
    CHECK(displayed.fuelPercent() == 10 && displayed.coolantC() == 1);
    incoming.setMotion(100, 200);
    incoming.setFuelCoolant(80, true, 90, true);
    incoming.setRequestedModes(5);
    incoming.setAdasStatus(0, 7, 1, 0);
    incoming.setBlindWarnings(true, false, true);
    incoming.setTurnSignals(true, true, true);
    incoming.setAdasBrake(true);

#if defined(QT_VERSION)
    bool coherentMotionSignal = false;
    QObject::connect(&displayed, &EcuDataModel::speedChanged, [&] {
        // All fields of a snapshot must be installed before the first notifier.
        coherentMotionSignal = displayed.speed() == 100 && displayed.rpm() == 200
                && displayed.fuelPercent() == 80 && displayed.coolantC() == 90
                && displayed.braking() && displayed.hazard()
                && displayed.frontWarning() && displayed.requestedModes() == 5
                && displayed.accState() == 7;
    });
#endif
    const EcuDataSnapshot latest = incoming.snapshot();
    displayed.applySnapshot(latest);
    CHECK(displayed.speed() == 100 && displayed.rpm() == 200);
    CHECK(displayed.fuelPercent() == 80 && displayed.coolantC() == 90);
    CHECK(displayed.braking() && displayed.blindLeft() && displayed.frontWarning());
    CHECK(displayed.hazard() && displayed.turnLeft() && displayed.turnRight());
    CHECK(displayed.requestedModes() == 5 && displayed.accState() == 7);
#if defined(QT_VERSION)
    CHECK(coherentMotionSignal);
    int brakeChanges = 0;
    QObject::connect(&displayed, &EcuDataModel::brakingChanged, [&] { ++brakeChanges; });
#endif
    // Switching ownership ADAS -> ECM within a batch must not briefly release brake.
    incoming.clearAdasBrake();
    incoming.setEcmBrake(true);
    displayed.applySnapshot(incoming.snapshot());
    CHECK(displayed.braking());
#if defined(QT_VERSION)
    CHECK(brakeChanges == 0);
#endif
    incoming.clearEcmBrake();
    displayed.applySnapshot(incoming.snapshot());
    CHECK(!displayed.braking());
#if defined(QT_VERSION)
    CHECK(brakeChanges == 1);
#endif
    // Re-publishing a stable latest value must not emit duplicate notifications.
    displayed.applySnapshot(incoming.snapshot());
#if defined(QT_VERSION)
    CHECK(brakeChanges == 1);
#endif
    // Invalid 070 bytes preserve the other channel. Expiry then travels in the
    // snapshot independently, preserving the last value but hiding its gauge.
    incoming.setFuelCoolant(255, false, 90, true);
    displayed.applySnapshot(incoming.snapshot());
    CHECK(displayed.fuelValid() && displayed.fuelPercent() == 80);
    CHECK(displayed.coolantValid() && displayed.coolantC() == 90);
    incoming.clearFuel();
    displayed.applySnapshot(incoming.snapshot());
    CHECK(!displayed.fuelValid() && displayed.fuelPercent() == 80);
    CHECK(displayed.coolantValid() && displayed.coolantC() == 90);
    incoming.clear();
    displayed.applySnapshot(incoming.snapshot());
    CHECK(!displayed.motionValid() && displayed.speed() == 0 && displayed.rpm() == 0);
    CHECK(!displayed.fuelValid() && !displayed.coolantValid());
    CHECK(!displayed.braking() && !displayed.hazard() && !displayed.frontWarning());
    CHECK(displayed.requestedModes() == -1 && displayed.accState() == -1);

    EcuDataModel continuity;
    continuity.setMotion(100, 200);
    continuity.markMotionStale();
    displayed.applySnapshot(continuity.snapshot());
    CHECK(displayed.motionValid() && !displayed.motionFresh()
          && displayed.speed() == 100 && displayed.rpm() == 200);
    continuity.setMotion(42, 120); // first resumed sample reseeds the median.
    displayed.applySnapshot(continuity.snapshot());
    CHECK(displayed.motionFresh() && displayed.speed() == 42 && displayed.rpm() == 120);
    continuity.clearConnection();
    displayed.applySnapshot(continuity.snapshot());
    CHECK(displayed.motionValid() && !displayed.motionFresh() && displayed.speed() == 42);

    qInfo() << "Cluster CAN protocol tests passed";
    return 0;
}
