import QtQuick 2.15

Item {
    id: root
    width: 1024
    height: 600
    property bool turnLeft: false
    property bool turnRight: false
    property bool blindLeftActive: false
    property bool blindRightActive: false
    // Hieu chinh hai cam bien tren mo hinh hien tai theo phia nguoi lai.
    property bool swapBlindSides: true
    property real detailRenderScale: 2
    property string imagePrefix: ""
    readonly property int blindIconSize: 40
    readonly property int turnMask: (turnLeft ? 1 : 0) | (turnRight ? 2 : 0)
    property bool blinkOn: true

    onTurnMaskChanged: {
        blinkOn = true
        if (turnMask !== 0)
            turnBlink.restart()
    }

    Timer {
        id: turnBlink
        interval: 400
        running: root.turnMask !== 0
        repeat: true
        onTriggered: root.blinkOn = !root.blinkOn
    }

    Xi_nhan {
        z: 16
        x: 297
        y: 124
        pointsLeft: true
        active: root.turnLeft && root.blinkOn
        renderScale: root.detailRenderScale
    }

    Xi_nhan {
        z: 16
        x: 679
        y: 124
        pointsLeft: false
        active: root.turnRight && root.blinkOn
        renderScale: root.detailRenderScale
    }

    // Hai den diem mu su dung anh trai/phai do nguoi dung cung cap.
    Canh_bao_nhap_nhay {
        objectName: "blindSpotLeftIndicator"
        z: 16
        x: 263 - width / 2
        y: 136 - height / 2
        width: root.blindIconSize
        height: root.blindIconSize
        active: root.swapBlindSides ? root.blindRightActive : root.blindLeftActive
        source: root.imagePrefix + "blind-spot-left.png"
    }

    Canh_bao_nhap_nhay {
        objectName: "blindSpotRightIndicator"
        z: 16
        x: 761 - width / 2
        y: 136 - height / 2
        width: root.blindIconSize
        height: root.blindIconSize
        active: root.swapBlindSides ? root.blindLeftActive : root.blindRightActive
        source: root.imagePrefix + "blind-spot-right.png"
    }
}
