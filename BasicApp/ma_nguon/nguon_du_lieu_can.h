#pragma once

#include "giai_ma_can.h"

#include <QObject>
#include <QSocketNotifier>
#include <QTimer>

class EcuDataModel;

// Nhan frame CAN tu Linux SocketCAN, khong tao thread hay poll CPU.
class CanTelemetrySource : public QObject
{
    Q_OBJECT

public:
    CanTelemetrySource(EcuDataModel *model, const QString &interfaceName,
                       QObject *parent = nullptr);
    ~CanTelemetrySource() override;
    void start();

private:
    void connectSocket();
    void readAvailable();
    void disconnectSocket(const QString &reason);

    EcuDataModel *m_model;
    QString m_interfaceName;
    CanTelemetryDecoder m_decoder;
    int m_fd = -1;
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_reconnectTimer;
    QTimer m_motionStaleTimer;
    QTimer m_adasBrakeStaleTimer;
    QTimer m_ecmBrakeStaleTimer;
    QTimer m_blindStaleTimer;
    QTimer m_turnStaleTimer;
    QTimer m_modeStaleTimer;
    QTimer m_statusStaleTimer;
    QTimer m_fuelStaleTimer;
    QTimer m_coolantStaleTimer;
    QString m_lastError;
};
