import QtQuick 2.15
import QtQuick.Shapes 1.15

// A filled annular sector: light has a surface, rather than a rounded stroke.
// Native Shape geometry keeps value changes out of the cached dial Canvas.
Shape {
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
    readonly property real startRadians: startAngle * Math.PI / 180

    visible: Math.abs(sweepAngle) > 0.001 && outerRadius > innerRadius
    antialiasing: true

    ShapePath {
        strokeColor: "transparent"
        strokeWidth: 0
        fillGradient: RadialGradient {
            centerX: root.centerX
            centerY: root.centerY
            centerRadius: root.outerRadius
            focalX: centerX
            focalY: centerY
            focalRadius: root.innerRadius

            GradientStop { position: 0; color: Qt.rgba(root.innerColor.r, root.innerColor.g, root.innerColor.b, 0) }
            GradientStop { position: 0.22; color: Qt.rgba(root.innerColor.r, root.innerColor.g, root.innerColor.b, 0.32) }
            GradientStop { position: 0.55; color: Qt.rgba(root.innerColor.r, root.innerColor.g, root.innerColor.b, 0.88) }
            GradientStop { position: 0.80; color: Qt.rgba(root.lightColor.r, root.lightColor.g, root.lightColor.b, 0.98) }
            GradientStop { position: 0.93; color: Qt.rgba(root.coreColor.r, root.coreColor.g, root.coreColor.b, 0.92) }
            GradientStop { position: 1; color: Qt.rgba(root.lightColor.r, root.lightColor.g, root.lightColor.b, 0) }
        }

        PathAngleArc {
            centerX: root.centerX
            centerY: root.centerY
            radiusX: root.outerRadius
            radiusY: root.outerRadius
            startAngle: root.startAngle
            sweepAngle: root.sweepAngle
            moveToStart: true
        }
        PathAngleArc {
            centerX: root.centerX
            centerY: root.centerY
            radiusX: root.innerRadius
            radiusY: root.innerRadius
            startAngle: root.startAngle + root.sweepAngle
            sweepAngle: -root.sweepAngle
            moveToStart: false
        }
        PathLine {
            x: root.centerX + root.outerRadius * Math.cos(root.startRadians)
            y: root.centerY + root.outerRadius * Math.sin(root.startRadians)
        }
    }
}
