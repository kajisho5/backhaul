import QtQuick
import QtQuick.Layouts
import Backhaul
import Backhaul.Video

// Return: what this PC sends into the meeting (the picture of a capture device, the
// sound of an input). The same choices as on the return role's own screen.
// Drawn as wiring the other way round: the venue's input on the right, what Zoom gets on
// the left, and what lies between (the plug-ins) in the middle, with the arrow towards Zoom.
ColumnLayout {
    id: root
    spacing: 0
    readonly property bool pictureOn: app.sendsVideo
    readonly property bool soundOn: app.sendsAudio
    readonly property string roleLine: app.role === "return" ? qsTr("今の役割「返し」：いつも送ります")
        : app.role === "all" ? (app.returnInAll ? qsTr("今の役割「1台でぜんぶ」：送ります") : qsTr("今の役割「1台でぜんぶ」：送りません"))
        : app.role === "audio" ? qsTr("今の役割「音声」：音声だけ送ります（映像は送りません）")
        : qsTr("今の役割では、返しは送りません。機器は、送る役割にすると選べます")

    // The three columns: what Zoom gets, what lies between, the venue's input.
    readonly property int gap: 24
    // Never narrower than the choices in it (with big text they grow).
    readonly property int leftWidth: Math.round(Math.max(200, Math.min(280, width * 0.24), sendAs.implicitWidth, channelChoice.implicitWidth))
    readonly property int rightWidth: Math.round(Math.max(240, Math.min(380, width * 0.33)))
    readonly property int middleWidth: width - leftWidth - rightWidth - 2 * gap
    // When the plug-ins do not fit between the columns, they get a line of their own below.
    readonly property bool chainBelow: chain.neededWidth > middleWidth

    // A wire with the arrow at its left end (towards Zoom). Broken: red and dashed.
    component Wire: Canvas {
        property bool broken: false
        readonly property color ink: broken ? Theme.stop : Theme.ink
        height: 12
        onInkChanged: requestPaint()
        onBrokenChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const c = getContext("2d")
            c.reset()
            c.fillStyle = ink
            c.beginPath()
            c.moveTo(10, 0); c.lineTo(0, 6); c.lineTo(10, 12); c.closePath()
            c.fill()
            if (broken) {
                for (let x = 10; x < width; x += 10) c.fillRect(x, 5, Math.min(6, width - x), 2)
            } else {
                c.fillRect(10, 5, width - 10, 2)
            }
        }
    }

    Text { text: qsTr("返し"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 6 }
    Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("会場の映像と音をZoomへ送る設定です。役割「返し」と「1台でぜんぶ」で使います。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // ---- the all-in-one switch ----
    Rectangle { Layout.fillWidth: true; Layout.topMargin: 22; Layout.preferredHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 16
        Layout.bottomMargin: 16
        spacing: 24
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("「1台でぜんぶ」のPCから返しを送る")
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("「送る」にすると、受けと返しを1台で行います。役割「返し」のPCは、ここに関係なくいつも送ります。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            // What this PC does now. No colour: not sending is a choice, not a fault.
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 6
                wrapMode: Text.WordWrap
                text: root.roleLine
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
        }
        Segmented {
            implicitHeight: 36
            Accessible.name: qsTr("「1台でぜんぶ」のPCから返しを送る")
            firstText: qsTr("送る")
            secondText: qsTr("送らない")
            first: app.returnInAll
            onChosen: (first) => app.returnInAll = first
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    // ---- the column heads ----
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 22
        Layout.bottomMargin: 10
        spacing: root.gap
        Text { Layout.preferredWidth: root.leftWidth; elide: Text.ElideRight; text: qsTr("Zoomへ送る"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: qsTr("途中"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { Layout.preferredWidth: root.rightWidth; elide: Text.ElideRight; text: qsTr("会場からの入力"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    // ---- picture ----
    RowLayout {
        id: videoSection
        Layout.fillWidth: true
        Layout.topMargin: 22
        Layout.bottomMargin: 22
        spacing: root.gap
        z: videoPick.open ? 20 : 0
        opacity: root.pictureOn ? 1.0 : 0.45
        Accessible.name: qsTr("映像の返し")

        ColumnLayout {
            Layout.preferredWidth: root.leftWidth
            Layout.maximumWidth: root.leftWidth
            Layout.alignment: Qt.AlignTop
            spacing: 6
            Text { text: qsTr("映像"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true; Layout.bottomMargin: 4 }
            Text { text: qsTr("送り方"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Segmented {
                id: sendAs
                implicitHeight: 36
                enabled: root.pictureOn
                Accessible.name: qsTr("映像の送り方")
                firstText: qsTr("カメラとして")
                secondText: qsTr("画面共有として")
                first: !app.returnAsShare
                onChosen: (first) => app.returnAsShare = !first
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 4
                wrapMode: Text.WordWrap
                text: app.returnAsShare ? qsTr("共有画面として大きく見えます。毎秒60コマまで送ります。ほかの人が共有している間は送れません（演者がスライドを共有する会では「カメラとして」にしてください）。")
                                        : qsTr("参加者の1人の映像として見えます。毎秒30コマまでです（Zoomのカメラ映像の上限）。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }

        // The wire from the venue's input to Zoom. A stopped input breaks it (red, dashed).
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 40
            readonly property bool broken: returning.problem.length > 0
            Wire {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                broken: parent.broken
            }
        }

        ColumnLayout {
            Layout.preferredWidth: root.rightWidth
            Layout.maximumWidth: root.rightWidth
            Layout.alignment: Qt.AlignTop
            spacing: 6
            z: videoPick.open ? 10 : 0
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("映像の入力（USBキャプチャー）"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                z: videoPick.open ? 10 : 0
                Dropdown {
                    id: videoPick
                    Layout.fillWidth: true
                    name: qsTr("映像の入力")
                    enabled: root.pictureOn && returning.available
                    options: returning.deviceNames
                    current: returning.deviceIndex
                    dimmed: returning.deviceIndex === 0
                    onPicked: (i) => returning.chooseDevice(i)
                }
                PlainButton {
                    visible: returning.available
                    enabled: root.pictureOn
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
                wrapMode: Text.WordWrap
                text: returning.problem.length > 0 ? "■ " + returning.problem
                      : (!returning.available && !app.demo) ? qsTr("このPCには映像を取り込める機器がありません。") : ""
                color: returning.problem.length > 0 ? Theme.stop : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Rectangle {
                Layout.topMargin: 6
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(width * 9 / 16)
                color: Theme.picture
                border.width: 1
                border.color: Theme.line
                Text {
                    anchors.centerIn: parent
                    width: parent.width - 24
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: returning.deviceIndex > 0 || app.demo ? qsTr("入力の映像（確認用）") : qsTr("映像の入力を選ぶと、ここに映ります")
                    color: Theme.dim; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
                FrameItem { anchors.fill: parent; anchors.margins: 1; slot: 1000; visible: root.pictureOn }
                Rectangle {
                    visible: returning.inputText.length > 0
                    x: 9; y: 9
                    color: "#b3000000"
                    width: Math.min(inLabel.implicitWidth + 12, parent.width - 18)
                    height: inLabel.implicitHeight + 4
                    Text {
                        id: inLabel
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.parent.width - 30)
                        elide: Text.ElideRight
                        text: qsTr("入力 ") + returning.inputText
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
                    }
                }
            }
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    // ---- sound ----
    ColumnLayout {
        Layout.fillWidth: true
        Layout.topMargin: 22
        Layout.bottomMargin: 22
        spacing: 18
        z: micPick.open || qualityPick.open ? 20 : 0
        opacity: root.soundOn ? 1.0 : 0.45
        Accessible.name: qsTr("音声の返し")

        RowLayout {
            Layout.fillWidth: true
            spacing: root.gap

            ColumnLayout {
                Layout.preferredWidth: root.leftWidth
                Layout.maximumWidth: root.leftWidth
                Layout.alignment: Qt.AlignTop
                spacing: 6
                z: qualityPick.open ? 10 : 0
                Text { text: qsTr("音声"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true; Layout.bottomMargin: 4 }
                Text { text: qsTr("音質"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Dropdown {
                    id: qualityPick
                    Layout.fillWidth: true
                    z: open ? 10 : 0
                    name: qsTr("Zoomへ送る音質")
                    enabled: root.soundOn
                    options: [qsTr("会話向け（Zoomの標準の加工）"), qsTr("原音（加工なし）"), qsTr("原音で高音質（音楽向け）")]
                    current: app.sendQuality
                    onPicked: (i) => app.sendQuality = i
                }
                Text { Layout.topMargin: 8; text: qsTr("チャンネル"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Segmented {
                    id: channelChoice
                    enabled: root.soundOn && app.sendQuality > 0
                    opacity: enabled ? 1.0 : Theme.dimOpacity
                    implicitHeight: 36
                    Accessible.name: qsTr("チャンネル")
                    firstText: qsTr("モノラル")
                    secondText: qsTr("ステレオ")
                    first: !app.sendStereo
                    onChosen: (first) => app.sendStereo = !first
                }
            }

            // Between: the plug-ins (or, when they have a line of their own, a plain wire).
            Item {
                id: middle
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 40
                implicitHeight: root.chainBelow ? 0 : chain.implicitHeight
                Wire {
                    visible: root.chainBelow
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                }
            }

            ColumnLayout {
                Layout.preferredWidth: root.rightWidth
                Layout.maximumWidth: root.rightWidth
                Layout.alignment: Qt.AlignTop
                spacing: 6
                z: micPick.open ? 10 : 0
                Text { text: qsTr("音声の入力"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    z: micPick.open ? 10 : 0
                    Dropdown {
                        id: micPick
                        Layout.fillWidth: true
                        name: qsTr("音声の入力")
                        enabled: root.soundOn && audio.micAvailable
                        options: audio.micNames
                        current: audio.micIndex
                        dimmed: audio.micIndex === 0
                        onPicked: (i) => audio.chooseMic(i)
                    }
                    PlainButton {
                        visible: audio.micAvailable && !app.audioAsio
                        enabled: root.soundOn
                        text: qsTr("探し直す")
                        textSize: 13
                        implicitHeight: 40
                        Accessible.name: qsTr("音声の機器を探し直す")
                        onClicked: audio.refreshMics()
                    }
                }
                LevelBar { Layout.fillWidth: true; Layout.topMargin: 6; label: "L"; level: root.soundOn ? audio.micLevels[0] : 0 }
                LevelBar { Layout.fillWidth: true; label: "R"; level: root.soundOn ? audio.micLevels[1] : 0 }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    text: audio.micProblem.length > 0 ? "■ " + audio.micProblem
                          : app.audioAsio && audio.micNames.length < 2 ? qsTr("ASIOの入力は、「音声出力」でASIOの機器を選ぶとここに並びます。")
                          : qsTr("送るのは、演者の声を抜いた会場の音（マイナスワン）にしてください。Zoomの声が混ざった音を送ると、演者に自分の声が遅れて返ります。")
                    color: audio.micProblem.length > 0 ? Theme.stop : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
        }

        // Where the plug-ins go when they do not fit between the columns.
        Item {
            id: below
            visible: root.chainBelow
            Layout.fillWidth: true
            implicitHeight: root.chainBelow ? chain.implicitHeight : 0
        }

        SettingsReturnChain {
            id: chain
            parent: root.chainBelow ? below : middle
            width: parent.width
            anchors.verticalCenter: root.chainBelow ? undefined : parent.verticalCenter
            enabled: root.soundOn
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: 14
        wrapMode: Text.WordWrap
        text: meeting.busy ? qsTr("会議に入っています。機器、送り方、音質の変更と「送る」は、次に会議へ入るときから効きます（「送らない」はすぐに止まります）。")
                           : qsTr("機器、送り方、音質の変更は、次に会議へ入るときから効きます。")
        color: meeting.busy ? Theme.warn : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
}
