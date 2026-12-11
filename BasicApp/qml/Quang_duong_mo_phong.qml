import QtQuick 2.15

QtObject {
    id: root
    property real speedKmh: 0
    property bool motionFresh: false
    property real totalKm: 12580
    property double previousMs: 0
    property real previousSpeed: 0
    property bool previousFresh: false

    // ODO mo phong theo km/h that tren dong ho, reset ve moc goc khi mo app.
    function advanceTo(nowMs) {
        if (previousMs > 0 && previousFresh && isFinite(previousSpeed) && previousSpeed > 0) {
            var elapsed = Math.max(0, Math.min(1000, nowMs - previousMs))
            totalKm += Math.min(240, previousSpeed) * elapsed / 3600000
        }
        previousMs = nowMs
        previousSpeed = speedKmh
        previousFresh = motionFresh
    }

    onMotionFreshChanged: advanceTo(Date.now())
    onSpeedKmhChanged: advanceTo(Date.now())
    Component.onCompleted: advanceTo(Date.now())

    property Timer clock: Timer {
        interval: 200
        repeat: true
        running: root.motionFresh && root.speedKmh > 0
        onTriggered: root.advanceTo(Date.now())
    }
}
