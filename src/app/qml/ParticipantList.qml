import QtQuick
import QtQuick.Layouts
import Backhaul

// Everyone in the meeting, under the selected slot's path in the right column. The list is as
// tall as its lines: the column around it scrolls, so it never shrinks to nothing below a long
// slot (a list that scrolled on its own did, inside the scrolling column).
ColumnLayout {
    id: list
    // False while something other than a slot is selected (the return tile): there is then
    // no slot on show for "この枠へ" to mean.
    property bool slotOnShow: true
    spacing: 0

    Rectangle { Layout.fillWidth: true; Layout.topMargin: 10; Layout.preferredHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 14
        Layout.bottomMargin: 8
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("会議の参加者"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
        Text { text: app.participantCount + qsTr("人"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    Repeater {
        model: app.participants
        delegate: Item {
            id: person
            required property int index
            required property string name
            required property string tag
            required property bool canAssign
            readonly property bool showsButton: canAssign && list.slotOnShow
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(40, nameText.implicitHeight + 16, assign.height + 12)
            Text {
                id: nameText
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - (person.showsButton ? assign.width : tagText.visible ? tagText.implicitWidth : 0) - 12
                text: person.name
                elide: Text.ElideRight
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                id: tagText
                visible: !person.canAssign
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                text: person.tag
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            PlainButton {
                id: assign
                visible: person.showsButton
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                text: qsTr("この枠へ")
                strong: true
                implicitHeight: 28
                enabled: !app.locked
                Accessible.name: person.name + qsTr("を選択中の枠へ割り当てる")
                onClicked: app.assignToSelected(person.index)
            }
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        }
    }
    // What is left of a tall column goes below the list, not between its lines.
    Item { Layout.fillHeight: true }
}
