import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property real rasterScale: 1

    // The radial background is evaluated by the GPU at display resolution.
    // No high-DPI Canvas allocation or CPU-generated texture is needed.
    ShaderEffect {
        anchors.fill: parent
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp float qt_Opacity;
            void main() {
                highp vec2 p = qt_TexCoord0 * vec2(1024.0, 600.0);
                highp float t = clamp((length(p - vec2(512.0, 300.0)) - 12.0) / 618.0, 0.0, 1.0);
                lowp vec3 c;
                if (t < 0.28)
                    c = mix(vec3(10.0,43.0,70.0), vec3(7.0,29.0,48.0), t / 0.28);
                else if (t < 0.58)
                    c = mix(vec3(7.0,29.0,48.0), vec3(3.0,16.0,27.0), (t - 0.28) / 0.30);
                else if (t < 0.82)
                    c = mix(vec3(3.0,16.0,27.0), vec3(1.0,7.0,12.0), (t - 0.58) / 0.24);
                else
                    c = mix(vec3(1.0,7.0,12.0), vec3(0.0,2.0,4.0), (t - 0.82) / 0.18);
                gl_FragColor = vec4(c / 255.0, 1.0) * qt_Opacity;
            }
        "
    }
}
