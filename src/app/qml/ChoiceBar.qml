import QtQuick
import QtQuick.Layouts
import Backhaul

// Several choices side by side (like Segmented, for three or more); `current` is the chosen one.
Rectangle {
    id: root
    property var options: []
    property int current: 0
    signal picked(int index)

    implicitWidth: row.implicitWidth + 2
    implicitHeight: 32
    height: Math.max(Theme.press(implicitHeight), row.implicitHeight + 2)
    Layout.minimumHeight: height
    radius: 2
    color: "transparent"
    border.width: 1
    border.color: Theme.line

    Row {
        id: row
        anchors.centerIn: parent
        Repeater {
            model: root.options
            delegate: PlainButton {
                required property int index
                required property string modelData
                text: modelData
                strong: index === root.current
                border.width: 0
                Accessible.description: index === root.current ? qsTr("選択中") : ""
                onClicked: root.picked(index)
            }
        }
    }
}
