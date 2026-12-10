import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property real detailRenderScale: 2
    property real rpmVal: 0
    property bool motionValid: false
    readonly property bool laneMoving: motionValid && isFinite(rpmVal) && rpmVal > 0
    // Phase advances by one dash spacing, so changing RPM never restarts it.
    property real lanePhase: 0
    property double lastLaneUpdateMs: 0
    readonly property real dashSpacingsPerSecond:
        0.1 + Math.min(Math.max(rpmVal, 0), 3000) * 0.01

    onLaneMovingChanged: lastLaneUpdateMs = Date.now()
    onVisibleChanged: lastLaneUpdateMs = Date.now()

    Timer {
        // 30 updates/s are sufficient for the seven small moving dashes.
        interval: 33
        running: root.laneMoving && root.visible
        repeat: true
        onTriggered: {
            var now = Date.now()
            var elapsed = Math.max(0, Math.min(100, now - root.lastLaneUpdateMs))
            root.lastLaneUpdateMs = now
            root.lanePhase = (root.lanePhase
                              + elapsed * root.dashSpacingsPerSecond / 1000) % 1
        }
    }

    // Lan duong phoi canh, ve mot lan o 2x de sac net tren man hinh Pi.
    Canvas {
        id: roadScene
        z: 1
        x: 352
        y: 215
        width: 320 * root.detailRenderScale
        height: 270 * root.detailRenderScale
        scale: 1 / root.detailRenderScale
        transformOrigin: Item.TopLeft
        renderTarget: Canvas.FramebufferObject
        antialiasing: true

        onAvailableChanged: if (available) requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.scale(root.detailRenderScale,
                      root.detailRenderScale)

            var w = 320
            var h = 270
            var horizonY = 48

            var sky = ctx.createLinearGradient(0, 0, 0, 132)
            sky.addColorStop(0.0, "rgba(7,39,63,0)")
            sky.addColorStop(0.58, "rgba(8,48,78,0.72)")
            sky.addColorStop(1.0, "rgba(3,16,27,0.08)")
            ctx.fillStyle = sky
            ctx.fillRect(0, 0, w, 132)

            var road = ctx.createLinearGradient(0, horizonY, 0, h)
            road.addColorStop(0.0, "rgba(7,23,34,0.78)")
            road.addColorStop(1.0, "rgba(0,3,5,0.96)")
            ctx.beginPath()
            ctx.moveTo(150, horizonY)
            ctx.lineTo(170, horizonY)
            ctx.lineTo(314, h)
            ctx.lineTo(6, h)
            ctx.closePath()
            ctx.fillStyle = road
            ctx.fill()

            function drawRoadEdges() {
                ctx.beginPath()
                ctx.moveTo(150, horizonY)
                ctx.lineTo(6, h)
                ctx.moveTo(170, horizonY)
                ctx.lineTo(314, h)
            }

            // Halo xanh rong tao cam giac be mat kim loai phan chieu.
            ctx.save()
            ctx.shadowBlur = 11
            ctx.shadowColor = "#35bde9"
            ctx.lineWidth = 7
            ctx.strokeStyle = "rgba(36,157,216,0.22)"
            drawRoadEdges()
            ctx.stroke()
            ctx.restore()

            var edge = ctx.createLinearGradient(0, horizonY, 0, h)
            edge.addColorStop(0.0, "#356f91")
            edge.addColorStop(0.55, "#87d8f5")
            edge.addColorStop(1.0, "#f0fbff")
            ctx.lineWidth = 2.7
            ctx.strokeStyle = edge
            drawRoadEdges()
            ctx.stroke()

            ctx.lineWidth = 0.8
            ctx.strokeStyle = "rgba(240,252,255,0.95)"
            drawRoadEdges()
            ctx.stroke()

            ctx.lineWidth = 1.1
            ctx.strokeStyle = "rgba(32,142,201,0.78)"
            ctx.beginPath()
            ctx.moveTo(156, horizonY + 4)
            ctx.lineTo(86, h)
            ctx.moveTo(164, horizonY + 4)
            ctx.lineTo(234, h)
            ctx.stroke()

        }
    }

    // Only these small scene-graph rectangles move. The road Canvas stays cached.
    Item {
        x: 352
        y: 215
        width: 320
        height: 270
        z: 2
        clip: true

        Repeater {
            model: 7
            delegate: Rectangle {
                readonly property real depth: (index + root.lanePhase) / 7
                x: 160 - width / 2
                y: 48 + 222 * Math.pow(depth, 1.7)
                width: 0.8 + 1.8 * depth
                height: 3 + 17 * Math.pow(depth, 1.5)
                radius: width / 2
                color: "#dbebf4"
                opacity: 0.72 * Math.min(1, depth * 7)
                         * Math.min(1, (1 - depth) * 12)
                antialiasing: true
            }
        }
    }
}
