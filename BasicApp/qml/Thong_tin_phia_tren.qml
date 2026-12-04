import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property date currentDateTime: new Date()
    property int requestedModes: -1
    property int ccState: -1
    property int accState: -1
    property int aebState: -1
    property int adasReason: -1

    readonly property var ccLabels: ["OFF", "STANDBY", "ACTIVE", "OVERRIDE", "CANCELLED", "FAULT"]
    readonly property var accLabels: ["OFF", "STANDBY", "FREE", "CRAWL", "OVERRIDE",
                                     "STOP", "STOP", "HOLD", "CANCELLED", "FAULT"]
    readonly property var aebLabels: ["OFF", "READY", "WARNING", "BRAKING", "RECOVERY", "FAULT"]
    readonly property var reasonLabels: ["", "RESELECT", "MODE", "MODE TIMEOUT", "SPEED TIMEOUT",
                                         "PEDAL TIMEOUT", "FRONT SENSOR", "DRIVER BRAKE", "AEB",
                                         "DRIVER ACCEL", "SPEED RANGE", "CAN", "TASK", "ECM FORMAT", "STARTUP"]
    property bool requestWaiting: false
    property bool hadAdasStatus: false
    onAebStateChanged: if (aebState >= 0) hadAdasStatus = true
    readonly property bool statusMissing: aebState < 0
    readonly property bool requestNeedsStatus: requestedModes >= 0 && (requestedModes & 3) !== 0 && statusMissing
    onRequestNeedsStatusChanged: {
        requestWaiting = requestNeedsStatus && !hadAdasStatus
        if (requestWaiting) requestTimer.restart()
        else requestTimer.stop()
    }
    Timer {
        id: requestTimer
        interval: 500
        onTriggered: root.requestWaiting = false
    }
    readonly property bool aebPriority: aebState >= 2 && aebState <= 4
    readonly property string requestedCruise: requestedModes < 0 ? ""
        : (requestedModes & 2) ? "CC" : (requestedModes & 1) ? "ACC" : ""
    readonly property bool pendingRequest: !aebPriority && requestedCruise !== ""
        && ccState <= 0 && accState <= 0 && (statusMissing || (aebState <= 1 && adasReason <= 0))
    readonly property string modeName: adasReason === 14 && !statusMissing ? "ADAS" : pendingRequest ? requestedCruise : aebPriority ? "AEB" : accState > 0 ? "ACC"
                                       : ccState > 0 ? "CC" : aebState > 0 ? "AEB" : "ADAS"
    readonly property string stateText: pendingRequest ? (statusMissing && !requestWaiting ? "ADAS OFFLINE" : "REQUESTED") : aebState < 0 ? "ADAS OFFLINE" : aebPriority ? aebLabels[aebState]
        : accState > 0 ? accLabels[accState] : ccState > 0 ? ccLabels[ccState] : aebLabels[aebState]
    readonly property string detailText: adasReason > 0 && adasReason < reasonLabels.length
        && (stateText === "FAULT" || stateText === "CANCELLED" || stateText === "STANDBY")
        ? stateText + " · " + reasonLabels[adasReason] : stateText

    // Cum thong tin tren cung: gio/ngay, cap so va trang thai ADAS.
    Item {
        id: topInformation
        z: 4
        x: 352
        y: 120
        width: 320
        height: 61

        Column {
            x: 0
            y: 1
            width: 100
            spacing: -1

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Qt.formatTime(root.currentDateTime, "hh:mm AP")
                color: "#e9f0f5"
                font.pixelSize: 17
                font.weight: Font.Medium
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: Qt.formatDate(root.currentDateTime, "dd/MM/yyyy")
                color: "#728696"
                font.pixelSize: 9
                font.letterSpacing: 0.7
            }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: -4
            text: "D"
            color: "#f8fbfd"
            font.pixelSize: 30
            font.weight: Font.Medium
        }

        Column {
            x: 208
            y: 0
            width: 122
            spacing: 0

            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.modeName
                color: root.aebState === 3 ? "#ff4665" : "#e9f0f5"
                font.pixelSize: 17
                font.weight: Font.Medium
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: root.detailText
                color: root.stateText === "FAULT" || root.stateText === "ADAS OFFLINE" || root.aebPriority ? "#ffb063" : "#9ab5c5"
                font.pixelSize: 10
                minimumPixelSize: 8
                fontSizeMode: Text.HorizontalFit
            }
        }

        Rectangle {
            x: 80
            y: 42
            width: 160
            height: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#001a2b" }
                GradientStop { position: 0.5; color: "#157db6" }
                GradientStop { position: 1.0; color: "#001a2b" }
            }
        }
    }
}
