import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property real speedVal: 0
    property real rpmVal: 0
    property bool speedValid: false
    property bool rpmValid: false
    property int fuelPercent: 0
    property bool fuelValid: false
    property int coolantC: 0
    property bool coolantValid: false

    readonly property int coolantMaxC: 100
    property real rasterScale: 1
    property string imagePrefix: ""

    // Dong ho toc do lon ben trai.
    Dong_ho {
        id: speedGauge
        objectName: "speedGauge"
        z: 2
        x: 72
        y: 128
        width: 344
        height: 344
        minValue: 0
        maxValue: 240
        majorStep: 20
        minorTicksPerStep: 4
        value: root.speedVal
        valueValid: root.speedValid
        newSampleWeight: 0.05 // Speed: 95% cu + 5% moi, len so cham hon.
        titleText: ""
        unitText: "km/h"
        accentColor: "#79d5ef"
        dangerColor: "#ff3558"
        dangerStart: 220
        displayDecimals: 0
        outputScale: root.rasterScale
        showSubGauge: true
        subGaugeType: "fuel"
        subGaugeIconSource: root.imagePrefix + "fuel-pump.png"
        subValue: root.fuelPercent / 100
        subGaugeValid: root.fuelValid
        subNewSampleWeight: 0.05 // Nhien lieu: EMA 95% cu + 5% moi.
        subMinText: "E"
        subMaxText: "F"
    }

    // Dong ho vong tua cung kich thuoc va doi xung voi dong ho toc do.
    Dong_ho {
        id: rpmGauge
        objectName: "rpmGauge"
        z: 2
        x: 608
        y: 128
        width: 344
        height: 344
        minValue: 0
        // JGB37-520: 1000 rpm o 240 km/h, con khoang hien thi khi vuot moc.
        maxValue: 1200
        majorStep: 200
        minorTicksPerStep: 4
        value: root.rpmVal
        valueValid: root.rpmValid
        titleText: ""
        unitText: "rpm"
        accentColor: "#79d5ef"
        dangerColor: "#ff3558"
        dangerStart: 1000
        displayDecimals: 0
        outputScale: root.rasterScale
        showSubGauge: true
        subGaugeType: "temperature"
        subGaugeIconSource: root.imagePrefix + "coolant-temperature.png"
        subValue: root.coolantC / root.coolantMaxC
        subGaugeValid: root.coolantValid
        subNewSampleWeight: 0.05 // Nhiet do nuoc: EMA 95% cu + 5% moi.
        subMinText: "C"
        subMaxText: "H"
    }

}
