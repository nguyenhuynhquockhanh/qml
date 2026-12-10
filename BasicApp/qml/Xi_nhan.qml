import QtQuick 2.15

Item {
    id: root
    property bool pointsLeft: true
    property bool active: false
    property color signalColor: "#49ef70"
    property real renderScale: 2
    width: 48
    height: 24
    visible: active

    ShaderEffect {
        anchors.fill: parent
        property real mirror: root.pointsLeft ? 0 : 1
        property color signalColor: root.signalColor
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp float qt_Opacity;
            uniform highp float mirror;
            uniform lowp vec4 signalColor;
            highp float segmentDistance(highp vec2 p, highp vec2 a, highp vec2 b) {
                highp vec2 ab = b - a;
                return length(p - a - ab * clamp(dot(p - a, ab) / dot(ab, ab), 0.0, 1.0));
            }
            highp float boxDistance(highp vec2 p, highp vec2 c, highp vec2 halfSize) {
                highp vec2 q = abs(p - c) - halfSize;
                return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
            }
            void main() {
                highp vec2 p = qt_TexCoord0 * vec2(48.0, 24.0);
                p.x = mix(p.x, 48.0 - p.x, mirror);
                highp float triangle = min(segmentDistance(p, vec2(2.0,12.0), vec2(17.0,2.0)),
                    min(segmentDistance(p, vec2(17.0,2.0), vec2(17.0,22.0)),
                        segmentDistance(p, vec2(17.0,22.0), vec2(2.0,12.0))));
                if (p.x >= 2.0 && p.x <= 17.0 && abs(p.y - 12.0) <= (p.x - 2.0) * 0.6666667)
                    triangle = -triangle;
                highp float arrow = min(triangle, boxDistance(p, vec2(27.0,12.0), vec2(10.0,4.0)));
                highp float streak = min(boxDistance(p, vec2(43.0,8.0), vec2(3.0,0.7)),
                    min(boxDistance(p, vec2(43.5,12.0), vec2(3.5,0.7)),
                        boxDistance(p, vec2(43.0,16.0), vec2(3.0,0.7))));
                highp float core = max(1.0 - smoothstep(-0.5,0.5,arrow),
                    0.72 * (1.0 - smoothstep(-0.5,0.5,streak)));
                highp float glow = 0.24 * (1.0 - smoothstep(0.0,5.0,max(arrow,0.0)));
                gl_FragColor = signalColor * (core + (1.0 - core) * glow) * qt_Opacity;
            }
        "
    }
}
