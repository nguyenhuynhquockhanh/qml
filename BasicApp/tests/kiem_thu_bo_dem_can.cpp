#include "../ma_nguon/bo_dem_can.h"

#include <QCoreApplication>
#include <QThread>
#include <atomic>
#include <cstdio>

#define CHECK(condition) do { \
    if (!(condition)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #condition); return 1; } \
} while (false)

namespace {
EcuDataSnapshot sample(int sequence)
{
    EcuDataSnapshot s;
    s.speed = sequence;
    s.rpm = sequence * 3;
    s.fuelPercent = sequence % 101;
    s.coolantC = (sequence * 7) % 101;
    s.motionValid = true;
    s.hazard = sequence % 2 != 0;
    s.frontWarning = sequence % 3 != 0;
    return s;
}

bool coherent(const EcuDataSnapshot &s)
{
    return s.rpm == s.speed * 3 && s.fuelPercent == s.speed % 101
            && s.coolantC == (s.speed * 7) % 101 && s.motionValid
            && s.hazard == (s.speed % 2 != 0)
            && s.frontWarning == (s.speed % 3 != 0);
}

class Producer final : public QThread
{
public:
    Producer(CanSnapshotBuffer &buffer, std::atomic<bool> &done)
        : m_buffer(buffer), m_done(done) {}
protected:
    void run() override
    {
        for (int i = 1; i <= 100000; ++i) m_buffer.store(sample(i));
        m_done.store(true, std::memory_order_release);
    }
private:
    CanSnapshotBuffer &m_buffer;
    std::atomic<bool> &m_done;
};
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    CanSnapshotBuffer buffer;
    EcuDataSnapshot state;
    quint64 revision = 0;
    CHECK(!buffer.take(state, revision));
    // A stalled GUI gets the latest state, never a playback queue of old frames.
    for (int i = 1; i <= 10000; ++i) buffer.store(sample(i));
    CHECK(buffer.take(state, revision));
    CHECK(state.speed == 10000 && coherent(state));
    CHECK(!buffer.take(state, revision));
    buffer.store(sample(10001));
    CHECK(buffer.take(state, revision));
    CHECK(state.speed == 10001 && coherent(state));

    // Concurrent producer/GUI-style reads must copy one whole state each time.
    CanSnapshotBuffer concurrent;
    std::atomic<bool> done(false);
    Producer producer(concurrent, done);
    revision = 0;
    quint64 previous = 0;
    bool valid = true;
    producer.start();
    while (!done.load(std::memory_order_acquire)) {
        if (concurrent.take(state, revision)) {
            valid = valid && coherent(state) && revision > previous;
            previous = revision;
        } else {
            QThread::yieldCurrentThread();
        }
    }
    producer.wait();
    concurrent.take(state, revision);
    CHECK(valid && coherent(state));
    CHECK(state.speed == 100000 && revision == 100000);
    std::puts("PASS Qt CAN buffer: latest-state coalescing and 100000 concurrent coherent writes");
    return 0;
}
