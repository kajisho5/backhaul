import QtQuick
import QtQuick.Layouts
import Backhaul
import Backhaul.Video

// Operator screen of the return role: the venue's programme picture (from a capture device)
// and, if wanted, the venue's sound go into the meeting. On the left the two roads (picture and
// sound) from the venue's devices to Zoom, drawn as on the all-in-one screen with the arrow
// towards Zoom, and the picture as it is sent; on the right the controls along the same road.
RowLayout {
    id: root
    spacing: 0
    readonly property bool picking: returning.deviceIndex > 0
    readonly property bool sendingVideo: app.demo ? app.returnVideoOk : meeting.sendingVideo
    readonly property bool sendingAudio: app.demo ? app.returnAudioOk : meeting.sendingAudio
    readonly property bool soundUsed: audio.micIndex > 0 || app.demo
    // A device has stopped or cannot be used.
    readonly property bool videoTrouble: returning.problem.length > 0
    readonly property bool soundTrouble: audio.micProblem.length > 0 || (audio.problem.length > 0 && app.audioAsio)
    readonly property string videoDevice: root.picking ? returning.deviceNames[returning.deviceIndex] || "" : ""
    readonly property string soundDevice: audio.micIndex > 0 ? audio.micNames[audio.micIndex] || "" : ""

    // The words and the state of each road to Zoom: "stop", "warn" or "" (no colour).
    readonly property string videoText: returning.paused ? qsTr("送信を止めています")
        : root.sendingVideo ? qsTr("送信中") + (returning.sentPerSecond > 0 ? qsTr("　毎秒") + returning.sentPerSecond + qsTr("コマ") : "")
        : app.connected ? qsTr("送っていません") : qsTr("会議に入っていません")
    readonly property string videoKind: returning.paused || root.sendingVideo || !app.connected ? ""
        : root.videoTrouble ? "stop" : root.picking ? "warn" : ""
    readonly property string soundText: !root.soundUsed ? qsTr("送りません")
        : returning.paused ? qsTr("送信を止めています")
        : root.sendingAudio ? qsTr("送信中")
        : app.connected ? qsTr("送っていません") : qsTr("会議に入っていません")
    readonly property string soundKind: !root.soundUsed || returning.paused || root.sendingAudio || !app.connected ? ""
        : root.soundTrouble ? "stop" : "warn"
    component StateLine: RowLayout {
        property string key: ""
        property string value: ""
        property string kind: ""
        property bool strong: true
        Layout.fillWidth: true
        Layout.topMargin: 8
        spacing: 12
        Text { text: parent.key; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            wrapMode: Text.WordWrap
            text: parent.value
            color: parent.kind.length > 0 ? root.ink(parent.kind) : Theme.ink
            font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: parent.strong
        }
    }
    function mark(kind) { return kind === "stop" ? "■ " : kind === "warn" ? "▲ " : "" }
    function ink(kind) { return kind === "stop" ? Theme.stop : kind === "warn" ? Theme.warn : Theme.mute }

    // The widths of the columns. Where the screen is short of room (a narrow window, big
    // letters), the "Zoomへ" column at the left end is left out: the arrows say it already.
    readonly property real scaleCap: Math.min(Theme.textScale, 1.2)
    readonly property bool roomy: main.width >= Math.round(1040 * Theme.textScale)
    readonly property int leftW: roomy ? Math.round(112 * scaleCap) : 0
    readonly property int nameW: Math.round(180 * scaleCap)
    readonly property int deviceW: Math.round(150 * scaleCap)
    readonly property int infoW: Math.round(170 * scaleCap)

    ColumnLayout {
        id: main
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0

        // ---- the heading of the columns ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                x: 20
                text: qsTr("Zoomへの出口")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                x: videoRow.x + videoRing.x + videoRing.width / 2 - width / 2 + 20
                text: qsTr("このPCの返し")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                x: videoDeviceCol.x + 20
                text: qsTr("会場からの入口")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }

        // ---- the picture ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(88, videoRow.implicitHeight + 24)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                id: videoRow
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 16
                Text { visible: root.roomy; Layout.preferredWidth: root.leftW; horizontalAlignment: Text.AlignHCenter; text: qsTr("Zoomへ"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                ColumnLayout {
                    Layout.preferredWidth: root.nameW
                    Layout.maximumWidth: root.nameW
                    spacing: 5
                    Text { text: qsTr("映像"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(17); font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: root.mark(root.videoKind) + root.videoText
                        color: root.videoKind.length > 0 ? root.ink(root.videoKind) : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: root.videoKind.length > 0
                    }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    Layout.alignment: Qt.AlignVCenter
                    arrow: true
                    look: root.picking || app.demo ? "solid" : "idle"
                }
                Rectangle {
                    id: videoRing
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    Layout.alignment: Qt.AlignVCenter
                    radius: width / 2
                    color: "transparent"
                    border.width: 2
                    border.color: Theme.ink
                    Text { anchors.centerIn: parent; text: qsTr("返"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    Layout.alignment: Qt.AlignVCenter
                    look: root.videoTrouble ? "stop" : root.picking || app.demo ? "solid" : "idle"
                    reason: root.videoTrouble ? "■ " + qsTr("機器が止まりました") : ""
                    reasonColor: Theme.stop
                    reasonStrong: true
                }
                ColumnLayout {
                    id: videoDeviceCol
                    Layout.preferredWidth: root.deviceW
                    Layout.maximumWidth: root.deviceW
                    spacing: 4
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: root.videoDevice.length > 0 ? root.videoDevice : app.demo ? qsTr("サンプルUSBキャプチャー") : qsTr("映像の機器を選んでいません")
                        color: root.videoDevice.length > 0 || app.demo ? Theme.ink : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(root.videoDevice.length > 0 || app.demo ? 15 : 13); font.bold: true
                    }
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: returning.inputText.length > 0 ? returning.inputText : "—"
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                }
                Text {
                    Layout.preferredWidth: root.infoW
                    Layout.maximumWidth: root.infoW
                    wrapMode: Text.WordWrap
                    text: app.returnAsShare ? qsTr("画面共有として") : qsTr("カメラとして")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
        }

        // ---- the sound ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(72, soundRow.implicitHeight + 20)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                id: soundRow
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 16
                Text { visible: root.roomy; Layout.preferredWidth: root.leftW; horizontalAlignment: Text.AlignHCenter; text: qsTr("Zoomへ"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                ColumnLayout {
                    Layout.preferredWidth: root.nameW
                    Layout.maximumWidth: root.nameW
                    spacing: 5
                    Text { text: qsTr("音声"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(17); font.bold: true }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: root.mark(root.soundKind) + root.soundText
                        color: root.soundKind.length > 0 ? root.ink(root.soundKind) : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: root.soundKind.length > 0
                    }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    Layout.alignment: Qt.AlignVCenter
                    arrow: true
                    look: root.soundUsed ? "solid" : "idle"
                }
                Rectangle {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    Layout.alignment: Qt.AlignVCenter
                    radius: width / 2
                    color: "transparent"
                    border.width: 2
                    border.color: root.soundUsed ? Theme.ink : Theme.line
                    Text { anchors.centerIn: parent; text: qsTr("返"); color: root.soundUsed ? Theme.ink : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    Layout.alignment: Qt.AlignVCenter
                    look: root.soundTrouble ? "stop" : root.soundUsed ? "solid" : "idle"
                    reason: root.soundTrouble ? "■ " + qsTr("機器が止まりました") : ""
                    reasonColor: Theme.stop
                    reasonStrong: true
                }
                ColumnLayout {
                    Layout.preferredWidth: root.deviceW
                    Layout.maximumWidth: root.deviceW
                    spacing: 4
                    Text {
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: root.soundDevice.length > 0 ? root.soundDevice : app.demo ? qsTr("サンプル音声機器") : qsTr("使わない")
                        color: root.soundDevice.length > 0 || app.demo ? Theme.ink : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(root.soundDevice.length > 0 || app.demo ? 15 : 13); font.bold: true
                    }
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("音声の入力"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                }
                ColumnLayout {
                    Layout.preferredWidth: root.infoW
                    Layout.maximumWidth: root.infoW
                    spacing: 6
                    LevelBar { Layout.fillWidth: true; label: "L"; level: audio.micLevels[0] }
                    LevelBar { Layout.fillWidth: true; label: "R"; level: audio.micLevels[1] }
                }
            }
        }

        // ---- the meeting's voices ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(44, noVoices.implicitHeight + 20)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                x: 20
                width: Math.max(root.leftW, implicitWidth)
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("Zoomの声")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                id: noVoices
                anchors.verticalCenter: parent.verticalCenter
                x: 20 + Math.max(root.leftW, Theme.px(13) * 5) + 16
                width: parent.width - x - 20
                wrapMode: Text.WordWrap
                text: qsTr("このPCでは出しません")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }

        // ---- the picture as it is sent, as large as the space allows ----
        Item {
            id: tile
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 22
            Layout.bottomMargin: 24
            readonly property real pictureWidth: Math.max(160, Math.min(width - 2, (height - caption.height - 8 - 2) * 16 / 9))
            Text {
                id: caption
                width: parent.width
                elide: Text.ElideRight
                text: root.videoKind === "stop" ? qsTr("Zoomへ送る映像（止まっています）") : root.sendingVideo && !returning.paused ? qsTr("Zoomへ送っている映像") : qsTr("Zoomへ送る映像")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Rectangle {
                id: picture
                y: caption.height + 8
                width: tile.pictureWidth + 2
                height: tile.pictureWidth * 9 / 16 + 2
                color: "black"
                border.width: 1
                border.color: Theme.line
                Text {
                    anchors.centerIn: parent
                    text: root.picking || app.demo ? qsTr("スイッチャーの出力（取り込み中の映像）") : qsTr("映像の機器を選んでください")
                    color: Theme.dim
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.letterSpacing: 1.5
                }
                FrameItem { x: 1; y: 1; width: parent.width - 2; height: parent.height - 2; slot: 1000 }
                Rectangle {  // stopped: what is left of the picture, darkened
                    visible: root.videoTrouble
                    anchors.fill: parent
                    anchors.margins: 1
                    color: "#000000"
                    opacity: 0.55
                }
                Rectangle {
                    visible: returning.inputText.length > 0
                    x: 10; y: 10
                    color: "#b3000000"
                    width: inputLabel.implicitWidth + 12; height: inputLabel.implicitHeight + 4
                    Text { id: inputLabel; anchors.centerIn: parent; text: qsTr("入力 ") + returning.inputText; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                }
            }
        }
    }

    Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.line }

    Flickable {
        Layout.fillWidth: false
        Layout.minimumWidth: 340
        Layout.preferredWidth: 340
        Layout.maximumWidth: 340
        Layout.fillHeight: true
        contentHeight: side.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        ColumnLayout {
            id: side
            x: 20; y: 20
            width: parent.width - 40
            spacing: 0

            // ---- where it comes in: the venue's devices ----
            RailStretch {
                node: "start"
                look: root.videoTrouble || root.soundTrouble ? "stop" : "solid"
                bottomGap: 22
                z: 3
                Text { text: qsTr("会場からの入口"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                RailExit { Layout.topMargin: 2; name: qsTr("映像") }
                Text {
                    visible: text.length > 0
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    text: returning.problem.length > 0 ? "■ " + returning.problem
                          : meeting.sendVideoNote.length > 0 ? "▲ " + meeting.sendVideoNote : ""
                    color: returning.problem.length > 0 ? Theme.stop : Theme.warn
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
                Text { Layout.fillWidth: true; Layout.topMargin: 8; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("映像の入力（USBキャプチャー）"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    z: videoPick.open ? 10 : 0
                    Dropdown {
                        id: videoPick
                        Layout.fillWidth: true
                        name: qsTr("映像の入力")
                        enabled: returning.available
                        options: returning.deviceNames
                        current: returning.deviceIndex
                        dimmed: returning.deviceIndex === 0
                        onPicked: (i) => returning.chooseDevice(i)
                    }
                    PlainButton {
                        visible: returning.available
                        text: qsTr("探し直す")
                        textSize: 13
                        implicitHeight: 40
                        Accessible.name: qsTr("映像の機器を探し直す")
                        onClicked: returning.refreshDevices()
                    }
                }
                Text {
                    visible: text.length > 0
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    text: (!returning.available && !app.demo) ? qsTr("このPCには映像を取り込める機器がありません。")
                          : meeting.busy ? qsTr("機器と送り方の変更は、次に会議へ入るときから効きます。") : ""
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }

                RailExit { Layout.topMargin: 20; name: qsTr("音声") }
                ColumnLayout {
                    visible: app.audioAsio
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    spacing: 6
                    z: asioPick.open ? 10 : 0
                    Text { text: qsTr("ASIOの機器"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Dropdown {
                        id: asioPick
                        Layout.fillWidth: true
                        name: qsTr("ASIOの機器")
                        enabled: audio.available
                        options: audio.deviceNames
                        current: audio.deviceIndex
                        dimmed: audio.deviceIndex === 0
                        onPicked: (i) => audio.chooseDevice(i)
                    }
                }
                Text { Layout.fillWidth: true; Layout.topMargin: 10; Layout.bottomMargin: 6; text: qsTr("音声の入力"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    z: micPick.open ? 10 : 0
                    Dropdown {
                        id: micPick
                        Layout.fillWidth: true
                        name: qsTr("音声の入力")
                        enabled: audio.micAvailable
                        options: audio.micNames
                        current: audio.micIndex
                        dimmed: audio.micIndex === 0
                        onPicked: (i) => audio.chooseMic(i)
                    }
                    PlainButton {
                        visible: audio.micAvailable && !app.audioAsio
                        text: qsTr("探し直す")
                        textSize: 13
                        implicitHeight: 40
                        Accessible.name: qsTr("音声の機器を探し直す")
                        onClicked: audio.refreshMics()
                    }
                }
                LevelBar { Layout.fillWidth: true; Layout.topMargin: 8; label: "L"; level: audio.micLevels[0] }
                LevelBar { Layout.fillWidth: true; Layout.topMargin: 6; label: "R"; level: audio.micLevels[1] }
                Text {
                    visible: root.soundTrouble
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    wrapMode: Text.WordWrap
                    text: "■ " + (audio.micProblem.length > 0 ? audio.micProblem : audio.problem)
                    color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
            }

            // ---- what this PC does: the sound's plug-ins and quality, how the picture is sent ----
            RailStretch {
                node: "circle"
                nodeText: qsTr("返")
                bottomGap: 22
                z: 2
                Text { Layout.fillWidth: true; Layout.minimumHeight: 24; verticalAlignment: Text.AlignVCenter; text: qsTr("返し"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
                PluginRack { Layout.fillWidth: true; Layout.topMargin: 6; target: -1 }
                Text { Layout.fillWidth: true; Layout.topMargin: 14; Layout.bottomMargin: 6; text: qsTr("音質"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                Dropdown {
                    id: qualityPick
                    Layout.fillWidth: true
                    z: open ? 10 : 0
                    name: qsTr("Zoomへ送る音質")
                    options: [qsTr("会話向け（Zoomの標準の加工）"), qsTr("原音（加工なし）"), qsTr("原音で高音質（音楽向け）")]
                    current: app.sendQuality
                    onPicked: (i) => app.sendQuality = i
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 12
                    spacing: 12
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("チャンネル"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Segmented {
                        enabled: app.sendQuality > 0
                        opacity: enabled ? 1.0 : Theme.dimOpacity
                        firstText: qsTr("モノラル")
                        secondText: qsTr("ステレオ")
                        first: !app.sendStereo
                        onChosen: (first) => app.sendStereo = !first
                    }
                }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    lineHeight: 1.2
                    text: meeting.sendNote.length > 0 ? "▲ " + meeting.sendNote
                          : app.audioAsio && audio.micNames.length < 2 ? qsTr("ASIOの入力は、ASIOの機器を選ぶとここに並びます。WASAPIとの切り替えは「設定 → 音声出力」にあります。")
                          : qsTr("送るのは、演者の声を抜いた会場の音（マイナスワン）にしてください。「使わない」を選ぶと音は送りません。")
                    color: meeting.sendNote.length > 0 ? Theme.warn : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: meeting.sendNote.length > 0
                }
                Text { Layout.fillWidth: true; Layout.topMargin: 14; Layout.bottomMargin: 6; text: qsTr("映像の送り方"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RailChoices {
                    stacked: true
                    name: qsTr("映像の送り方")
                    options: [qsTr("カメラとして"), qsTr("画面共有として")]
                    current: app.returnAsShare ? 1 : 0
                    onPicked: (index) => app.returnAsShare = index === 1
                }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    lineHeight: 1.2
                    text: app.returnAsShare ? qsTr("共有画面として大きく見えます。入力のコマ数のまま、毎秒60コマまで送ります。ほかの人が共有している間は送れません。")
                                            : qsTr("参加者の1人の映像として見えます。毎秒30コマまでです（Zoomのカメラ映像の上限）。")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }

            // ---- where it goes out: the meeting ----
            RailStretch {
                bottomGap: 10
                Text { text: qsTr("Zoomへの出口"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            }
            RailStretch {
                node: "branch"
                last: true
                bottomGap: 0
                RailExit { name: qsTr("Zoom") }
                // Fixed rows whose words change (no model that is rebuilt on every change).
                StateLine { key: qsTr("Zoomでの名前"); value: app.joinName; strong: false }
                StateLine { key: qsTr("映像"); value: root.mark(root.videoKind) + root.videoText; kind: root.videoKind }
                StateLine { key: qsTr("音声"); value: root.mark(root.soundKind) + root.soundText; kind: root.soundKind }
                PlainButton {
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    implicitHeight: 40
                    textSize: 13
                    text: returning.paused ? qsTr("送信を再開する") : qsTr("送信を止める")
                    onClicked: returning.paused = !returning.paused
                }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    text: qsTr("「送信を止める」は、会議に入ったまま映像と音だけを止めます。")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
        }
    }
}
