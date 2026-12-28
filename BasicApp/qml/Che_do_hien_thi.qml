import QtQuick 2.15

QtObject {
    id: root
    property int requestedModes: -1
    property int ccState: -1
    property int accState: -1
    property int aebState: -1
    property int holdMs: 5000
    property int debounceMs: 150
    property string displayName: "ADAS"
    property string pendingName: "ADAS"
    property bool ready: false
    readonly property bool inputAvailable: requestedModes >= 0 || aebState >= 0
    readonly property bool confirmed: inputAvailable &&
        ((displayName === "CC" && ccState === 2) ||
         // 051: CRUISE, FOLLOW, OVERRIDE (tang ga tam thoi), STOP va HOLD.
         (displayName === "ACC" && (accState === 2 || accState === 3 || accState === 4 ||
                                    accState === 6 || accState === 7)) ||
         (displayName === "AEB" && aebState >= 1 && aebState <= 4))

    function selectMode() {
        // AEB can thiep phanh duoc uu tien; WARNING khong cuop nhan CC/ACC.
        if (aebState === 3 || aebState === 4) return "AEB"
        if (requestedModes >= 0) {
            if (requestedModes & 2) return "CC"
            if (requestedModes & 1) return "ACC"
            return (requestedModes & 4) ? "AEB" : "ADAS"
        }
        // Suspended/fault van la che do ACC/CC, khong phai doi sang AEB.
        if (accState > 0) return "ACC"
        if (ccState > 0) return "CC"
        return aebState > 0 ? "AEB" : "ADAS"
    }

    function refresh() {
        if (!ready) return
        // Doc truc tiep input trong change handler; binding phu thuoc co the
        // chua duoc Qt cap nhat o cung luot notify (nhat la AEB can hien ngay).
        if (requestedModes < 0 && aebState < 0) {
            settle.stop()
            if (!expiry.running) expiry.start()
            return
        }
        expiry.stop()
        var candidate = selectMode()
        if (aebState === 3 || aebState === 4) {
            settle.stop()
            displayName = candidate
        } else if (candidate === displayName) {
            settle.stop()
        } else if (candidate !== pendingName || !settle.running) {
            pendingName = candidate
            settle.restart()
        }
    }

    onRequestedModesChanged: refresh()
    onCcStateChanged: refresh()
    onAccStateChanged: refresh()
    onAebStateChanged: refresh()
    Component.onCompleted: { ready = true; refresh() }

    property Timer settle: Timer {
        interval: root.debounceMs
        onTriggered: root.displayName = root.pendingName
    }
    property Timer expiry: Timer {
        interval: root.holdMs
        onTriggered: root.displayName = "ADAS"
    }
}
