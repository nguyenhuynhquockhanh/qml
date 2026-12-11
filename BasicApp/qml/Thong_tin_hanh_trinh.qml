import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property string driveMode: "Driving"
    property int remainingRange: -1
    property real odometer: 12580
    property real detailRenderScale: 2

    Text {
        z: 4
        anchors.horizontalCenter: parent.horizontalCenter
        y: 176
        width: 170
        horizontalAlignment: Text.AlignHCenter
        text: root.driveMode
        color: "#dbe6ed"
        font.pixelSize: 17
        font.weight: Font.Medium
    }

    Item {
        id: rangeInformation
        z: 4
        anchors.horizontalCenter: parent.horizontalCenter
        y: 201
        width: 42 + rangeValue.implicitWidth + (rangeUnit.visible ? 9 + rangeUnit.implicitWidth : 0)
        height: 43

        // Small road icon made from retained GPU scene-graph primitives.
        Item {
            x: 0
            y: 5
            width: 39
            height: 30
            Rectangle {
                x: 6; y: 2; width: 2; height: 24.35
                rotation: 19.18; transformOrigin: Item.Bottom
                color: "#8ea8bb"; antialiasing: true
            }
            Rectangle {
                x: 31; y: 2; width: 2; height: 24.35
                rotation: -19.18; transformOrigin: Item.Bottom
                color: "#8ea8bb"; antialiasing: true
            }
            Rectangle { x: 18; y: 8; width: 3; height: 6; color: "#8ea8bb" }
            Rectangle { x: 18; y: 18; width: 3; height: 6; color: "#8ea8bb" }
        }

        Text {
            id: rangeValue
            x: 42
            y: -1
            text: root.remainingRange >= 0 ? root.remainingRange.toString() : "—"
            color: "#e7eef3"
            font.pixelSize: 29
            font.weight: Font.Medium
        }

        Text {
            id: rangeUnit
            anchors.left: rangeValue.right
            anchors.leftMargin: 9
            y: 11
            text: "km"
            visible: root.remainingRange >= 0
            color: "#aabac5"
            font.pixelSize: 14
        }
    }

    Item {
        z: 4
        x: 423
        y: 450
        width: 184
        height: 36

        Text {
            x: 0
            y: 7
            text: "ODO"
            color: "#008ed5"
            font.pixelSize: 13
            font.weight: Font.Medium
        }

        Text {
            id: odometerValue
            x: 38
            y: 1
            text: root.odometer.toFixed(1)
            color: "#eef3f6"
            font.pixelSize: 23
            font.weight: Font.Medium
        }

        Text {
            anchors.left: odometerValue.right
            anchors.leftMargin: 7
            y: 9
            text: "km"
            color: "#9caeb9"
            font.pixelSize: 12
        }
    }
}
