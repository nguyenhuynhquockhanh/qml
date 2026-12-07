#include "du_lieu_cum_dong_ho.h"

#include <algorithm>

EcuDataModel::EcuDataModel(QObject *parent) : QObject(parent) {}

int EcuDataModel::Median3::push(int value)
{
    if (!initialized) {
        samples[0] = samples[1] = samples[2] = value;
        initialized = true;
    }
    samples[next] = value;
    next = (next + 1) % 3;
    return std::max(std::min(samples[0], samples[1]),
                    std::min(std::max(samples[0], samples[1]), samples[2]));
}

void EcuDataModel::setRequestedModes(int mode)
{
    if (m_requestedModes == mode)
        return;
    m_requestedModes = mode;
    emit requestedModesChanged();
}

void EcuDataModel::clearRequestedModes()
{
    setRequestedModes(-1);
}

void EcuDataModel::setAdasStatus(int cc, int acc, int aeb, int reason)
{
    if (cc == m_cc && acc == m_acc && aeb == m_aeb && reason == m_reason)
        return;
    m_cc = cc;
    m_acc = acc;
    m_aeb = aeb;
    m_reason = reason;
    emit adasChanged();
}

void EcuDataModel::clearAdasStatus()
{
    setAdasStatus(-1, -1, -1, -1);
}

void EcuDataModel::setMotion(int speedKmh, int rpm)
{
    updateMotion(m_speedFilter.push(speedKmh), m_rpmFilter.push(rpm), true);
}

void EcuDataModel::updateMotion(int speedKmh, int rpm, bool valid)
{
    const bool speedUpdated = m_speed != speedKmh;
    const bool rpmUpdated = m_rpm != rpm;
    const bool validityUpdated = m_motionValid != valid;
    m_speed = speedKmh;
    m_rpm = rpm;
    m_motionValid = valid;

    // Assign the entire sample before notifying QML.
    if (speedUpdated)
        emit speedChanged();
    if (rpmUpdated)
        emit rpmChanged();
    if (validityUpdated)
        emit motionValidChanged();
}

void EcuDataModel::setBrakeSource(bool &source, bool active)
{
    const bool previous = braking();
    source = active;
    if (braking() != previous)
        emit brakingChanged();
}

void EcuDataModel::setAdasBrake(bool active)
{
    setBrakeSource(m_adasBrake, active);
}

void EcuDataModel::setEcmBrake(bool active)
{
    setBrakeSource(m_ecmBrake, active);
}

void EcuDataModel::setBlindWarnings(bool left, bool right, bool front)
{
    const bool leftUpdated = m_blindLeft != left;
    const bool rightUpdated = m_blindRight != right;
    const bool frontUpdated = m_frontWarning != front;
    m_blindLeft = left;
    m_blindRight = right;
    m_frontWarning = front;
    if (leftUpdated)
        emit blindLeftChanged();
    if (rightUpdated)
        emit blindRightChanged();
    if (frontUpdated)
        emit frontWarningChanged();
}

void EcuDataModel::setTurnSignals(bool left, bool right, bool hazard)
{
    if (m_turnLeft == left && m_turnRight == right && m_hazard == hazard)
        return;
    m_turnLeft = left;
    m_turnRight = right;
    m_hazard = hazard;
    emit turnSignalsChanged();
}

void EcuDataModel::setFuelCoolant(int fuelPercent, bool fuelValid,
                                 int coolantC, bool coolantValid)
{
    if (fuelValid) {
        const int value = m_fuelFilter.push(fuelPercent);
        const bool changed = !m_fuelValid || value != m_fuelPercent;
        m_fuelValid = true;
        m_fuelPercent = value;
        if (changed)
            emit fuelChanged();
    }
    if (coolantValid) {
        const int value = m_coolantFilter.push(coolantC);
        const bool changed = !m_coolantValid || value != m_coolantC;
        m_coolantValid = true;
        m_coolantC = value;
        if (changed)
            emit coolantChanged();
    }
}

void EcuDataModel::clearMotion()
{
    m_speedFilter.initialized = m_rpmFilter.initialized = false;
    updateMotion(0, 0, false);
}

void EcuDataModel::clearAdasBrake()
{
    setAdasBrake(false);
}

void EcuDataModel::clearEcmBrake()
{
    setEcmBrake(false);
}

void EcuDataModel::clearBlindSpots()
{
    setBlindWarnings(false, false);
}

void EcuDataModel::clearTurnSignals()
{
    setTurnSignals(false, false);
}

void EcuDataModel::clearFuel()
{
    m_fuelFilter.initialized = false;
    if (m_fuelValid) {
        m_fuelValid = false;
        emit fuelChanged();
    }
}

void EcuDataModel::clearCoolant()
{
    m_coolantFilter.initialized = false;
    if (m_coolantValid) {
        m_coolantValid = false;
        emit coolantChanged();
    }
}

void EcuDataModel::clear()
{
    clearMotion();
    clearAdasBrake();
    clearEcmBrake();
    clearBlindSpots();
    clearTurnSignals();
    clearFuel();
    clearCoolant();
    clearAdasStatus();
    clearRequestedModes();
}
