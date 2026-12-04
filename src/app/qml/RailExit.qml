import QtQuick
import QtQuick.Layouts
import Backhaul

// The name of one place along a signal path (an output, a device), large, with a quiet note
// after it. The note goes to the next line when the column is short of room.
// (Placed by hand rather than with a Flow: a Flow's height did not reach the layouts around it.)
Item {
    id: root
    property string name: ""
    property string note: ""
    property int nameSize: 16
    property color noteColor: Theme.mute
    property bool noteStrong: false
    readonly property bool oneLine: note.length === 0 || nameText.implicitWidth + 10 + noteText.implicitWidth <= width
    Layout.fillWidth: true
    implicitWidth: nameText.implicitWidth + (note.length > 0 ? 10 + noteText.implicitWidth : 0)
    implicitHeight: note.length === 0 ? nameText.height
                    : oneLine ? Math.max(nameText.height, noteText.height)
                    : nameText.height + 2 + noteText.height

    Text {
        id: nameText
        width: Math.min(implicitWidth, root.width)
        elide: Text.ElideRight
        text: root.name
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(root.nameSize); font.bold: true
    }
    Text {
        id: noteText
        visible: root.note.length > 0
        x: root.oneLine ? nameText.width + 10 : 0
        y: root.oneLine ? nameText.y + nameText.baselineOffset - baselineOffset : nameText.height + 2
        width: root.oneLine ? implicitWidth : root.width
        wrapMode: Text.WordWrap
        text: root.note
        color: root.noteColor; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: root.noteStrong
    }
}
