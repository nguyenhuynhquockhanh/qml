import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property real detailRenderScale: 2
    property real speedKmh: 0
    property bool motionValid: false
    property real rateSmoothingMs: 300
    property real dashSpeedMultiplier: 3.0
    property real displayedDashRate: 0
    readonly property real targetDashRate:
        motionValid && isFinite(speedKmh) && speedKmh > 0 ? dashSpacingsPerSecond : 0
    readonly property bool laneMoving: targetDashRate > 0 || displayedDashRate > 0
    // Giu nhip cu 8,4 khoang vach/giay o 240 km/h, doc lap ti so truyen.
    property real lanePhase: 0
    property double lastLaneUpdateMs: 0
    readonly property real dashSpacingsPerSecond:
        dashSpeedMultiplier * (0.1 + Math.min(Math.max(speedKmh, 0), 240) / 240 * 2.7)

    onLaneMovingChanged: lastLaneUpdateMs = Date.now()
    onVisibleChanged: lastLaneUpdateMs = Date.now()

    function advanceTo(nowMs) {
        var elapsed = Math.max(0, Math.min(100, nowMs - lastLaneUpdateMs)) / 1000
        lastLaneUpdateMs = nowMs
        var tau = Math.max(1, rateSmoothingMs) / 1000
        var decay = Math.exp(-elapsed / tau)
        var previous = displayedDashRate
        var target = targetDashRate
        // Tich phan toc do da lam mem theo thoi gian, giu pha lien tuc khi doi
        // toc do. Khong restart animation khi CAN den muon hoac duoc cap nhat.
        var travel = target * elapsed + (previous - target) * tau * (1 - decay)
        lanePhase = (lanePhase + Math.max(0, travel)) % 1
        var next = target + (previous - target) * decay
        displayedDashRate = Math.abs(next - target) < 0.005 ? target : next
    }

    Timer {
        // Chi 7 Rectangle nho thay doi; shader nen van tinh tren GPU.
        interval: 16
        running: root.laneMoving && root.visible
        repeat: true
        onTriggered: root.advanceTo(Date.now())
    }

    // GPU-only road surface/sky/edge light; no Canvas or CPU blur texture.
    ShaderEffect {
        id: roadScene
        z: 1
        x: 352
        y: 215
        width: 320
        height: 270
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp float qt_Opacity;
            lowp vec4 premultiply(lowp vec3 color, highp float alpha) {
                return vec4(color * alpha, alpha);
            }
            lowp vec4 over(lowp vec4 top, lowp vec4 bottom) {
                return top + bottom * (1.0 - top.a);
            }
            void main() {
                highp vec2 p = qt_TexCoord0 * vec2(320.0,270.0);
                highp float skyT = clamp(p.y / 132.0, 0.0, 1.0);
                lowp vec4 sky;
                if (skyT < 0.58)
                    sky = premultiply(mix(vec3(7.0,39.0,63.0),vec3(8.0,48.0,78.0),skyT/0.58)/255.0,
                                      mix(0.0,0.72,skyT/0.58));
                else
                    sky = premultiply(mix(vec3(8.0,48.0,78.0),vec3(3.0,16.0,27.0),(skyT-0.58)/0.42)/255.0,
                                      mix(0.72,0.08,(skyT-0.58)/0.42));
                sky *= 1.0 - smoothstep(131.0,133.0,p.y);
                highp float depth = clamp((p.y - 48.0) / 222.0, 0.0, 1.0);
                highp float gate = smoothstep(47.5,48.5,p.y);
                highp float halfWidth = 10.0 + 144.0 * depth;
                highp float outside = abs(p.x - 160.0) - halfWidth;
                highp float roadMask = gate * (1.0 - smoothstep(-0.5,0.5,outside));
                lowp vec4 road = premultiply(mix(vec3(7.0,23.0,34.0),vec3(0.0,3.0,5.0),depth)/255.0,
                                            mix(0.78,0.96,depth) * roadMask);
                lowp vec4 color = over(road, sky);
                highp float edgeDistance = abs(outside) / 1.1917;
                highp float glow = 0.26 * (1.0 - smoothstep(0.0,9.0,edgeDistance)) * gate;
                color = over(premultiply(vec3(0.14,0.62,0.85),glow),color);
                lowp vec3 edgeColor;
                if (depth < 0.55)
                    edgeColor = mix(vec3(53.0,111.0,145.0),vec3(135.0,216.0,245.0),depth/0.55)/255.0;
                else
                    edgeColor = mix(vec3(135.0,216.0,245.0),vec3(240.0,251.0,255.0),(depth-0.55)/0.45)/255.0;
                highp float edge = (1.0 - smoothstep(0.85,1.85,edgeDistance)) * gate;
                color = over(premultiply(edgeColor,edge),color);
                highp float highlight = 0.95 * (1.0 - smoothstep(0.0,0.7,edgeDistance)) * gate;
                color = over(premultiply(vec3(0.94,0.99,1.0),highlight),color);
                highp float innerDistance = abs(abs(p.x - 160.0) - (4.0 + 70.0 * depth)) / 1.0485;
                highp float inner = 0.78 * (1.0 - smoothstep(0.1,0.9,innerDistance))
                                   * smoothstep(51.5,52.5,p.y);
                color = over(premultiply(vec3(32.0,142.0,201.0)/255.0,inner),color);
                gl_FragColor = color * qt_Opacity;
            }
        "
    }

    // Only these small scene-graph rectangles move; the shader stays static.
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
