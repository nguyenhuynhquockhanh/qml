#pragma once

#include <linux/can.h>

class EcuDataModel;

// Giai ma payload CAN doc lap voi socket, de kiem thu bang frame mau.
class CanTelemetryDecoder
{
public:
    enum FrameKind { Ignored, AdasBrake, EcmBrake, BlindSpots, Motion,
                     TurnSignals, RequestedMode, AdasStatus, Fuel, Coolant, FuelCoolant };

    explicit CanTelemetryDecoder(EcuDataModel *model);
    FrameKind applyFrame(const can_frame &frame);

private:
    EcuDataModel *m_model;
};
