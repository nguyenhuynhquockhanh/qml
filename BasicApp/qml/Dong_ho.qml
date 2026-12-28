import QtQuick 2.15

Item {
    id: root

    property real value: 0
    property bool valueValid: false
    property alias newSampleWeight: presentation.newSampleWeight
    property real minValue: 0
    property real maxValue: 240
    property real majorStep: 20
    property int minorTicksPerStep: 4
    property string titleText: "SPEED"
    property string unitText: "km/h"
    property color accentColor: "#79d5ef"
    property color dangerColor: "#ff3558"
    property real dangerStart: 220
    property int displayDecimals: 0
    property real outputScale: 1
    property bool showSubGauge: false
    property string subGaugeType: "fuel"
    property url subGaugeIconSource: ""
    property real subValue: 0
    property bool subGaugeValid: false
    property alias subNewSampleWeight: subPresentation.newSampleWeight
    property string subMinText: "E"
    property string subMaxText: "F"

    // So va cung sang cung dung mot gia tri noi suy, khong nhay theo frame CAN.
    readonly property real displayedValue: presentation.displayedValue
    Gia_tri_hien_thi_muot {
        id: presentation
        targetValue: root.value
        valueValid: root.valueValid
        minValue: root.minValue
        maxValue: root.maxValue
    }

    // Doi sang thang 0..100 de EMA giu ca thay doi nho 1% / 1 do C.
    Gia_tri_hien_thi_muot {
        id: subPresentation
        objectName: "subGaugePresentation"
        targetValue: root.subValue * 100
        valueValid: root.showSubGauge && root.subGaugeValid
        minValue: 0
        maxValue: 100
    }
    readonly property real displayedSubValue: subPresentation.displayedValue / 100

    readonly property real startAngle: -130
    readonly property real sweepAngle: 260
    readonly property real progress: valueValid && maxValue > minValue
                                     ? Math.max(0, Math.min(1,
                                         (displayedValue - minValue) / (maxValue - minValue)))
                                     : 0
    readonly property real dialSize: Math.min(width, height)
    readonly property real dialRadius: dialSize / 2
    readonly property real faceRadius: dialRadius - dialSize * 0.035
    readonly property real arcRadius: faceRadius - dialSize * 0.075
    readonly property real outerArcRadius: arcRadius + dialSize * 0.032
    readonly property real lightOuterRadius: outerArcRadius + dialSize * 0.008
    readonly property real lightInnerRadius: lightOuterRadius - dialSize * 0.064
    readonly property real subLightOuterRadius: arcRadius + dialSize * 0.013
    readonly property real subLightInnerRadius: subLightOuterRadius - dialSize * 0.031
    readonly property real dangerProgress: maxValue > minValue
                                           ? Math.max(0, Math.min(1,
                                               (dangerStart - minValue)
                                               / (maxValue - minValue)))
                                           : 1
    readonly property real normalSweep: Math.min(progress, dangerProgress) * sweepAngle
    readonly property real dangerSweep: Math.max(0, progress - dangerProgress) * sweepAngle
    readonly property real pathStartAngle: startAngle - 90
    readonly property real dangerArcStartAngle: pathStartAngle + dangerProgress * sweepAngle
    readonly property real headAngle: pathStartAngle + progress * sweepAngle

    readonly property real subStartAngle: -150
    readonly property real subSweep: 60
    readonly property real subTargetProgress: Math.max(0, Math.min(1, subValue))
    readonly property real subProgress: Math.max(0, Math.min(1, displayedSubValue))
    readonly property real subHeadAngle: subStartAngle - 90 - subProgress * subSweep
    readonly property real subNormalStart: subGaugeType === "fuel" ? 0.15 : 0
    readonly property real subNormalEnd: subGaugeType === "fuel" ? 1 : 0.88
    readonly property real subDangerStart: subGaugeType === "fuel" ? 0 : 0.88
    readonly property real subDangerEnd: subGaugeType === "fuel" ? 0.15 : 1
    readonly property color subColor:
        // Mau canh bao theo mau that, khong cho EMA di qua nguong moi bao.
        (subGaugeType === "fuel" ? subTargetProgress <= 0.15 : subTargetProgress >= 0.88)
        ? dangerColor : accentColor

    readonly property int majorCount: Math.max(1, Math.round(
        (maxValue - minValue) / Math.max(majorStep, 1)))
    readonly property int tickSubdivision: Math.max(1, minorTicksPerStep)
    readonly property int tickCount: majorCount * tickSubdivision

    // GPU light surfaces stay below the retained scene-graph ticks and labels.
    Item {
        x: (root.width - root.dialSize) / 2
        y: (root.height - root.dialSize) / 2
        width: root.dialSize
        height: width

        Vung_sang_cung {
            anchors.fill: parent
            outerRadius: root.lightOuterRadius
            innerRadius: root.lightInnerRadius
            startAngle: root.pathStartAngle
            sweepAngle: root.dangerProgress * root.sweepAngle
            lightColor: root.accentColor
            opacity: 0.17
        }
        Vung_sang_cung {
            anchors.fill: parent
            outerRadius: root.lightOuterRadius
            innerRadius: root.lightInnerRadius
            startAngle: root.dangerArcStartAngle
            sweepAngle: (1 - root.dangerProgress) * root.sweepAngle
            lightColor: root.dangerColor
            innerColor: "#771b3a"
            coreColor: "#ffa2ae"
            opacity: 0.26
        }

        Item {
            objectName: "mainSweep"
            anchors.fill: parent
            visible: root.valueValid

            Vung_sang_cung {
                anchors.fill: parent
                outerRadius: root.lightOuterRadius
                innerRadius: root.lightInnerRadius
                startAngle: root.pathStartAngle
                sweepAngle: root.normalSweep
                lightColor: root.accentColor
            }
            Vung_sang_cung {
                anchors.fill: parent
                outerRadius: root.lightOuterRadius
                innerRadius: root.lightInnerRadius
                startAngle: root.dangerArcStartAngle
                sweepAngle: root.dangerSweep
                lightColor: root.dangerColor
                innerColor: "#941636"
                coreColor: "#ffb5bf"
            }
            // Narrow radial blade at the reading, including a valid zero.
            Vung_sang_cung {
                objectName: "mainSweepHead"
                anchors.fill: parent
                outerRadius: root.lightOuterRadius + 1
                innerRadius: root.lightInnerRadius - 6
                startAngle: root.headAngle - 0.6
                sweepAngle: 1.2
                lightColor: root.dangerSweep > 0 ? root.dangerColor : "#b8ebfb"
                innerColor: root.dangerSweep > 0 ? "#b93252" : "#5aa8cf"
                coreColor: "#f0fbff"
            }
        }

        Item {
            anchors.fill: parent
            visible: root.showSubGauge

            Vung_sang_cung {
                anchors.fill: parent
                outerRadius: root.subLightOuterRadius
                innerRadius: root.subLightInnerRadius
                startAngle: root.subStartAngle - 90 - root.subNormalStart * root.subSweep
                sweepAngle: -(root.subNormalEnd - root.subNormalStart) * root.subSweep
                lightColor: root.accentColor
                opacity: 0.22
            }
            Vung_sang_cung {
                anchors.fill: parent
                outerRadius: root.subLightOuterRadius
                innerRadius: root.subLightInnerRadius
                startAngle: root.subStartAngle - 90 - root.subDangerStart * root.subSweep
                sweepAngle: -(root.subDangerEnd - root.subDangerStart) * root.subSweep
                lightColor: root.dangerColor
                innerColor: "#941636"
                coreColor: "#ffb5bf"
                opacity: 0.40
            }

            Item {
                objectName: "subSweep"
                anchors.fill: parent
                visible: root.subGaugeValid

                Vung_sang_cung {
                    anchors.fill: parent
                    outerRadius: root.subLightOuterRadius
                    innerRadius: root.subLightInnerRadius
                    startAngle: root.subStartAngle - 90 - root.subNormalStart * root.subSweep
                    sweepAngle: -Math.max(0, Math.min(root.subProgress, root.subNormalEnd)
                                         - root.subNormalStart) * root.subSweep
                    lightColor: root.accentColor
                }
                Vung_sang_cung {
                    anchors.fill: parent
                    outerRadius: root.subLightOuterRadius
                    innerRadius: root.subLightInnerRadius
                    startAngle: root.subStartAngle - 90 - root.subDangerStart * root.subSweep
                    sweepAngle: -Math.max(0, Math.min(root.subProgress, root.subDangerEnd)
                                         - root.subDangerStart) * root.subSweep
                    lightColor: root.dangerColor
                    innerColor: "#941636"
                    coreColor: "#ffb5bf"
                }
                // Fixed-width head keeps even 1 degree C legible without changing its value.
                Vung_sang_cung {
                    objectName: "subSweepHead"
                    anchors.fill: parent
                    outerRadius: root.subLightOuterRadius + 2
                    innerRadius: root.subLightInnerRadius - 3
                    startAngle: root.subHeadAngle + 0.65
                    sweepAngle: -1.3
                    lightColor: root.subColor
                    innerColor: root.subColor
                    coreColor: "#f0fbff"
                }
            }
        }
    }

    // Retained scene-graph primitives: no Canvas rasterization or paint callback.
    Item {
        x: (root.width - root.dialSize) / 2
        y: (root.height - root.dialSize) / 2
        width: root.dialSize
        height: width
        visible: root.faceRadius > 60

        Repeater {
            model: root.tickCount + 1
            delegate: Rectangle {
                readonly property bool major: index % root.tickSubdivision === 0
                readonly property real angle: root.pathStartAngle
                                              + index / root.tickCount * root.sweepAngle
                readonly property real radians: angle * Math.PI / 180
                readonly property real tickLength: root.dialSize * (major ? 0.045 : 0.025)
                readonly property real midRadius: root.arcRadius - tickLength / 2
                width: tickLength
                height: major ? 1.7 : 0.75
                x: root.dialRadius + midRadius * Math.cos(radians) - width / 2
                y: root.dialRadius + midRadius * Math.sin(radians) - height / 2
                rotation: angle
                transformOrigin: Item.Center
                color: major ? "#e9f2f7" : "#6e8290"
                antialiasing: true
            }
        }

        Repeater {
            model: root.majorCount + 1
            delegate: Text {
                readonly property real radians: (root.pathStartAngle
                    + index / root.majorCount * root.sweepAngle) * Math.PI / 180
                readonly property real labelRadius: root.arcRadius - root.dialSize * 0.12
                width: root.dialSize * 0.20
                height: root.dialSize * 0.075
                x: root.dialRadius + labelRadius * Math.cos(radians) - width / 2
                y: root.dialRadius + labelRadius * Math.sin(radians) - height / 2
                text: Math.round(root.minValue + index / root.majorCount
                                 * (root.maxValue - root.minValue)).toString()
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                color: "#eef5fa"
                font.family: "sans-serif"
                font.pixelSize: Math.round(root.dialSize * 0.04)
                renderType: Text.QtRendering
            }
        }

        Item {
            anchors.fill: parent
            visible: root.showSubGauge

            Repeater {
                model: 7
                delegate: Rectangle {
                    readonly property real angle: root.subStartAngle - 90
                                                  - index / 6 * root.subSweep
                    readonly property real radians: angle * Math.PI / 180
                    // Original sub ticks extend from radius+6 to radius-5.
                    readonly property real midRadius: root.arcRadius + 0.5
                    width: 11
                    height: 1
                    x: root.dialRadius + midRadius * Math.cos(radians) - width / 2
                    y: root.dialRadius + midRadius * Math.sin(radians) - height / 2
                    rotation: angle
                    transformOrigin: Item.Center
                    color: "#9aacb8"
                    antialiasing: true
                }
            }

            Repeater {
                model: 2
                delegate: Text {
                    readonly property real radians: (root.subStartAngle - 90
                                                     - index * root.subSweep) * Math.PI / 180
                    readonly property real labelRadius: root.arcRadius - root.dialSize * 0.073
                    width: root.dialSize * 0.10
                    height: root.dialSize * 0.075
                    x: root.dialRadius + labelRadius * Math.cos(radians) - width / 2
                    y: root.dialRadius + labelRadius * Math.sin(radians) - height / 2
                    text: index === 0 ? root.subMinText : root.subMaxText
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: "#dce8f1"
                    font.family: "sans-serif"
                    font.pixelSize: Math.round(root.dialSize * 0.04)
                    renderType: Text.QtRendering
                }
            }
        }
    }

    Image {
        visible: root.showSubGauge && source !== ""
        x: (root.width - width) / 2
        y: (root.height - root.dialSize) / 2 + root.dialRadius
           + root.faceRadius - root.dialSize * 0.23 - height / 2
        width: 32
        height: 32
        source: root.subGaugeIconSource
        asynchronous: true
        sourceSize: Qt.size(112, 112)
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        // To trang icon xang va nhiet do nuoc, giu nguyen alpha cua anh goc.
        layer.enabled: root.subGaugeType === "fuel" || root.subGaugeType === "temperature"
        layer.effect: ShaderEffect {
            property var source
            fragmentShader: "
                varying highp vec2 qt_TexCoord0;
                uniform sampler2D source;
                uniform lowp float qt_Opacity;
                void main() {
                    lowp float alpha = texture2D(source, qt_TexCoord0).a;
                    gl_FragColor = vec4(alpha) * qt_Opacity;
                }
            "
        }
    }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: root.dialSize * 0.015
        spacing: 0

        Text {
            objectName: "gaugeValueLabel"
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.valueValid ? Number(root.displayedValue).toFixed(root.displayDecimals) : "—"
            color: root.valueValid ? "#f7fbff" : "#9aabb8"
            // Chua du cho 4 chu so ma khong doi co chu khi qua 999 rpm.
            font.pixelSize: root.dialSize * (root.maxValue >= 1000 ? 0.125 : 0.15)
            font.weight: Font.DemiBold
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.unitText
            color: "#9aabb8"
            font.pixelSize: root.dialSize * 0.038
            font.letterSpacing: 0.6
        }
    }

    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Math.max(34,
                                    (root.height - root.dialSize) / 2
                                    + root.dialSize * 0.25)
        text: root.titleText
        color: "#7990a2"
        font.pixelSize: root.dialSize * 0.028
        font.bold: true
        font.letterSpacing: 2
    }
}
