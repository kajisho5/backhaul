import QtQuick
import QtQuick.Layouts
import Backhaul

// "− value ＋" with its label on a line of its own above. Nothing shares a line with the big
// number, so larger letters make the row taller and never push anything over it.
ColumnLayout {
    id: root
    property string label: ""
    property string valueText: ""
    property string unit: ""
    signal step(int direction)
    Layout.fillWidth: true
    spacing: 6

    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.label
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        PlainButton {
            text: "−"
            textSize: 18
            implicitWidth: 44
            implicitHeight: 44
            Accessible.name: root.label + qsTr("を下げる")
            onClicked: root.step(-1)
        }
        Item {
            Layout.fillWidth: true
            implicitHeight: Math.max(44, valueLabel.implicitHeight)
            Row {
                anchors.centerIn: parent
                spacing: 5
                Text {
                    id: valueLabel
                    text: root.valueText
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(28); font.bold: true
                }
                Text {
                    anchors.baseline: valueLabel.baseline
                    text: root.unit
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
        }
        PlainButton {
            text: "＋"
            textSize: 18
            implicitWidth: 44
            implicitHeight: 44
            Accessible.name: root.label + qsTr("を上げる")
            onClicked: root.step(1)
        }
    }
}
