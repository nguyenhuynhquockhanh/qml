#include "giai_ma_can.h"
#include "du_lieu_cum_dong_ho.h"

#include <cstdint>

namespace {
constexpr std::uint8_t unavailable = 0xFF;

bool distanceWarning(std::uint8_t level, std::uint8_t distanceCm)
{
    // A missing or inconsistent pair must never light this side.
    if (distanceCm < 2 || distanceCm == unavailable)
        return false;
    if (level == 1)
        return distanceCm <= 10;
    if (level == 2)
        return distanceCm > 10 && distanceCm <= 20;
    return level == 3 && distanceCm > 20 && distanceCm <= 50;
}
}

CanTelemetryDecoder::CanTelemetryDecoder(EcuDataModel *model)
    : m_model(model)
{
}

CanTelemetryDecoder::FrameKind CanTelemetryDecoder::applyFrame(
        const can_frame &frame)
{
    // Accept standard data frames only (no extended, remote or error frames).
    if (frame.can_id & ~CAN_SFF_MASK)
        return Ignored;

    switch (frame.can_id) {
    case 0x010:
    case 0x011:
        if (frame.can_dlc != 1 || frame.data[0] > 1)
            return Ignored;
        if (frame.can_id == 0x010) {
            m_model->setAdasBrake(frame.data[0] == 1);
            return AdasBrake;
        }
        m_model->setEcmBrake(frame.data[0] == 1);
        return EcmBrake;

    case 0x021:
        // 021 carries measured RPM and km/h only.
        if (frame.can_dlc != 2 || frame.data[1] > 240)
            return Ignored;
        m_model->setMotion(frame.data[1], int(frame.data[0]) * 10);
        return Motion;

    case 0x030:
        if (frame.can_dlc != 6)
            return Ignored;
        // Each sensor independently validates its level/distance pair.
        m_model->setBlindWarnings(distanceWarning(frame.data[0], frame.data[1]),
                                  distanceWarning(frame.data[4], frame.data[5]),
                                  distanceWarning(frame.data[2], frame.data[3]));
        return BlindSpots;

    case 0x050:
        if (frame.can_dlc != 1 || frame.data[0] > 7 || (frame.data[0] & 3) == 3)
            return Ignored;
        m_model->setRequestedModes(frame.data[0]);
        return RequestedMode;

    case 0x051:
        if (frame.can_dlc != 8 || (frame.data[0] != 1 && frame.data[0] != 2 && frame.data[0] != 3 && frame.data[0] != 4) || frame.data[1] > 5
                || frame.data[2] > 9 || frame.data[3] > 5)
            return Ignored;
        // Version 4 defines all six flag bits, speed limits and reason 0..14.
        // Do not turn malformed payloads into a fresh mode heartbeat. Earlier
        // versions retain their existing decoder contract.
        if (frame.data[0] == 4 && ((frame.data[4] & 0xC0) != 0
                || frame.data[5] > 240 || frame.data[6] > 240 || frame.data[7] > 14))
            return Ignored;
        m_model->setAdasStatus(frame.data[1], frame.data[2], frame.data[3], frame.data[7]);
        return AdasStatus;

    case 0x060: {
        if (frame.can_dlc != 1)
            return Ignored;
        const std::uint8_t bits = frame.data[0];
        if (bits != 0x00 && bits != 0x01 && bits != 0x04 && bits != 0x07)
            return Ignored;
        m_model->setTurnSignals((bits & 0x01) != 0, (bits & 0x04) != 0,
                                (bits & 0x02) != 0);
        return TurnSignals;
    }

    case 0x070: {
        if (frame.can_dlc != 2 && frame.can_dlc != 8)
            return Ignored;
        const bool fuel = frame.data[0] <= 100;
        const bool coolant = frame.data[1] <= 100;
        m_model->setFuelCoolant(frame.data[0], fuel, frame.data[1], coolant);
        if (fuel && coolant)
            return FuelCoolant;
        if (fuel)
            return Fuel;
        return coolant ? Coolant : Ignored;
    }

    default:
        return Ignored;
    }
}
