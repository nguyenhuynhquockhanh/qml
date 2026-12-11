import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property bool braking: false
    property bool hazardActive: false
    property bool hazardBlinkOn: true
    property bool frontWarningActive: false
    property string imagePrefix: ""
    readonly property int iconFrameSize: 22
    property real brakeIconScale: 1.5
    property real hazardIconScale: 1.5
    property real frontWarningIconScale: 2.5

    // Hai o dang trong duoc dung cho hazard va canh bao khoang cach truoc.
    Image {
        objectName: "hazardIndicator"
        x: 76 - width / 2
        y: 269 - height / 2
        width: root.iconFrameSize * root.hazardIconScale
        height: width
        z: 4
        source: root.imagePrefix + "warning-hazard.png"
        asynchronous: true
        sourceSize: Qt.size(128, 128)
        visible: root.hazardActive && root.hazardBlinkOn
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
        opacity: 0.78
    }

    Item {
        x: 937
        y: 258
        width: root.iconFrameSize
        height: root.iconFrameSize
        z: 4
        opacity: 0.78
        Canh_bao_nhap_nhay {
            objectName: "frontWarningIndicator"
            anchors.centerIn: parent
            width: 18 * root.frontWarningIconScale
            height: width
            active: root.frontWarningActive
            source: root.imagePrefix + "warning-front-proximity.png"
            sourceSize: Qt.size(128, 128)
        }
    }

    Item {
        id: warningIndicators
        z: 4
        anchors.fill: parent

        Repeater {
            model: [
                { px: 65, py: 224, file: "warning-headlamp.png", brake: false },
                { px: 65, py: 292, file: "warning-tire.png", brake: false },
                { px: 65, py: 326, file: "warning-brake-left.png", brake: true },
                { px: 937, py: 224, file: "warning-engine.png", brake: false },
                { px: 937, py: 292, file: "warning-oil.png", brake: false },
                { px: 937, py: 326, file: "warning-brake-right.png", brake: true }
            ]

            delegate: Image {
                x: modelData.px + (root.iconFrameSize - width) / 2
                y: modelData.py + (root.iconFrameSize - height) / 2
                width: root.iconFrameSize * (modelData.brake ? root.brakeIconScale : 1)
                height: width
                source: root.imagePrefix + modelData.file
                asynchronous: true
                sourceSize: Qt.size(128, 128)
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                opacity: 0.78
                visible: modelData.brake && root.braking
            }
        }
    }
}
