import QtQuick 2.15
import QtQuick.Window 2.15
import "qml"

Window {
    id: window
    readonly property real designWidth: 1024
    readonly property real designHeight: 600
    readonly property real layoutScale: Math.min(width / designWidth,
                                                  height / designHeight)
    readonly property real rasterScale: Math.max(1,
                                                 Math.min(4,
                                                          layoutScale
                                                          * Screen.devicePixelRatio))
    readonly property real detailRenderScale: Math.max(2, rasterScale)
    readonly property bool runningOnEglfs:
        typeof piEglfs !== "undefined" && piEglfs

    width: designWidth
    height: designHeight
    visible: true
    title: "Instrument Cluster"
    color: "#e8ecef"

    readonly property bool hasTelemetry: typeof ecuTelemetry !== "undefined"
    readonly property real speedVal: hasTelemetry ? ecuTelemetry.speed : 0
    readonly property real rpmVal: hasTelemetry ? ecuTelemetry.rpm : 0
    readonly property bool motionValid: hasTelemetry && ecuTelemetry.motionValid
    readonly property bool motionFresh: hasTelemetry && ecuTelemetry.motionFresh
    readonly property bool braking: hasTelemetry && ecuTelemetry.braking
    readonly property bool turnLeft: hasTelemetry && ecuTelemetry.turnLeft
    readonly property bool turnRight: hasTelemetry && ecuTelemetry.turnRight
    readonly property bool blindLeftActive: hasTelemetry && ecuTelemetry.blindLeft
    readonly property bool blindRightActive: hasTelemetry && ecuTelemetry.blindRight
    readonly property bool hazardActive: hasTelemetry && ecuTelemetry.hazard
    readonly property bool frontWarningActive: hasTelemetry && ecuTelemetry.frontWarning
    readonly property int fuelPercent: hasTelemetry ? ecuTelemetry.fuelPercent : 0
    readonly property bool fuelValid: hasTelemetry && ecuTelemetry.fuelValid
    readonly property int coolantC: hasTelemetry ? ecuTelemetry.coolantC : 0
    readonly property bool coolantValid: hasTelemetry && ecuTelemetry.coolantValid
    property date currentDateTime: new Date()
    property string driveMode: "Driving"
    readonly property int remainingRange: fuelValid
        ? Math.round(fuelPercent * tankLiters / fuelLitersPer100Km)
        : -1
    Quang_duong_mo_phong {
        id: trip
        speedKmh: window.speedVal
        motionFresh: window.motionFresh
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: window.currentDateTime = new Date()
    }

    Giao_dien_cum_dong_ho {
        anchors.centerIn: parent
        transformOrigin: Item.Center
        scale: window.layoutScale
        rasterScale: window.rasterScale
        detailRenderScale: window.detailRenderScale
        runningOnEglfs: window.runningOnEglfs
        speedVal: window.speedVal
        rpmVal: window.rpmVal
        motionValid: window.motionValid
        motionFresh: window.motionFresh
        braking: window.braking
        turnLeft: window.turnLeft
        turnRight: window.turnRight
        fuelPercent: window.fuelPercent
        fuelValid: window.fuelValid
        coolantC: window.coolantC
        coolantValid: window.coolantValid
        blindLeftActive: window.blindLeftActive
        blindRightActive: window.blindRightActive
        hazardActive: window.hazardActive
        frontWarningActive: window.frontWarningActive
        currentDateTime: window.currentDateTime
        requestedModes: window.hasTelemetry ? ecuTelemetry.requestedModes : -1
        ccState: window.hasTelemetry ? ecuTelemetry.ccState : -1
        accState: window.hasTelemetry ? ecuTelemetry.accState : -1
        aebState: window.hasTelemetry ? ecuTelemetry.aebState : -1
        adasReason: window.hasTelemetry ? ecuTelemetry.adasReason : -1
        driveMode: window.driveMode
        remainingRange: window.remainingRange
        odometer: trip.totalKm
    }
}
