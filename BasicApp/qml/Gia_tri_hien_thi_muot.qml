import QtQuick 2.15

// Chi noi suy phan trinh bay. Du lieu CAN, timeout va ODO giu nguyen.
Item {
    id: root
    property real targetValue: 0
    property bool valueValid: false
    property real minValue: 0
    property real maxValue: 240
    // Toc do quet theo toan thang, khong theo do lon buoc CAN.
    property real fullScaleTravelMs: 800
    property int easingMs: 160
    property real displayedValue: minValue
    readonly property bool moving: followAnimation.running

    function followTarget() {
        if (valueValid && isFinite(targetValue))
            displayedValue = Math.max(minValue, Math.min(maxValue, targetValue))
    }

    onTargetValueChanged: followTarget()
    onValueValidChanged: {
        followBehavior.enabled = valueValid
        if (valueValid) {
            followTarget()
        } else {
            // Ghi gia tri hien tai khi Behavior tat de dung ngay animation cu.
            displayedValue = displayedValue
        }
    }
    onMinValueChanged: followTarget()
    onMaxValueChanged: followTarget()
    Component.onCompleted: followTarget()

    Behavior on displayedValue {
        id: followBehavior
        SmoothedAnimation {
            id: followAnimation
            velocity: Math.max(1, root.maxValue - root.minValue)
                      * 1000 / Math.max(1, root.fullScaleTravelMs)
            maximumEasingTime: root.easingMs
            // Nha ga thi doi huong tu gia tri dang ve, khong vuot muc tieu cu.
            reversingMode: SmoothedAnimation.Immediate
        }
    }
}
