import QtQuick 2.15
import QtQuick.Shapes 1.15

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
    property color accentColor: "#35bde9"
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
    readonly property real headRadians: headAngle * Math.PI / 180
    readonly property color headColor: dangerSweep > 0 ? "#ffdde3" : "#e4faff"

    readonly property real subStartAngle: -150
    readonly property real subSweep: 60
    readonly property real subProgress: Math.max(0, Math.min(1, subValue))
    readonly property real subMarkerAngle:
        (subStartAngle - 90 - subProgress * subSweep) * Math.PI / 180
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

            var arcRadius = root.arcRadius
            var startRad = radians(root.startAngle)
            var endRad = radians(root.startAngle + root.sweepAngle)
            ctx.beginPath()
            ctx.arc(cx, cy, arcRadius, startRad, endRad)
            ctx.lineWidth = 1.2
            ctx.strokeStyle = "#1a3341"
            ctx.stroke()

            // Ray ngoai giu hinh dang thang do khi chua co du lieu.
            ctx.beginPath()
            ctx.arc(cx, cy, root.outerArcRadius, startRad, endRad)
            ctx.lineCap = "round"
            ctx.lineWidth = root.dialSize * 0.013
            ctx.strokeStyle = "#243745"
            ctx.stroke()
            ctx.lineCap = "butt"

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

                ctx.beginPath()
                ctx.arc(cx, cy, subRadius, radians(subStart), radians(subEnd), true)
                ctx.lineWidth = 3.2
                ctx.strokeStyle = "#334955"
                ctx.stroke()

                // Reserve is at E. The hot zone is at H.
                var zoneStart = root.subGaugeType === "fuel" ? 0 : 0.88
                var zoneEnd = root.subGaugeType === "fuel" ? 0.15 : 1
                ctx.beginPath()
                ctx.arc(cx, cy, subRadius, radians(subStart - zoneStart * root.subSweep),
                        radians(subStart - zoneEnd * root.subSweep), true)
                ctx.strokeStyle = "#be3049"
                ctx.lineWidth = 3.2
                ctx.stroke()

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

    // Phan dong chi ve muc gia tri, giu mat Canvas va cac vach chia tinh.
    Item {
        x: (root.width - root.dialSize) / 2
        y: (root.height - root.dialSize) / 2
        width: root.dialSize
        height: width
        visible: root.showSubGauge && root.subGaugeValid

        Shape {
            anchors.fill: parent
            visible: root.subProgress > 0

            ShapePath {
                fillColor: "transparent"
                strokeColor: root.accentColor
                strokeWidth: 3.2
                capStyle: ShapePath.RoundCap

                PathAngleArc {
                    centerX: root.dialRadius
                    centerY: root.dialRadius
                    radiusX: root.arcRadius
                    radiusY: root.arcRadius
                    readonly property real fillStart: root.subGaugeType === "fuel" ? 0.15 : 0
                    readonly property real fillEnd: root.subGaugeType === "fuel"
                                                    ? root.subProgress : Math.min(0.88, root.subProgress)
                    startAngle: root.subStartAngle - 90 - fillStart * root.subSweep
                    sweepAngle: -Math.max(0, fillEnd - fillStart) * root.subSweep
                    moveToStart: true
                }
            }
        }

        Rectangle {
            width: root.dialSize * 0.025
            height: width
            radius: width / 2
            x: root.dialRadius + root.arcRadius * Math.cos(root.subMarkerAngle) - width / 2
            y: root.dialRadius + root.arcRadius * Math.sin(root.subMarkerAngle) - height / 2
            color: "#f7fbff"
            border.color: root.subColor
            border.width: 1.5
            antialiasing: true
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

    // Draw directly into the scene graph to avoid two large off-screen layers.
    Shape {
        id: outerArc
        x: (root.width - root.dialSize) / 2
        y: (root.height - root.dialSize) / 2
        width: root.dialSize
        height: width
        visible: root.progress > 0


        ShapePath {
            fillColor: "transparent"
            strokeColor: root.normalSweep > 0 ? root.accentColor
                                               : "transparent"
            strokeWidth: root.dialSize * 0.012
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.dialRadius
                centerY: root.dialRadius
                radiusX: root.outerArcRadius
                radiusY: root.outerArcRadius
                startAngle: root.pathStartAngle
                sweepAngle: root.normalSweep
                moveToStart: true
            }
        }

        ShapePath {
            fillColor: "transparent"
            strokeColor: root.dangerSweep > 0 ? root.dangerColor
                                               : "transparent"
            strokeWidth: root.dialSize * 0.012
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.dialRadius
                centerY: root.dialRadius
                radiusX: root.outerArcRadius
                radiusY: root.outerArcRadius
                startAngle: root.dangerArcStartAngle
                sweepAngle: root.dangerSweep
                moveToStart: true
            }
        }
    }

    Rectangle {
        visible: outerArc.visible
        width: root.dialSize * 0.025
        height: root.dialSize * 0.008
        radius: height / 2
        x: outerArc.x + root.dialRadius + root.outerArcRadius * Math.cos(root.headRadians) - width / 2
        y: outerArc.y + root.dialRadius + root.outerArcRadius * Math.sin(root.headRadians) - height / 2
        rotation: root.headAngle + 90
        color: root.headColor
        antialiasing: true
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
