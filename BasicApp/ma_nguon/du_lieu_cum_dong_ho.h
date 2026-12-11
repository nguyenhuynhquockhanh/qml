#pragma once

#include <QObject>

// Value-only copy crossing the CAN/GUI boundary. No QObject is shared.
struct EcuDataSnapshot
{
    int speed = 0, rpm = 0;
    bool motionValid = false, motionFresh = false;
    int requestedModes = -1, cc = -1, acc = -1, aeb = -1, reason = -1;
    bool adasBrake = false, ecmBrake = false;
    bool blindLeft = false, blindRight = false, frontWarning = false;
    bool turnLeft = false, turnRight = false, hazard = false;
    int fuelPercent = 0, coolantC = 0;
    bool fuelValid = false, coolantValid = false;
};

// Giao dien doc du lieu da giai ma; transport CAN nam ngoai QML.
class EcuDataModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(int rpm READ rpm NOTIFY rpmChanged)
    Q_PROPERTY(bool motionValid READ motionValid NOTIFY motionValidChanged)
    Q_PROPERTY(bool motionFresh READ motionFresh NOTIFY motionFreshChanged)
    Q_PROPERTY(int requestedModes READ requestedModes NOTIFY requestedModesChanged)
    Q_PROPERTY(int ccState READ ccState NOTIFY adasChanged)
    Q_PROPERTY(int accState READ accState NOTIFY adasChanged)
    Q_PROPERTY(int aebState READ aebState NOTIFY adasChanged)
    Q_PROPERTY(int adasReason READ adasReason NOTIFY adasChanged)
    Q_PROPERTY(bool braking READ braking NOTIFY brakingChanged)
    Q_PROPERTY(bool blindLeft READ blindLeft NOTIFY blindLeftChanged)
    Q_PROPERTY(bool blindRight READ blindRight NOTIFY blindRightChanged)
    Q_PROPERTY(bool frontWarning READ frontWarning NOTIFY frontWarningChanged)
    Q_PROPERTY(bool turnLeft READ turnLeft NOTIFY turnSignalsChanged)
    Q_PROPERTY(bool turnRight READ turnRight NOTIFY turnSignalsChanged)
    Q_PROPERTY(bool hazard READ hazard NOTIFY turnSignalsChanged)
    Q_PROPERTY(int fuelPercent READ fuelPercent NOTIFY fuelChanged)
    Q_PROPERTY(bool fuelValid READ fuelValid NOTIFY fuelChanged)
    Q_PROPERTY(int coolantC READ coolantC NOTIFY coolantChanged)
    Q_PROPERTY(bool coolantValid READ coolantValid NOTIFY coolantChanged)

public:
    explicit EcuDataModel(QObject *parent = nullptr);
    EcuDataSnapshot snapshot() const;
    void applySnapshot(const EcuDataSnapshot &state);

    int speed() const { return m_speed; }
    int rpm() const { return m_rpm; }
    bool motionValid() const { return m_motionValid; }
    bool motionFresh() const { return m_motionFresh; }
    // -1 means that the cluster has no fresh ADAS status.
    int requestedModes() const { return m_requestedModes; }
    int ccState() const { return m_cc; }
    int accState() const { return m_acc; }
    int aebState() const { return m_aeb; }
    int adasReason() const { return m_reason; }
    bool braking() const { return m_adasBrake || m_ecmBrake; }
    bool blindLeft() const { return m_blindLeft; }
    bool blindRight() const { return m_blindRight; }
    bool frontWarning() const { return m_frontWarning; }
    bool turnLeft() const { return m_turnLeft; }
    bool turnRight() const { return m_turnRight; }
    bool hazard() const { return m_hazard; }
    int fuelPercent() const { return m_fuelPercent; }
    bool fuelValid() const { return m_fuelValid; }
    int coolantC() const { return m_coolantC; }
    bool coolantValid() const { return m_coolantValid; }

    void setMotion(int speedKmh, int rpm);
    void setAdasBrake(bool active);
    void setEcmBrake(bool active);
    void setBlindWarnings(bool left, bool right, bool front = false);
    void setTurnSignals(bool left, bool right, bool hazard = false);
    void setFuelCoolant(int fuelPercent, bool fuelValid,
                        int coolantC, bool coolantValid);

    void clearMotion();
    void markMotionStale();
    void clearConnection();
    void clearAdasBrake();
    void clearEcmBrake();
    void clearBlindSpots();
    void clearTurnSignals();
    void clearFuel();
    void clearCoolant();
    void setRequestedModes(int mode);
    void clearRequestedModes();
    void setAdasStatus(int cc, int acc, int aeb, int reason);
    void clearAdasStatus();
    void clear();

signals:
    void requestedModesChanged();
    void adasChanged();
    void speedChanged();
    void rpmChanged();
    void motionValidChanged();
    void motionFreshChanged();
    void brakingChanged();
    void blindLeftChanged();
    void blindRightChanged();
    void frontWarningChanged();
    void turnSignalsChanged();
    void fuelChanged();
    void coolantChanged();

private:
    void updateMotion(int speedKmh, int rpm, bool valid, bool fresh);
    void clearNonMotion();
    void setBrakeSource(bool &source, bool active);

    // Last three accepted samples, seeded from the first sample after a timeout.
    struct Median3 {
        int samples[3] = {};
        int next = 0;
        bool initialized = false;
        int push(int value);
    };
    Median3 m_speedFilter, m_rpmFilter, m_fuelFilter, m_coolantFilter;
    int m_requestedModes = -1;
    int m_cc = -1, m_acc = -1, m_aeb = -1, m_reason = -1;
    int m_speed = 0;
    int m_rpm = 0;
    bool m_motionValid = false;
    bool m_motionFresh = false;
    bool m_adasBrake = false;
    bool m_ecmBrake = false;
    bool m_blindLeft = false;
    bool m_blindRight = false;
    bool m_frontWarning = false;
    bool m_turnLeft = false;
    bool m_turnRight = false;
    bool m_hazard = false;
    int m_fuelPercent = 0;
    bool m_fuelValid = false;
    int m_coolantC = 0;
    bool m_coolantValid = false;
};
