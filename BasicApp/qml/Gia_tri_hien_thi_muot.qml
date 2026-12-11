import QtQuick 2.15

// EMA chi cho trinh bay. CAN, timeout, buffer va ODO khong doi.
Item {
    id: root
    property real targetValue: 0
    property bool valueValid: false
    property real minValue: 0
    property real maxValue: 240
    property real newSampleWeight: 0.10
    property real referenceIntervalMs: 16
    property real displayedValue: minValue
    property double previousUpdateMs: 0
    readonly property real boundedTarget: isFinite(targetValue)
        ? Math.max(minValue, Math.min(maxValue, targetValue)) : displayedValue
    readonly property real settleEpsilon: Math.max(0.01, (maxValue - minValue) * 0.0005)
    readonly property bool moving: valueValid && isFinite(targetValue)
        && Math.abs(boundedTarget - displayedValue) > 0

    onMovingChanged: previousUpdateMs = Date.now()
    onValueValidChanged: previousUpdateMs = Date.now()
    onVisibleChanged: previousUpdateMs = Date.now()

    function advanceTo(nowMs) {
        var elapsed = Math.max(0, Math.min(100, nowMs - previousUpdateMs))
        previousUpdateMs = nowMs
        if (!valueValid || !isFinite(targetValue) || elapsed <= 0)
            return
        var weight = Math.max(0.001, Math.min(1, newSampleWeight))
        // 16 ms: y = 0.90*y + 0.10*x. Cung dap ung khi nhip Timer dao dong.
        var alpha = 1 - Math.pow(1 - weight, elapsed / Math.max(1, referenceIntervalMs))
        var next = displayedValue + alpha * (boundedTarget - displayedValue)
        displayedValue = Math.abs(next - boundedTarget) <= settleEpsilon ? boundedTarget : next
    }

    Timer {
        interval: 16
        repeat: true
        running: root.valueValid && root.visible && root.moving
        onTriggered: root.advanceTo(Date.now())
    }
}
