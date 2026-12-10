import QtQuick 2.15

// A static strip shaded by OpenGL ES 2.0. Reading changes update uniforms only;
// no ShapePath is rebuilt/triangulated and no offscreen blur layer is created.
// Requires the OpenGL scene graph selected by cau_hinh_do_hoa.cpp.
ShaderEffect {
    id: root
    property real centerX: width / 2
    property real centerY: height / 2
    property real outerRadius: Math.min(width, height) / 2
    property real innerRadius: Math.max(0, outerRadius - 20)
    property real startAngle: 0
    property real sweepAngle: 0
    property color lightColor: "#79d5ef"
    property color innerColor: "#397fa9"
    property color coreColor: "#d8f5ff"
    visible: Math.abs(sweepAngle) > 0.001 && outerRadius > innerRadius
    blending: true
    // 64 fixed angular segments give sub-pixel curve error at this dial size.
    // The vertex shader bends the strip into an arc entirely on the GPU.
    mesh: GridMesh { resolution: Qt.size(64, 1) }

    vertexShader: "
        attribute highp vec4 qt_Vertex;
        attribute highp vec2 qt_MultiTexCoord0;
        uniform highp mat4 qt_Matrix;
        uniform highp float centerX;
        uniform highp float centerY;
        uniform highp float outerRadius;
        uniform highp float innerRadius;
        uniform highp float startAngle;
        uniform highp float sweepAngle;
        varying highp vec2 qt_TexCoord0;
        void main() {
            qt_TexCoord0 = qt_MultiTexCoord0;
            highp float angle = (startAngle + sweepAngle * qt_MultiTexCoord0.x) * 0.01745329252;
            highp float radius = mix(innerRadius, outerRadius, qt_MultiTexCoord0.y);
            highp vec2 p = vec2(centerX, centerY) + radius * vec2(cos(angle), sin(angle));
            gl_Position = qt_Matrix * vec4(p, qt_Vertex.z, 1.0);
        }
    "

    // ES2-compatible: no derivatives, extensions or texture input.
    // Qt supplies premultiplied colors; the result also stays premultiplied.
    fragmentShader: "
        varying highp vec2 qt_TexCoord0;
        uniform lowp float qt_Opacity;
        uniform highp float outerRadius;
        uniform highp float innerRadius;
        uniform highp float sweepAngle;
        uniform lowp vec4 lightColor;
        uniform lowp vec4 innerColor;
        uniform lowp vec4 coreColor;

        void main() {
            // Sub-pixel fades at angular edges replace rounded stroke caps.
            highp float t = qt_TexCoord0.y;
            highp float r = mix(innerRadius, outerRadius, t);
            highp float arcLength = max(abs(sweepAngle) * 0.01745329252 * r, 0.001);
            highp float aa = min(0.55 / arcLength, 0.45);
            highp float edge = smoothstep(0.0, aa, qt_TexCoord0.x)
                            * (1.0 - smoothstep(1.0 - aa, 1.0, qt_TexCoord0.x));
            lowp vec4 color;
            if (t < 0.22)
                color = innerColor * (0.32 * t / 0.22);
            else if (t < 0.55)
                color = innerColor * mix(0.32, 0.88, (t - 0.22) / 0.33);
            else if (t < 0.80)
                color = mix(innerColor * 0.88, lightColor * 0.98, (t - 0.55) / 0.25);
            else if (t < 0.93)
                color = mix(lightColor * 0.98, coreColor * 0.92, (t - 0.80) / 0.13);
            else
                color = coreColor * (0.92 * (1.0 - t) / 0.07);
            gl_FragColor = color * edge * qt_Opacity;
        }
    "
}
