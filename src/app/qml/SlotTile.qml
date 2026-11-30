import QtQuick
import QtQuick.Layouts
import Backhaul

// One slot on the monitor wall: picture area on top, name bar below.
Item {
    id: root
    required property int index
    required property string number
    required property string label
    required property string state
    required property string stateText
    required property bool alsoMuted
    required property string videoOut
    required property string lossImageUrl
    required property bool isShare
    required property string sizeText
    required property double level
    required property bool held
    required property bool onAir

    property bool quiet: false
    signal picked()
    readonly property bool selected: !quiet && app.selected === index
    readonly property color tint: Theme.stateColor(state)

    implicitHeight: body.implicitHeight
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("枠") + number + " " + label + " " + stateText + (onAir ? " " + qsTr("オンエア") : "")
    Accessible.onPressAction: { app.selected = index; root.picked() }
    Keys.onReturnPressed: { app.selected = index; root.picked() }
    Keys.onSpacePressed: { app.selected = index; root.picked() }

    // Selection ring, drawn outside the tile so the state colour stays visible.
    Rectangle {
        visible: root.selected || root.activeFocus
        anchors.fill: parent
        anchors.margins: -6
        color: "transparent"
        border.width: root.selected ? 3 : 1
        border.color: Theme.ink
        radius: 3
    }

    Rectangle {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        implicitHeight: column.implicitHeight + 4
        color: Theme.panel
        border.width: 2
        border.color: root.tint
        radius: 2

        ColumnLayout {
            id: column
            anchors.fill: parent
            anchors.margins: 2
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: width * 9 / 16
                color: root.videoOut === "card" ? "#1c1f23" : Theme.picture

                // Stand-in until real pictures arrive from Zoom.
                Text {
                    visible: root.videoOut === "live" || root.videoOut === "freeze"
                    anchors.centerIn: parent
                    text: root.videoOut === "freeze" ? qsTr("静止") : (root.isShare ? qsTr("スライド") : qsTr("映像"))
                    color: Theme.dim
                    font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.letterSpacing: 1.5
                }
                Image {
                    visible: root.videoOut === "image"
                    anchors.fill: parent
                    source: root.lossImageUrl
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    sourceSize.width: 640
                    sourceSize.height: 360
                }
                Column {
                    visible: root.videoOut === "card"
                    anchors.centerIn: parent
                    spacing: 8
                    Rectangle { width: 56; height: 56; radius: 28; color: "#34383e"; anchors.horizontalCenter: parent.horizontalCenter }
                    Text { text: root.label; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true }
                }

                Rectangle {  // the tally: a red frame round the picture while it is on an output
                    visible: root.onAir
                    anchors.fill: parent
                    color: "transparent"
                    border.width: 4
                    border.color: Theme.tally
                }
                Rectangle {
                    x: 8; y: 8
                    color: "#b3000000"
                    width: sizeLabel.implicitWidth + 12; height: sizeLabel.implicitHeight + 4
                    Text { id: sizeLabel; anchors.centerIn: parent; text: root.sizeText; color: Theme.ink; font.family: app.monoFamily; font.pixelSize: Theme.px(11) }
                }
                Rectangle {
                    Accessible.role: Accessible.Indicator
                    Accessible.name: qsTr("音量メーター")
                    anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: 8 }
                    width: 6
                    color: "#1d2024"
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width: parent.width
                        height: parent.height * Math.max(0, Math.min(1, root.level))
                        color: Theme.ok
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 40
                color: root.selected ? Theme.ink : "transparent"
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 10
                    Text { text: root.number; color: root.selected ? Theme.onInkMute : Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(13) }
                    Text {
                        Layout.fillWidth: true
                        text: root.label
                        elide: Text.ElideRight
                        color: root.selected ? Theme.bg : Theme.ink
                        font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
                    }
                    Rectangle {  // the operator keeps this slot's sound from going out
                        visible: root.held
                        color: "transparent"
                        border.width: 1
                        border.color: root.selected ? Theme.bg : Theme.ink
                        implicitWidth: heldText.implicitWidth + 16; implicitHeight: 22
                        Text { id: heldText; anchors.centerIn: parent; text: qsTr("音止め"); color: root.selected ? Theme.bg : Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true }
                    }
                    Rectangle {  // the tally in words, so it does not rest on colour alone
                        visible: root.onAir
                        color: Theme.tally
                        implicitWidth: onAirText.implicitWidth + 12; implicitHeight: 22
                        Text { id: onAirText; anchors.centerIn: parent; text: qsTr("オンエア"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 12; font.bold: true }
                    }
                    Rectangle {  // this slot's sound is being recorded to a file
                        readonly property bool on: audio.recordOn[root.index] === true
                        visible: on
                        color: "transparent"
                        border.width: 1
                        border.color: root.selected ? Theme.bg : Theme.lost
                        implicitWidth: recText.implicitWidth + 16; implicitHeight: 22
                        Text { id: recText; anchors.centerIn: parent; text: qsTr("録音"); color: root.selected ? Theme.bg : Theme.lost; font.family: app.sansFamily; font.pixelSize: 12; font.bold: true }
                    }
                    Rectangle {
                        visible: root.alsoMuted
                        color: Theme.muted
                        implicitWidth: alsoText.implicitWidth + 16; implicitHeight: 22
                        Text { id: alsoText; anchors.centerIn: parent; text: qsTr("ミュート"); color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true }
                    }
                    Rectangle {
                        color: root.tint
                        implicitWidth: chipText.implicitWidth + 16; implicitHeight: 22
                        Text { id: chipText; anchors.centerIn: parent; text: root.stateText; color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true }
                    }
                }
            }
        }
    }

    MouseArea { anchors.fill: parent; onClicked: { app.selected = root.index; root.picked(); root.forceActiveFocus() } }
}
