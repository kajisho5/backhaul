import QtQuick
import QtQuick.Layouts
import Backhaul

// "− value +" with large touch targets.
RowLayout {
    id: root
    property string label: ""
    property string valueText: ""
    property string unit: ""
    property int labelWidth: 40  // wider for a long label
    signal step(int direction)
    spacing: 10

    Text {
        text: root.label
        color: Theme.mute
        font.family: app.sansFamily
        font.pixelSize: Theme.px(13)
        Layout.preferredWidth: Math.round(root.labelWidth * Theme.textScale)
    }
    PlainButton {
        text: "−"
        textSize: 18
        implicitWidth: 44
        implicitHeight: 44
        color: Theme.control
        Accessible.name: root.label + qsTr("を下げる")
        onClicked: root.step(-1)
    }
    Item {
        Layout.fillWidth: true
        implicitHeight: 44
        Row {
            anchors.centerIn: parent
            spacing: 6
            Text {
                id: valueLabel
                text: root.valueText
                color: Theme.ink
                font.family: app.monoFamily
                font.pixelSize: Theme.px(28)
                font.bold: true
            }
            Text {
                anchors.baseline: valueLabel.baseline
                text: root.unit
                color: Theme.mute
                font.family: app.monoFamily
                font.pixelSize: Theme.px(12)
            }
        }
    }
    PlainButton {
        text: "＋"
        textSize: 18
        implicitWidth: 44
        implicitHeight: 44
        color: Theme.control
        Accessible.name: root.label + qsTr("を上げる")
        onClicked: root.step(1)
    }
}
