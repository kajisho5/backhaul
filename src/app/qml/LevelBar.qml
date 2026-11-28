import QtQuick
import Backhaul

// A horizontal level meter with a short label in front. `level` is 0..1 on a scale where
// 1 is full level and 0 is -60 dB. The loudest point of the last moment stays as a thin
// line and as a number (dB) at the end; `limited` marks a channel the protection turned down.
Item {
    id: root
    property string label: ""
    property real level: 0
    property bool limited: false
    // Shown as a number at the end; off where the row has no room.
    property bool showNumber: true
    property real held: 0
    implicitHeight: 14
    Accessible.role: Accessible.Indicator
    Accessible.name: qsTr("レベル ") + label + (root.limited ? qsTr("（保護が働いています）") : "")

    onLevelChanged: {
        if (level >= held) {
            held = level
            holdTimer.restart()
        }
    }
    // After a moment without a new high, the line follows the meter down again.
    Timer {
        id: holdTimer
        interval: 1500
        onTriggered: root.held = root.level
    }

    Text {
        id: caption
        anchors.verticalCenter: parent.verticalCenter
        width: 22
        text: root.label
        color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(11)
    }
    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: caption.right
        anchors.leftMargin: 6
        anchors.right: number.visible ? number.left : parent.right
        anchors.rightMargin: number.visible ? 6 : 0
        height: 8
        color: Theme.picture
        border.width: 1
        border.color: root.limited ? Theme.lost : Theme.line
        Rectangle {
            x: 1; y: 1
            height: parent.height - 2
            width: (parent.width - 2) * Math.max(0, Math.min(1, root.level))
            color: root.limited ? Theme.lost : Theme.ok
        }
        Rectangle {  // the loudest point of the last moment
            visible: root.held > 0.01
            x: 1 + (parent.width - 4) * Math.max(0, Math.min(1, root.held))
            y: 1
            width: 2
            height: parent.height - 2
            color: Theme.ink
        }
    }
    Text {
        id: number
        visible: root.showNumber
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        width: 30
        horizontalAlignment: Text.AlignRight
        // 0 on the scale is -60 dB or quieter: shown as a dash rather than a made-up number.
        text: root.held <= 0.001 ? "—" : Math.round(root.held * 60 - 60).toString()
        color: root.limited ? Theme.lost : Theme.mute
        font.family: app.monoFamily; font.pixelSize: Theme.px(11)
    }
}
