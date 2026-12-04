import QtQuick
import QtQuick.Layouts
import Backhaul

// A one-line text field with its label above. With `readOnly` it only shows a value.
ColumnLayout {
    id: root
    property string label: ""
    property string value: ""
    property string placeholder: ""
    property int maxLength: 100
    property bool readOnly: false
    property bool secret: false       // show dots instead of the text
    property bool labelShown: true    // false: the label is only told to screen readers (a table's column says it)
    property alias text: input.text
    signal edited(string text)
    spacing: 6

    Text { visible: root.labelShown; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: root.label; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Theme.press(Math.max(40, input.implicitHeight + 16))
        radius: 2
        color: Theme.field
        border.width: 1
        border.color: input.activeFocus ? Theme.ink : Theme.line

        TextInput {
            id: input
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            readOnly: root.readOnly
            activeFocusOnTab: !root.readOnly
            selectByMouse: true
            maximumLength: root.maxLength
            echoMode: root.secret ? TextInput.Password : TextInput.Normal
            color: Theme.ink
            selectionColor: Theme.ink
            selectedTextColor: Theme.bg
            font.family: app.sansFamily
            font.pixelSize: Theme.px(14)
            text: root.value
            Accessible.name: root.label
            onTextEdited: root.edited(text)
        }
        Text {
            anchors.fill: input
            verticalAlignment: Text.AlignVCenter
            visible: input.text.length === 0 && input.preeditText.length === 0
            text: root.placeholder
            color: Theme.mute
            font: input.font
            elide: Text.ElideRight
        }
    }
}
