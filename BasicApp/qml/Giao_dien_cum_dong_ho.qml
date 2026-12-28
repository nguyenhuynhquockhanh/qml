import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600

    property real rasterScale: 1
    property real detailRenderScale: 2
    property bool runningOnEglfs: false
    property real speedVal: 0
    property real rpmVal: 0
    property bool motionValid: false
    property bool motionFresh: false
    property bool braking: false
    property bool turnLeft: false
    property bool turnRight: false
    property bool blindLeftActive: false
    property bool blindRightActive: false
    property bool hazardActive: false
    property bool frontWarningActive: false
    property int fuelPercent: 0
    property bool fuelValid: false
    property int coolantC: 0
    property bool coolantValid: false
    property date currentDateTime: new Date()
    property int requestedModes: -1
    property int ccState: -1
    property int accState: -1
    property int aebState: -1
    property int adasReason: -1
    property string driveMode: "Driving"
    property int remainingRange: -1
    property real odometer: 12580

    // qmlscene doc file trong images/; Pi doc anh da cai qua image provider.
    readonly property string imagePrefix: runningOnEglfs
                                          ? "image://dashboard/" : "../images/"

    Nen_cum_dong_ho {
        z: 0
        rasterScale: root.rasterScale
    }

    Canh_duong {
        objectName: "roadMotion"
        z: 1
        detailRenderScale: root.detailRenderScale
        speedKmh: root.speedVal
        // Chuyen dong trang tri dung cung moc giu so voi dong ho, khong dung
        // freshness 350 ms. ODO van chi cong khi co du lieu moi.
        motionValid: root.motionValid
    }

    Cum_hai_dong_ho {
        z: 2
        speedVal: root.speedVal
        rpmVal: root.rpmVal
        speedValid: root.motionValid
        rpmValid: root.motionValid
        fuelPercent: root.fuelPercent
        fuelValid: root.fuelValid
        coolantC: root.coolantC
        coolantValid: root.coolantValid
        rasterScale: root.rasterScale
        imagePrefix: root.imagePrefix
    }

    Xe_trung_bay {
        z: 3
        imagePrefix: root.imagePrefix
    }

    Thong_tin_phia_tren {
        z: 4
        currentDateTime: root.currentDateTime
        requestedModes: root.requestedModes
        ccState: root.ccState
        accState: root.accState
        aebState: root.aebState
        adasReason: root.adasReason
    }

    Thong_tin_hanh_trinh {
        z: 4
        driveMode: root.driveMode
        remainingRange: root.remainingRange
        odometer: root.odometer
        detailRenderScale: root.detailRenderScale
    }

    Cum_bieu_tuong_canh_bao {
        z: 4
        braking: root.braking
        hazardActive: root.hazardActive
        hazardBlinkOn: signalLamps.blinkOn
        frontWarningActive: root.frontWarningActive
        imagePrefix: root.imagePrefix
    }

    Vien_cum_dong_ho {
        z: 15
        imagePrefix: root.imagePrefix
    }

    Den_tin_hieu {
        id: signalLamps
        z: 16
        blindLeftActive: root.blindLeftActive
        blindRightActive: root.blindRightActive
        swapBlindSides: typeof swapBlindSpotSides === "undefined" ? true : swapBlindSpotSides
        turnLeft: root.turnLeft
        turnRight: root.turnRight
        detailRenderScale: root.detailRenderScale
        imagePrefix: root.imagePrefix
    }
}
