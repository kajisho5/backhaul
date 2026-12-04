import QtQuick
import QtQuick.Layouts
import Backhaul

// Right-hand panel of the all-in-one role while the return row is selected: the return's path
// from the venue's devices, through this PC, out to the meeting.
Item {
    id: root
    property string state: "off"   // see Main.qml
    signal settingsRequested()
    implicitHeight: col.implicitHeight
    readonly property bool on: state !== "off"
    readonly property bool picture: returning.deviceIndex > 0 || app.demo
    readonly property bool sound: audio.micIndex > 0 || app.demo
    readonly property string waiting: app.connected ? qsTr("まだ送れていません") : qsTr("会議に入っていません")
    // A device has stopped or cannot be used: said where the signal comes in, as stopped.
    readonly property string trouble: returning.problem.length > 0 ? returning.problem
                                      : audio.micProblem.length > 0 ? audio.micProblem : ""
    // Something about the sending: said under the outputs, as unsteady.
    readonly property string remark: meeting.sendVideoNote.length > 0 ? meeting.sendVideoNote : meeting.sendNote
    readonly property string videoName: app.demo ? qsTr("サンプルUSBキャプチャー") : (returning.deviceNames[returning.deviceIndex] || qsTr("使わない"))
    readonly property string soundName: app.demo ? qsTr("サンプル音声機器") : (audio.micNames[audio.micIndex] || qsTr("使わない"))
    readonly property string videoState: !root.picture ? qsTr("送りません") : returning.paused ? qsTr("止めています")
        : root.state === "sending" ? qsTr("送信中") + (returning.sentPerSecond > 0 ? qsTr("　毎秒") + returning.sentPerSecond + qsTr("コマ") : "")
        : root.waiting
    readonly property string soundState: !root.sound ? qsTr("送りません") : returning.paused ? qsTr("止めています")
        : root.state === "sending" ? qsTr("送信中") : root.waiting

    ColumnLayout {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 0

        Text { text: qsTr("選択中"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 2
            Layout.bottomMargin: 18
            wrapMode: Text.WordWrap
            text: qsTr("Zoomへの返し")
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(21); font.bold: true
        }

        // ---- not sending at all (set so in the settings) ----
        RowLayout {
            visible: !root.on
            Layout.fillWidth: true
            Layout.minimumHeight: 34
            Text { text: qsTr("状態"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
            Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignRight; elide: Text.ElideRight; text: qsTr("送らない設定"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
        }
        Rectangle { visible: !root.on; Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

        // ---- where it comes in: the venue's devices ----
        RailStretch {
            visible: root.on
            node: "start"
            look: root.trouble.length > 0 ? "stop" : "solid"
            bottomGap: 22
            Text { text: qsTr("会場から"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            RailExit { name: root.videoName }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 2
                wrapMode: Text.WordWrap
                text: qsTr("映像の入力") + (returning.inputText.length > 0 ? "　" + returning.inputText : "")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            RailExit { Layout.topMargin: 12; name: root.soundName }
            Text { Layout.fillWidth: true; Layout.topMargin: 2; text: qsTr("音声の入力"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text { Layout.fillWidth: true; Layout.topMargin: 10; Layout.bottomMargin: 4; text: qsTr("送る音"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
            LevelBar { Layout.fillWidth: true; Layout.topMargin: 4; label: "L"; level: audio.micLevels[0] }
            LevelBar { Layout.fillWidth: true; Layout.topMargin: 6; label: "R"; level: audio.micLevels[1] }
            Text {
                visible: root.trouble.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 10
                wrapMode: Text.WordWrap
                text: "■ " + root.trouble
                color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
        }

        // ---- what this PC does: how it is sent ----
        RailStretch {
            visible: root.on
            node: "circle"
            nodeText: qsTr("返")
            bottomGap: 22
            Text { Layout.fillWidth: true; Layout.minimumHeight: 24; verticalAlignment: Text.AlignVCenter; text: qsTr("送り方"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 4
                wrapMode: Text.WordWrap
                text: app.returnAsShare ? qsTr("画面共有として") : qsTr("カメラとして")
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
            }
        }

        // ---- where it goes out: the meeting ----
        RailStretch {
            visible: root.on
            bottomGap: 10
            Text { text: qsTr("Zoomへの出口"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        }
        RailStretch {
            visible: root.on
            node: "branch"
            bottomGap: 12
            RailExit { name: qsTr("映像"); note: root.videoState }
        }
        RailStretch {
            visible: root.on
            node: "branch"
            last: true
            bottomGap: 0
            RailExit { name: qsTr("音声"); note: root.soundState }
            Text {
                visible: root.remark.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 8
                wrapMode: Text.WordWrap
                text: "▲ " + root.remark
                color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
            }
        }

        PlainButton {
            visible: root.on
            Layout.fillWidth: true
            Layout.topMargin: 18
            implicitHeight: 40
            textSize: 13
            text: returning.paused ? qsTr("送信を再開する") : qsTr("送信を止める")
            onClicked: returning.paused = !returning.paused
        }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 6
            wrapMode: Text.WordWrap
            text: !root.on ? qsTr("このPCから会場の映像と音をZoomへ送るには、設定の「返し」で「送る」にします。")
                           : qsTr("会議に入ったまま、返しの映像と音だけを止めます。Zoomの声を卓へ出すのは止まりません。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        PlainButton {
            Layout.fillWidth: true
            Layout.topMargin: 12
            implicitHeight: 32
            textSize: 13
            text: qsTr("返しの設定を開く")
            onClicked: root.settingsRequested()
        }
    }
}
