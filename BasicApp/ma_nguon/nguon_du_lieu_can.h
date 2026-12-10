#pragma once

#include <QObject>
#include <QThread>
#include <QTimer>
#include <memory>

class EcuDataModel;
class CanSnapshotBuffer;

// GUI publisher. Socket, decoder and stale timers live in the receive thread.
class CanTelemetrySource : public QObject
{
    Q_OBJECT
public:
    CanTelemetrySource(EcuDataModel *model, const QString &interfaceName,
                       QObject *parent = nullptr);
    ~CanTelemetrySource() override;
    void start();
private:
    EcuDataModel *m_model;
    QString m_interfaceName;
    std::unique_ptr<CanSnapshotBuffer> m_buffer;
    QThread m_receiveThread;
    QTimer m_displayTimer;
    quint64 m_displayRevision = 0;
};
