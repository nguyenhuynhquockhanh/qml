#pragma once

#include "du_lieu_cum_dong_ho.h"
#include <QMutex>
#include <QMutexLocker>

// Fixed-size latest-state mailbox. No signal or allocation per received frame.
class CanSnapshotBuffer
{
public:
    void store(const EcuDataSnapshot &state)
    {
        QMutexLocker lock(&m_mutex);
        m_state = state;
        ++m_revision;
    }
    bool take(EcuDataSnapshot &state, quint64 &revision)
    {
        QMutexLocker lock(&m_mutex);
        if (revision == m_revision) return false;
        state = m_state;
        revision = m_revision;
        return true;
    }
private:
    QMutex m_mutex;
    EcuDataSnapshot m_state;
    quint64 m_revision = 0;
};
