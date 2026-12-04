import QtQuick
import QtQuick.Layouts
import Backhaul

// What a save from the File menu did ("saved as …" or why it did not work). Under the
// tool strip; goes away by itself after a few seconds, or when closed.
Rectangle {
    id: root
    property string text: ""
    property bool failed: false
    function show(message, bad) {
        if (message.length === 0) return
        text = message
        failed = bad
        hide.restart()
    }

    visible: hide.running
    color: Theme.panel
    implicitHeight: Math.max(36, row.implicitHeight + 8)
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text

    Timer { id: hide; interval: 8000 }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: root.text
            color: root.failed ? Theme.stop : Theme.ink
            font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
        }
        PlainButton {
            text: qsTr("閉じる")
            textSize: 12
            implicitHeight: 26
            onClicked: hide.stop()
        }
    }
}
