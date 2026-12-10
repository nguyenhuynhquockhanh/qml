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

    // Hai o dang trong duoc dung cho hazard va canh bao khoang cach truoc.
    Image {
        objectName: "hazardIndicator"
        x: 62
        y: 255
        width: 28
        height: 28
        z: 4
        source: root.imagePrefix + "warning-hazard.png"
        asynchronous: true
        sourceSize: Qt.size(128, 128)
        visible: root.hazardActive && root.hazardBlinkOn
        fillMode: Image.PreserveAspectFit
        smooth: true
        mipmap: true
    }

    Canh_bao_nhap_nhay {
        objectName: "frontWarningIndicator"
        x: 930
        y: 251
        width: 36
        height: 36
        z: 4
        active: root.frontWarningActive
        source: root.imagePrefix + "warning-front-proximity.png"
        sourceSize: Qt.size(128, 128)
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
                x: modelData.px
                y: modelData.py
                width: 22
                height: 22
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
