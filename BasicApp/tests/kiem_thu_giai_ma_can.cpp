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
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9, 40, 0})) == Kind::Motion);
    CHECK(model.motionValid() && model.rpm() == 210 && model.speed() == 185);
    CHECK(decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9, 0xFF, 1})) == Kind::Motion);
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

    // 0x030 layout is three level/distance pairs: left, front, right.
    CHECK(decoder.applyFrame(makeFrame(0x030, {1, 100, 2, 40, 3, 10}))
          == Kind::BlindSpots);
    CHECK(model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {2, 50, 3, 10, 1, 51}))
          == Kind::BlindSpots);
    CHECK(model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {1, 101, 1, 70, 1, 254})) == Kind::BlindSpots);
    CHECK(!model.blindLeft() && !model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {0xFF, 0xFF, 3, 10, 3, 20}))
          == Kind::BlindSpots);
    CHECK(!model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {2, 21, 3, 10, 0xFF, 0xFF}))
          == Kind::BlindSpots);
    CHECK(model.blindLeft() && !model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {2, 51, 0, 0, 2, 50}))
          == Kind::BlindSpots);
    CHECK(!model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {3, 0xFF, 1, 100, 0xFF, 10}))
          == Kind::BlindSpots);
    CHECK(!model.blindLeft() && !model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {3, 0, 1, 100, 3, 2}))
          == Kind::BlindSpots);
    CHECK(!model.blindLeft() && model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {3, 2, 1, 100, 3, 1}))
          == Kind::BlindSpots);
    CHECK(model.blindLeft() && !model.blindRight());
    CHECK(decoder.applyFrame(makeFrame(0x030, {2, 30, 1, 80, 3, 12, 0}))
          == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x030, {3, 5, 7})) == Kind::Ignored);
    CHECK(model.blindLeft() && !model.blindRight());

    CHECK(decoder.applyFrame(makeFrame(0x060, {0x01})) == Kind::TurnSignals);
    CHECK(model.turnLeft() && !model.turnRight());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x04})) == Kind::TurnSignals);
    CHECK(!model.turnLeft() && model.turnRight());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x07})) == Kind::TurnSignals);
    CHECK(model.turnLeft() && model.turnRight());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x02})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x060, {0, 0})) == Kind::Ignored);
    CHECK(model.turnLeft() && model.turnRight());
    CHECK(decoder.applyFrame(makeFrame(0x060, {0x00})) == Kind::TurnSignals);
    CHECK(!model.turnLeft() && !model.turnRight());

    CHECK(decoder.applyFrame(makeFrame(0x070, {72, 95})) == Kind::FuelCoolant);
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
    CHECK(decoder.applyFrame(makeFrame(0x051, {3, 0, 0, 0, 0, 0, 0, 0})) == Kind::Ignored);

    CHECK(decoder.applyFrame(makeFrame(0x040, {0})) == Kind::Ignored);
    CHECK(decoder.applyFrame(makeFrame(0x050, {6})) == Kind::RequestedMode);
    CHECK(model.requestedModes() == 6 && model.ccState() == 0);
    CHECK(decoder.applyFrame(makeFrame(0x050, {7})) == Kind::Ignored);
    CHECK(model.requestedModes() == 6);
    CHECK(decoder.applyFrame(makeFrame(0x051, {0, 0, 0, 0, 0, 0, 0, 0})) == Kind::Ignored);
    decoder.applyFrame(makeFrame(0x021, {0x15, 0xB9}));
    decoder.applyFrame(makeFrame(0x010, {1}));
    decoder.applyFrame(makeFrame(0x011, {1}));
    decoder.applyFrame(makeFrame(0x030, {2, 50, 1, 90, 3, 15}));
    decoder.applyFrame(makeFrame(0x060, {0x07}));
    decoder.applyFrame(makeFrame(0x070, {72, 95}));
    model.clear();
    CHECK(!model.motionValid() && model.speed() == 0 && model.rpm() == 0);
    CHECK(!model.braking() && !model.blindLeft() && !model.blindRight());
    CHECK(!model.turnLeft() && !model.turnRight());
    CHECK(!model.fuelValid() && !model.coolantValid());
    CHECK(model.ccState() == -1 && model.accState() == -1 && model.aebState() == -1);

    qInfo() << "Cluster CAN protocol tests passed";
    return 0;
}
