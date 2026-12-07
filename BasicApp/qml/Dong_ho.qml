import QtQuick 2.15

Item {
    id: root

    property real value: 0
    property bool valueValid: false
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
    property string subMinText: "E"
    property string subMaxText: "F"

    readonly property real startAngle: -130
    readonly property real sweepAngle: 260
    readonly property real progress: valueValid && maxValue > minValue
                                     ? Math.max(0, Math.min(1,
                                         (value - minValue) / (maxValue - minValue)))
                                     : 0
    // Mat dong ho tinh giu do phan giai cao, chi ve lai khi doi kich thuoc hoac thang do.
    readonly property real renderScale: Math.min(3, Math.max(1.5, outputScale))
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
    readonly property real subProgress: Math.max(0, Math.min(1, subValue))
    readonly property real subHeadAngle: subStartAngle - 90 - subProgress * subSweep
    readonly property real subNormalStart: subGaugeType === "fuel" ? 0.15 : 0
    readonly property real subNormalEnd: subGaugeType === "fuel" ? 1 : 0.88
    readonly property real subDangerStart: subGaugeType === "fuel" ? 0 : 0.88
    readonly property real subDangerEnd: subGaugeType === "fuel" ? 0.15 : 1
    readonly property color subColor:
        (subGaugeType === "fuel" ? subProgress <= 0.15 : subProgress >= 0.88)
        ? dangerColor : accentColor

    function requestBackgroundPaint() {
        backgroundCanvas.requestPaint()
    }

    onWidthChanged: {
        requestBackgroundPaint()
    }
    onHeightChanged: {
        requestBackgroundPaint()
    }
    onMinValueChanged: requestBackgroundPaint()
    onMaxValueChanged: requestBackgroundPaint()
    onMajorStepChanged: requestBackgroundPaint()
    onMinorTicksPerStepChanged: requestBackgroundPaint()
    onShowSubGaugeChanged: requestBackgroundPaint()
    onSubMinTextChanged: requestBackgroundPaint()
    onSubMaxTextChanged: requestBackgroundPaint()

    // Filled light surfaces stay below the cached ticks and labels.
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

    Canvas {
        id: backgroundCanvas
        x: (root.width - root.dialSize) / 2
        y: (root.height - root.dialSize) / 2
        width: Math.ceil(root.dialSize * root.renderScale)
        height: width
        scale: 1 / root.renderScale
        transformOrigin: Item.TopLeft
        renderTarget: Canvas.FramebufferObject
        antialiasing: true

        onAvailableChanged: if (available) requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.scale(root.renderScale, root.renderScale)
            ctx.clearRect(0, 0, root.dialSize, root.dialSize)

            var cx = root.dialRadius
            var cy = root.dialRadius
            var radius = root.faceRadius
            if (radius <= 60)
                return

            function radians(angle) {
                return (angle - 90) * Math.PI / 180
            }

            var range = root.maxValue - root.minValue
            var majorCount = Math.max(1, Math.round(range / root.majorStep))
            var totalTicks = majorCount * root.minorTicksPerStep

            ctx.textAlign = "center"
            ctx.textBaseline = "middle"

            for (var i = 0; i <= totalTicks; ++i) {
                var fraction = i / totalTicks
                var angle = root.startAngle + fraction * root.sweepAngle
                var rad = radians(angle)
                var cosA = Math.cos(rad)
                var sinA = Math.sin(rad)
                var isMajor = i % root.minorTicksPerStep === 0
                var tickOuter = root.arcRadius
                var tickInner = tickOuter
                                - root.dialSize * (isMajor ? 0.045 : 0.025)

                ctx.beginPath()
                ctx.moveTo(cx + tickOuter * cosA, cy + tickOuter * sinA)
                ctx.lineTo(cx + tickInner * cosA, cy + tickInner * sinA)
                ctx.lineWidth = isMajor ? 1.7 : 0.75
                ctx.strokeStyle = isMajor ? "#e9f2f7" : "#6e8290"
                ctx.stroke()

                if (isMajor) {
                    var labelRadius = root.arcRadius - root.dialSize * 0.12
                    var labelValue = root.minValue + (i / totalTicks) * range
                    ctx.fillStyle = "#eef5fa"
                    ctx.font = Math.round(root.dialSize * 0.04)
                               + "px sans-serif"
                    ctx.fillText(Math.round(labelValue).toString(),
                                 cx + labelRadius * cosA,
                                 cy + labelRadius * sinA)
                }
            }

            if (root.showSubGauge) {
                var subRadius = root.arcRadius
                var subStart = root.subStartAngle
                var subEnd = subStart - root.subSweep

                // Vach chia cua dong ho phu.
                for (var j = 0; j <= 6; ++j) {
                    var subFraction = j / 6
                    var subAngle = subStart - subFraction * root.subSweep
                    var subRad = radians(subAngle)
                    var subCos = Math.cos(subRad)
                    var subSin = Math.sin(subRad)

                    ctx.beginPath()
                    ctx.moveTo(cx + (subRadius + 6) * subCos,
                               cy + (subRadius + 6) * subSin)
                    ctx.lineTo(cx + (subRadius - 5) * subCos,
                               cy + (subRadius - 5) * subSin)
                    ctx.lineWidth = 1.0
                    ctx.strokeStyle = "#9aacb8"
                    ctx.stroke()
                }

                // E/F hoac C/H o hai dau cung.
                var labelRadius = subRadius - root.dialSize * 0.073
                var minRad = radians(subStart)
                var maxRad = radians(subEnd)
                ctx.font = "normal " + Math.round(root.dialSize * 0.04)
                           + "px sans-serif"
                ctx.fillStyle = "#dce8f1"
                ctx.textAlign = "center"
                ctx.textBaseline = "middle"
                ctx.fillText(root.subMinText,
                             cx + labelRadius * Math.cos(minRad),
                             cy + labelRadius * Math.sin(minRad))
                ctx.fillText(root.subMaxText,
                             cx + labelRadius * Math.cos(maxRad),
                             cy + labelRadius * Math.sin(maxRad))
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
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: root.dialSize * 0.015
        spacing: 0

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.valueValid ? Number(root.value).toFixed(root.displayDecimals) : "—"
            color: root.valueValid ? "#f7fbff" : "#9aabb8"
            font.pixelSize: root.dialSize * 0.15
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
