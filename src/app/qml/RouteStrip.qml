import QtQuick
import QtQuick.Layouts
import Backhaul

// Overview of the audio assignment: slot -> channel, level and delay.
Rectangle {
    implicitHeight: column.implicitHeight + 28
    color: Theme.panel
    border.width: 1
    border.color: Theme.line
    radius: 2

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14; leftMargin: 16; rightMargin: 16 }
        spacing: 12
        Text { text: qsTr("音声の割り当て"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
        RowLayout {
            Layout.fillWidth: true
            spacing: 20
            Repeater {
                model: app.slotList
                delegate: ColumnLayout {
                    required property string number
                    required property string label
                    required property string channelText
                    required property double level
                    required property double gainDb
                    required property int delayMs
                    required property bool held
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Text { Layout.fillWidth: true; text: number + "　" + label; elide: Text.ElideRight; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                        Text { text: held ? qsTr("音止め") : channelText.length > 0 ? channelText : "—"; color: held ? Theme.ink : Theme.mute; font.family: held ? app.sansFamily : app.monoFamily; font.pixelSize: Theme.px(12); font.bold: held }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 8
                        color: "#1d2024"
                        // Held: the meter still shows what arrives, greyed, since none of it goes out.
                        Rectangle { height: parent.height; width: parent.width * Math.max(0, Math.min(1, level)); color: held ? Theme.mute : Theme.ok }
                    }
                    Text {
                        text: (gainDb > 0 ? "+" : "") + gainDb.toFixed(1) + " dB・" + delayMs + " ms"
                        color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(11)
                    }
                }
            }
        }
    }
}
