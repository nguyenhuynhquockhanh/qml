#include "du_lieu_cum_dong_ho.h"

#include <algorithm>

EcuDataModel::EcuDataModel(QObject *parent) : QObject(parent) {}

EcuDataSnapshot EcuDataModel::snapshot() const
{
    EcuDataSnapshot s;
    s.speed = m_speed; s.rpm = m_rpm; s.motionValid = m_motionValid; s.motionFresh = m_motionFresh;
    s.requestedModes = m_requestedModes;
    s.cc = m_cc; s.acc = m_acc; s.aeb = m_aeb; s.reason = m_reason;
    s.adasBrake = m_adasBrake; s.ecmBrake = m_ecmBrake;
    s.blindLeft = m_blindLeft; s.blindRight = m_blindRight;
    s.frontWarning = m_frontWarning;
    s.turnLeft = m_turnLeft; s.turnRight = m_turnRight; s.hazard = m_hazard;
    s.fuelPercent = m_fuelPercent; s.fuelValid = m_fuelValid;
    s.coolantC = m_coolantC; s.coolantValid = m_coolantValid;
    return s;
}

void EcuDataModel::applySnapshot(const EcuDataSnapshot &s)
{
    // The receive-side model has already filtered every accepted sample.
    // Do not feed the GUI snapshot through Median3 a second time.
    const EcuDataSnapshot old = snapshot();
    m_speed = s.speed; m_rpm = s.rpm; m_motionValid = s.motionValid; m_motionFresh = s.motionFresh;
    m_requestedModes = s.requestedModes;
    m_cc = s.cc; m_acc = s.acc; m_aeb = s.aeb; m_reason = s.reason;
    m_adasBrake = s.adasBrake; m_ecmBrake = s.ecmBrake;
    m_blindLeft = s.blindLeft; m_blindRight = s.blindRight;
    m_frontWarning = s.frontWarning;
    m_turnLeft = s.turnLeft; m_turnRight = s.turnRight; m_hazard = s.hazard;
    m_fuelPercent = s.fuelPercent; m_fuelValid = s.fuelValid;
    m_coolantC = s.coolantC; m_coolantValid = s.coolantValid;
    // Assign the complete snapshot before any QML observer can read it.
    if (old.speed != s.speed) emit speedChanged();
    if (old.rpm != s.rpm) emit rpmChanged();
    if (old.motionValid != s.motionValid) emit motionValidChanged();
    if (old.motionFresh != s.motionFresh) emit motionFreshChanged();
    if (old.requestedModes != s.requestedModes) emit requestedModesChanged();
    if (old.cc != s.cc || old.acc != s.acc || old.aeb != s.aeb || old.reason != s.reason)
        emit adasChanged();
    if ((old.adasBrake || old.ecmBrake) != braking()) emit brakingChanged();
    if (old.blindLeft != s.blindLeft) emit blindLeftChanged();
    if (old.blindRight != s.blindRight) emit blindRightChanged();
    if (old.frontWarning != s.frontWarning) emit frontWarningChanged();
    if (old.turnLeft != s.turnLeft || old.turnRight != s.turnRight || old.hazard != s.hazard)
        emit turnSignalsChanged();
    if (old.fuelPercent != s.fuelPercent || old.fuelValid != s.fuelValid) emit fuelChanged();
    if (old.coolantC != s.coolantC || old.coolantValid != s.coolantValid) emit coolantChanged();
}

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
    updateMotion(m_speedFilter.push(speedKmh), m_rpmFilter.push(rpm), true, true);
}

void EcuDataModel::updateMotion(int speedKmh, int rpm, bool valid, bool fresh)
{
    const bool speedUpdated = m_speed != speedKmh;
    const bool rpmUpdated = m_rpm != rpm;
    const bool validityUpdated = m_motionValid != valid;
    const bool freshnessUpdated = m_motionFresh != fresh;
    m_speed = speedKmh;
    m_rpm = rpm;
    m_motionValid = valid;
    m_motionFresh = fresh;

    // Assign the entire sample before notifying QML.
    if (speedUpdated)
        emit speedChanged();
    if (rpmUpdated)
        emit rpmChanged();
    if (validityUpdated)
        emit motionValidChanged();
    if (freshnessUpdated)
        emit motionFreshChanged();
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
    updateMotion(0, 0, false, false);
}

void EcuDataModel::markMotionStale()
{
    m_speedFilter.initialized = m_rpmFilter.initialized = false;
    updateMotion(m_speed, m_rpm, m_motionValid, false);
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
    clearNonMotion();
}

void EcuDataModel::clearConnection()
{
    markMotionStale();
    clearNonMotion();
}

void EcuDataModel::clearNonMotion()
{
    clearAdasBrake();
    clearEcmBrake();
    clearBlindSpots();
    clearTurnSignals();
    clearFuel();
    clearCoolant();
    clearAdasStatus();
    clearRequestedModes();
}
