import QtQuick
import QtQuick.Layouts
import Backhaul

// Operator screen of the sound role, drawn as the all-in-one screen but for the sound only:
// one line per person from Zoom to the desk channel, the device the voices go out through
// (with its channels and the sound check), then the reverse line of the desk's mix-minus into
// the meeting and the device it comes in from. The selected person's settings are on the right.
Flickable {
    id: root
    contentHeight: page.implicitHeight + 24
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    // Wide enough for each device's controls beside its channels / plug-ins.
    readonly property bool roomy: width >= Math.round(760 * Theme.textScale)
    // The person lines: narrower columns where the screen is short of room (a narrow window,
    // big letters), so that every column stays on the screen.
    readonly property real scaleCap: Math.min(Theme.textScale, 1.2)
    readonly property bool wide: width >= Math.round(1000 * Theme.textScale)
    readonly property int nameW: Math.round((wide ? 200 : 150) * scaleCap)
    readonly property int chW: Math.round(70 * scaleCap)
    readonly property int meterW: Math.round((wide ? 180 : 110) * scaleCap)
    readonly property int gainW: Math.round(70 * scaleCap)
    readonly property int holdW: Math.round(84 * scaleCap)
    readonly property int deviceW: Math.round(300 * scaleCap)

    // What the mix-minus into the meeting is doing.
    readonly property bool micUsed: audio.micIndex > 0
    readonly property string micState: meeting.sendingAudio ? qsTr("送信中")
                                       : root.micUsed ? (app.connected ? qsTr("まだ送れていません") : qsTr("取り込み中（会議の外）"))
                                       : qsTr("使っていません")
    readonly property bool micWaiting: !meeting.sendingAudio && root.micUsed

    ColumnLayout {
        id: page
        width: root.width
        spacing: 0

        // ---- the heading of the columns ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 16
                Text { Layout.preferredWidth: root.nameW; elide: Text.ElideRight; text: qsTr("Zoomの参加者の声"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: qsTr("枠"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { Layout.preferredWidth: root.chW; elide: Text.ElideRight; text: qsTr("卓の ch"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { Layout.preferredWidth: root.meterW; elide: Text.ElideRight; text: qsTr("レベル"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { Layout.preferredWidth: root.gainW; elide: Text.ElideRight; text: qsTr("音量"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Item { Layout.preferredWidth: root.holdW }
            }
        }

        // ---- one line per person ----
        Repeater {
            model: app.slotList
            delegate: Item {
                id: line
                required property int index
                required property string number
                required property string label
                required property string zoomName
                required property string state
                required property string stateText
                required property bool alsoMuted
                required property bool isShare
                required property double level
                required property double gainDb
                required property string channelText
                required property bool held
                readonly property bool chosen: app.selected === index
                readonly property bool lost: state === "lost"
                readonly property bool nobody: state === "unassigned"
                // Pictures do not matter here: only gone, muted or fine. Only gone takes a colour.
                readonly property string reason: lost ? "■ " + qsTr("回線切れ")
                                                 : (state === "mute" || alsoMuted) ? qsTr("ミュート")
                                                 : nobody ? qsTr("参加者を割り当てていません") : ""
                // About how long the line from Zoom is, from the widths (reading the line's own width made
                // the row lay itself out again and again).
                readonly property bool wordsOnWire: !root.visible || (width - 40 - root.nameW - 34 - root.chW - root.meterW - root.gainW - root.holdW - 112) / 2 >= Theme.px(12) * 7
                function choose() { app.selected = index }
                visible: !isShare
                Layout.fillWidth: true
                Layout.preferredHeight: visible ? Math.max(64, wire.implicitHeight + 4, nameText.parent.implicitHeight + 24) : 0
                activeFocusOnTab: visible
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("枠") + number + " " + label + " " + stateText
                Accessible.onPressAction: choose()
                Keys.onReturnPressed: choose()
                Keys.onSpacePressed: choose()

                Rectangle { anchors.fill: parent; color: line.chosen ? Theme.panel : "transparent" }
                Rectangle { visible: line.activeFocus; anchors.fill: parent; color: "transparent"; border.width: 1; border.color: Theme.ink }
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                MouseArea { anchors.fill: parent; onClicked: { line.choose(); line.forceActiveFocus() } }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    spacing: 16
                    ColumnLayout {
                        Layout.preferredWidth: root.nameW
                        Layout.maximumWidth: root.nameW
                        spacing: 2
                        Text {
                            id: nameText
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: line.zoomName.length > 0 ? line.zoomName : line.label + qsTr("（未割り当て）")
                            color: line.zoomName.length > 0 ? Theme.ink : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: line.zoomName.length > 0
                        }
                        // With a short line the reason goes here instead of under the line.
                        Text {
                            visible: !line.wordsOnWire && line.reason.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: line.reason
                            color: line.lost ? Theme.stop : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: line.lost
                        }
                    }
                    RouteWire {
                        id: wire
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        implicitHeight: 48
                        Layout.minimumWidth: 24
                        look: line.lost ? "stop" : line.nobody ? "idle" : "solid"
                        reason: line.wordsOnWire ? line.reason : ""
                        reasonColor: line.lost ? Theme.stop : Theme.mute
                        reasonStrong: line.lost
                    }
                    Rectangle {
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                        Layout.alignment: Qt.AlignVCenter
                        radius: width / 2
                        color: "transparent"
                        border.width: 2
                        border.color: line.nobody ? Theme.line : Theme.ink
                        Text {
                            anchors.centerIn: parent
                            text: line.number
                            color: line.nobody ? Theme.mute : Theme.ink
                            font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                        }
                    }
                    RouteWire {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 24
                        Layout.alignment: Qt.AlignVCenter
                        implicitHeight: 40
                        look: line.channelText.length > 0 && !line.nobody ? "solid" : "idle"
                    }
                    Text {
                        Layout.preferredWidth: root.chW
                        Layout.maximumWidth: root.chW
                        elide: Text.ElideRight
                        text: line.channelText.length > 0 ? line.channelText.replace(/・/g, "、") : qsTr("出さない")
                        color: line.channelText.length > 0 ? Theme.ink : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(line.channelText.length > 0 ? 16 : 13); font.bold: line.channelText.length > 0
                    }
                    Item {
                        Layout.preferredWidth: root.meterW
                        Layout.maximumWidth: root.meterW
                        Layout.preferredHeight: Math.max(16, lostText.implicitHeight)
                        Text {
                            id: lostText
                            visible: line.lost
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width
                            elide: Text.ElideRight
                            text: qsTr("音が届いていません")
                            color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                        }
                        RowLayout {
                            visible: !line.lost
                            anchors.fill: parent
                            spacing: 10
                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 6
                                color: Theme.groove
                                Accessible.role: Accessible.Indicator
                                Accessible.name: qsTr("音量メーター")
                                // Held: the meter still shows what arrives, greyed, since none of it goes out.
                                Rectangle {
                                    height: parent.height
                                    width: parent.width * Math.max(0, Math.min(1, line.level))
                                    color: line.held ? Theme.mute : Theme.ink
                                }
                            }
                            Text {
                                Layout.preferredWidth: Math.round(30 * Theme.textScale)
                                horizontalAlignment: Text.AlignRight
                                // 0 on the scale is -60 dB or quieter: a dash rather than a made-up number.
                                text: line.level <= 0.001 ? "—" : (line.level >= 1 ? "0" : "−" + Math.round(60 - line.level * 60))
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                            }
                        }
                    }
                    Text {
                        Layout.preferredWidth: root.gainW
                        Layout.maximumWidth: root.gainW
                        elide: Text.ElideRight
                        text: (line.gainDb > 0 ? "+" : "") + line.gainDb.toFixed(1) + " dB"
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                    Item {
                        Layout.preferredWidth: root.holdW
                        Layout.preferredHeight: hold.height
                        PlainButton {
                            id: hold
                            anchors.right: parent.right
                            text: line.held ? qsTr("音止め中") : qsTr("音止め")
                            strong: line.held
                            textSize: 13
                            implicitHeight: 32
                            Accessible.name: line.held ? qsTr("枠") + line.number + qsTr("の音を戻す") : qsTr("枠") + line.number + qsTr("の音を止める")
                            onClicked: app.setHeld(line.index, !line.held)
                        }
                    }
                }
            }
        }

        // ---- the device the voices go out through ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: speaker.implicitHeight + 42
            z: speakerPick.open ? 10 : 1
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

            ColumnLayout {
                id: speaker
                x: 20; y: 20
                width: parent.width - 40
                spacing: 12
                // A test signal that would start from silence during a meeting waits here
                // until the operator says yes. While one already sounds, more need no question.
                property var waiting: null
                function ask(run) {
                    if (app.connected && !audio.testing) waiting = run
                    else run()
                }
                Connections {
                    target: app
                    function onChanged() { if (!app.connected) speaker.waiting = null }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 14
                    Flow {
                        Layout.fillWidth: true
                        spacing: 14
                        Text { text: qsTr("出口の機器　スピーカー"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
                        Text {
                            height: Math.max(implicitHeight, Theme.px(16) * 1.3)
                            verticalAlignment: Text.AlignVCenter
                            text: qsTr("Zoomの声を出す機器（") + (app.audioAsio ? "ASIO" : "WASAPI") + "）"
                            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                    }
                    Text {
                        text: app.audioOk ? qsTr("出力中") : "■ " + qsTr("止まっています")
                        color: app.audioOk ? Theme.ink : Theme.stop
                        font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.roomy ? 2 : 1
                    columnSpacing: 32
                    rowSpacing: 16

                    ColumnLayout {
                        Layout.preferredWidth: root.roomy ? root.deviceW : -1
                        Layout.maximumWidth: root.roomy ? root.deviceW : Number.POSITIVE_INFINITY
                        Layout.fillWidth: !root.roomy
                        Layout.alignment: Qt.AlignTop
                        spacing: 10
                        z: 5
                        Dropdown {
                            id: speakerPick
                            Layout.fillWidth: true
                            z: open ? 20 : 0
                            name: qsTr("スピーカーの機器")
                            enabled: audio.available
                            options: app.demo ? [app.audioDeviceName] : audio.deviceNames
                            current: app.demo ? 0 : audio.deviceIndex
                            dimmed: !app.demo && audio.deviceIndex === 0
                            onPicked: (i) => audio.chooseDevice(i)
                        }
                        // ---- sound check ----
                        Flow {
                            visible: audio.outputLevels.length > 0
                            Layout.fillWidth: true
                            Layout.topMargin: 6
                            spacing: 10
                            Text {
                                height: 32
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("サウンドチェック")
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                            }
                            Segmented {
                                firstText: qsTr("サイン 1kHz")
                                secondText: qsTr("ピンクノイズ")
                                first: audio.testKind === 0
                                onChosen: (first) => audio.testKind = first ? 0 : 1
                            }
                        }
                        Row {
                            visible: audio.outputLevels.length > 0
                            spacing: 8
                            PlainButton {
                                text: "−"; textSize: 15; implicitWidth: 32; implicitHeight: 32
                                enabled: audio.testLevelDb > audio.testLevelMin
                                Accessible.name: qsTr("テスト音を小さくする")
                                onClicked: audio.nudgeTestLevel(-1)
                            }
                            Text {
                                width: Math.round(70 * Theme.textScale); height: 32
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: audio.testLevelDb + " dB"
                                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
                            }
                            PlainButton {
                                text: "＋"; textSize: 15; implicitWidth: 32; implicitHeight: 32
                                enabled: audio.testLevelDb < audio.testLevelMax
                                Accessible.name: qsTr("テスト音を大きくする")
                                onClicked: audio.nudgeTestLevel(1)
                            }
                        }
                        Flow {
                            visible: audio.outputLevels.length > 0
                            Layout.fillWidth: true
                            spacing: 8
                            PlainButton {
                                text: audio.testSweeping ? qsTr("順に鳴らしています") : qsTr("1から順に")
                                implicitHeight: 32
                                enabled: !audio.testSweeping
                                Accessible.name: qsTr("出力1から順にテスト音を鳴らす")
                                onClicked: speaker.ask(() => audio.sweepTest())
                            }
                            PlainButton {
                                text: qsTr("すべて止める")
                                implicitHeight: 32
                                enabled: audio.testing
                                tint: audio.testing ? Theme.warn : Theme.ink
                                onClicked: audio.stopTest()
                            }
                        }
                        Text {
                            visible: text.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            lineHeight: 1.2
                            text: audio.problem.length > 0 ? "■ " + audio.problem
                                  : (!audio.available && !app.demo) ? qsTr("このPCでは音を出せません。")
                                  : qsTr("テスト音は選んだ出力にだけ出て、Zoomへは送りません。WASAPIとASIOの切り替えは「設定 → 音声出力」にあります。")
                            color: audio.problem.length > 0 ? Theme.stop : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: audio.problem.length > 0
                        }
                    }

                    // The device's outputs, each with its meter and a test signal.
                    GridLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        columns: 2
                        columnSpacing: 32
                        rowSpacing: 0
                        flow: GridLayout.TopToBottom
                        rows: Math.ceil(audio.outputLevels.length / 2)
                        Repeater {
                            model: audio.outputLevels
                            delegate: Item {
                                id: channel
                                required property int index
                                required property var modelData
                                readonly property bool sounding: audio.testOn[index] === true
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.preferredHeight: Math.max(40, test.height + 8)
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                                RowLayout {
                                    anchors.fill: parent
                                    spacing: 10
                                    Text {
                                        Layout.preferredWidth: Math.round(40 * Theme.textScale)
                                        text: "ch " + (channel.index + 1)
                                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                                    }
                                    LevelBar {
                                        Layout.fillWidth: true
                                        label: ""
                                        level: channel.modelData
                                        limited: audio.outputLimited[channel.index] === true
                                    }
                                    PlainButton {
                                        id: test
                                        text: channel.sounding ? qsTr("停止") : qsTr("鳴らす")
                                        strong: channel.sounding
                                        tint: channel.sounding ? Theme.warn : Theme.ink
                                        textSize: 13
                                        implicitHeight: 30
                                        Accessible.name: qsTr("出力") + (channel.index + 1) + qsTr("のテスト音を") + (channel.sounding ? qsTr("止める") : qsTr("鳴らす"))
                                        onClicked: speaker.ask(() => audio.toggleTest(channel.index))
                                    }
                                }
                            }
                        }
                    }
                }
                // During a meeting the first press is asked about once: the venue would hear it.
                Rectangle {
                    visible: speaker.waiting !== null
                    Layout.fillWidth: true
                    implicitHeight: confirm.implicitHeight + 20
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.warn
                    RowLayout {
                        id: confirm
                        x: 12; y: 10
                        width: parent.width - 24
                        spacing: 10
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: "▲ " + qsTr("会議に入っています。会場のスピーカーからテスト音が出ます（Zoomへは送りません）。")
                            color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                        PlainButton {
                            text: qsTr("鳴らす"); strong: true; tint: Theme.warn
                            onClicked: { const run = speaker.waiting; speaker.waiting = null; run() }
                        }
                        PlainButton { text: qsTr("やめる"); onClicked: speaker.waiting = null }
                    }
                }
            }
        }

        // ---- the reverse line: the desk's mix-minus into the meeting ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(64, back.implicitHeight + 20)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                id: back
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 16
                ColumnLayout {
                    Layout.preferredWidth: root.nameW
                    Layout.maximumWidth: root.nameW
                    spacing: 3
                    Text { Layout.fillWidth: true; elide: Text.ElideRight; text: qsTr("Zoomへ"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
                    Text { Layout.fillWidth: true; wrapMode: root.visible ? Text.WordWrap : Text.NoWrap; text: qsTr("卓のマイナスワンを送る"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 24
                    Layout.alignment: Qt.AlignVCenter
                    implicitHeight: 40
                    arrow: true
                    look: !root.micUsed ? "idle" : root.micWaiting && app.connected ? "warn" : "solid"
                }
                Rectangle {
                    Layout.preferredWidth: 34
                    Layout.preferredHeight: 34
                    Layout.alignment: Qt.AlignVCenter
                    radius: width / 2
                    color: "transparent"
                    border.width: 2
                    border.color: root.micUsed ? Theme.ink : Theme.line
                    Text { anchors.centerIn: parent; text: qsTr("返"); color: root.micUsed ? Theme.ink : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                }
                RouteWire {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 24
                    Layout.alignment: Qt.AlignVCenter
                    implicitHeight: 40
                    look: root.micUsed ? "solid" : "idle"
                }
                Text {
                    Layout.preferredWidth: root.chW
                    Layout.maximumWidth: root.chW
                    elide: Text.ElideRight
                    text: qsTr("マイク")
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
                ColumnLayout {
                    Layout.preferredWidth: root.meterW
                    Layout.maximumWidth: root.meterW
                    spacing: 6
                    LevelBar { Layout.fillWidth: true; label: "L"; level: audio.micLevels[0] }
                    LevelBar { Layout.fillWidth: true; label: "R"; level: audio.micLevels[1] }
                }
                Text {
                    Layout.preferredWidth: root.gainW + root.holdW + 16
                    Layout.maximumWidth: root.gainW + root.holdW + 16
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                    text: (root.micWaiting && app.connected ? "▲ " : "") + root.micState
                    color: meeting.sendingAudio ? Theme.ink : root.micWaiting && app.connected ? Theme.warn : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
            }
        }

        // ---- the device the mix-minus comes in from ----
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: mic.implicitHeight + 42
            z: micPick.open || qualityPick.open ? 10 : 0
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

            ColumnLayout {
                id: mic
                x: 20; y: 20
                width: parent.width - 40
                spacing: 12
                Flow {
                    Layout.fillWidth: true
                    spacing: 14
                    Text { text: qsTr("入口の機器　マイク"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
                    Text {
                        height: Math.max(implicitHeight, Theme.px(16) * 1.3)
                        verticalAlignment: Text.AlignVCenter
                        text: qsTr("Zoomへ送る機器")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                }
                GridLayout {
                    Layout.fillWidth: true
                    columns: root.roomy ? 2 : 1
                    columnSpacing: 32
                    rowSpacing: 16

                    ColumnLayout {
                        Layout.preferredWidth: root.roomy ? root.deviceW : -1
                        Layout.maximumWidth: root.roomy ? root.deviceW : Number.POSITIVE_INFINITY
                        Layout.fillWidth: !root.roomy
                        Layout.alignment: Qt.AlignTop
                        spacing: 8
                        z: 5
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            z: micPick.open ? 10 : 0
                            Dropdown {
                                id: micPick
                                Layout.fillWidth: true
                                name: qsTr("マイクの機器")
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
                                Accessible.name: qsTr("マイクの機器を探し直す")
                                onClicked: audio.refreshMics()
                            }
                        }
                        Text { Layout.topMargin: 6; text: qsTr("音質"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        Dropdown {
                            id: qualityPick
                            Layout.fillWidth: true
                            z: open ? 10 : 0
                            name: qsTr("Zoomへ送る音質")
                            options: [qsTr("会話向け（Zoomの標準の加工）"), qsTr("原音（加工なし）"), qsTr("原音で高音質（音楽向け）")]
                            current: app.sendQuality
                            onPicked: (i) => app.sendQuality = i
                        }
                        Segmented {
                            Layout.topMargin: 2
                            enabled: app.sendQuality > 0
                            opacity: enabled ? 1.0 : Theme.dimOpacity
                            firstText: qsTr("モノラル")
                            secondText: qsTr("ステレオ")
                            first: !app.sendStereo
                            onChosen: (first) => app.sendStereo = !first
                        }
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 2
                            wrapMode: Text.WordWrap
                            lineHeight: 1.2
                            text: audio.micProblem.length > 0 ? "■ " + audio.micProblem
                                  : meeting.sendNote.length > 0 ? "▲ " + meeting.sendNote
                                  : (!audio.micAvailable && !app.demo) ? qsTr("このPCには取り込める機器がありません。")
                                  : app.audioAsio && audio.micNames.length < 2 ? qsTr("ASIOの入力は、スピーカー側の機器を選ぶとここに並びます。")
                                  : meeting.busy ? qsTr("機器、音質、ステレオの変更は、次に会議へ入るときから効きます。")
                                  : qsTr("卓で作ったマイナスワン（演者の声を抜いた音）をつないでください。ステレオは原音のときだけ選べます。")
                            color: audio.micProblem.length > 0 ? Theme.stop : meeting.sendNote.length > 0 ? Theme.warn : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: audio.micProblem.length > 0 || meeting.sendNote.length > 0
                        }
                    }
                    PluginRack {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        target: -1
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.margins: 20
            Layout.topMargin: 14
            wrapMode: Text.WordWrap
            text: qsTr("映像：このPCでは扱いません　／　出力チャンネルの割り当ては「設定 → 枠」で変えます")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }
}
