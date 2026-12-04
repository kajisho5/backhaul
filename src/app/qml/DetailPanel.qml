import QtQuick
import QtQuick.Layouts
import Backhaul

// Settings of the selected slot, laid out along its signal path: where it comes in (the Zoom
// participant), what this PC does to the sound and the picture, and where it goes out (the
// desk channel, the files, the monitor). One copy per slot exists; only the selected one shows.
// In the sound role the picture plays no part, so its stretch and its exit are left out.
Item {
    id: root
    readonly property bool soundOnly: app.role === "audio"
    implicitHeight: stack.implicitHeight

    Item {
        id: stack
        anchors.left: parent.left
        anchors.right: parent.right
        implicitHeight: childrenRect.height

        Repeater {
            model: app.slotList
            delegate: ColumnLayout {
                id: one
                required property int index
                required property string number
                required property string label
                required property string zoomName
                required property string state
                required property string stateText
                required property bool alsoMuted
                required property string videoOut
                required property string sizeText
                required property string detailText
                required property string display
                required property string channelText
                required property double gainDb
                required property int delayMs
                required property bool freezeOnLoss
                required property int lossPolicy
                required property bool lossImageSet
                required property string lossImageName
                required property string lossImageLine
                required property bool lossImageProblem
                required property string lossImageUrl
                required property bool isShare
                required property bool held
                required property bool autoLevel
                required property int rotation
                required property int autoTargetDb
                required property int brightnessPct
                required property int videoDelayMs
                required property int contrastPct

                readonly property bool lost: state === "lost"
                readonly property bool unsteady: state === "unstable"
                readonly property string look: lost ? "stop" : unsteady ? "warn" : "solid"
                // What goes out instead of the live picture while the line is gone, in the words of the choice.
                readonly property string standIn: videoOut === "freeze" ? qsTr("静止")
                                                : videoOut === "card" ? qsTr("名前カード")
                                                : videoOut === "image" ? qsTr("画像")
                                                : videoOut === "black" ? qsTr("黒") : ""
                readonly property string lostNote: {
                    if (!lost) return ""
                    let t = qsTr("音が届いていません。")
                    if (root.soundOnly) return t
                    if (videoOut === "freeze") t += qsTr("映像は最後の画面で静止しています（回線切れ時の設定）。")
                    else if (videoOut === "card") t += qsTr("映像は名前カードを出しています（回線切れ時の設定）。")
                    else if (videoOut === "image") t += qsTr("映像は差し替え画像を出しています（回線切れ時の設定）。")
                    else if (videoOut === "black") t += qsTr("映像は黒を出しています（回線切れ時の設定）。")
                    return t
                }
                // Neither the state nor the camera's muting is coloured: only stopped and unsteady.
                readonly property string quietState: {
                    let words = []
                    if (state === "camoff" || state === "mute") words.push(stateText)
                    if (alsoMuted && state !== "mute") words.push(qsTr("ミュート"))
                    return words.join("　")
                }

                visible: app.selected === index
                width: stack.width
                spacing: 0

                Text { text: qsTr("選択中"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text {
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    Layout.bottomMargin: 18
                    text: qsTr("枠 ") + one.number + "　" + one.label
                    elide: Text.ElideRight
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(21); font.bold: true
                }

                // ---- where it comes in ----
                RailStretch {
                    node: "start"
                    look: one.look
                    bottomGap: 22
                    Text { text: one.isShare ? qsTr("Zoomの共有画面") : qsTr("Zoomの参加者"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 2
                        elide: Text.ElideRight
                        text: one.zoomName.length > 0 ? one.zoomName : qsTr("未割り当て")
                        color: one.zoomName.length > 0 ? Theme.ink : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
                    }
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 3
                        wrapMode: Text.WordWrap
                        text: one.sizeText + (one.detailText.length > 0 ? "　" + one.detailText : "")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    Text {
                        visible: one.lost || one.unsteady
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        wrapMode: Text.WordWrap
                        text: Theme.stateMark(one.state) + (one.isShare && one.lost ? qsTr("共有停止") : one.lost ? qsTr("回線切れ") : one.stateText)
                        color: Theme.stateInk(one.state)
                        font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                    }
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        wrapMode: Text.WordWrap
                        lineHeight: 1.2
                        text: one.lostNote
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        wrapMode: Text.WordWrap
                        text: one.quietState
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                }

                // ---- what this PC does to the sound ----
                RailStretch {
                    node: "circle"
                    nodeText: one.number
                    bottomGap: 24
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 24
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap
                        text: qsTr("枠 ") + one.number + qsTr(" の音")
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                    }
                    RailStepper {
                        Layout.topMargin: 8
                        label: qsTr("音量")
                        valueText: (one.gainDb > 0 ? "+" : "") + one.gainDb.toFixed(1)
                        unit: "dB"
                        onStep: (direction) => app.nudgeGain(one.index, direction)
                    }
                    // Keeps this slot's sound near a target loudness by itself. Off unless switched on.
                    RowLayout {
                        visible: app.playsAudio
                        Layout.fillWidth: true
                        Layout.topMargin: 14
                        spacing: 12
                        Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("自動の音量そろえ"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        Segmented {
                            Accessible.name: qsTr("自動の音量そろえ")
                            firstText: qsTr("切")
                            secondText: qsTr("入")
                            first: !one.autoLevel
                            onChosen: (first) => app.setAutoLevel(one.index, !first)
                        }
                    }
                    RailStepper {
                        visible: app.playsAudio && one.autoLevel
                        Layout.topMargin: 10
                        label: qsTr("目標")
                        valueText: one.autoTargetDb.toString()
                        unit: "dBFS"
                        onStep: (direction) => app.nudgeAutoTarget(one.index, direction)
                    }
                    PluginRack {
                        visible: !one.isShare && app.playsAudio
                        Layout.fillWidth: true
                        Layout.topMargin: 14
                        target: one.index
                    }
                    RailStepper {
                        Layout.topMargin: 14
                        label: qsTr("音の遅延")
                        valueText: one.delayMs.toString()
                        unit: "ms"
                        onStep: (direction) => app.nudgeDelay(one.index, direction)
                    }
                }

                // ---- what this PC does to the picture (not in the sound role) ----
                RailStretch {
                    visible: !root.soundOnly
                    node: "tick"
                    bottomGap: 24
                    Text {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 24
                        verticalAlignment: Text.AlignVCenter
                        wrapMode: Text.WordWrap
                        text: qsTr("枠 ") + one.number + qsTr(" の映像")
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                    }
                    // The picture held back to line it up with a sound that comes later. A slide takes none.
                    RailStepper {
                        visible: !one.isShare
                        Layout.topMargin: 8
                        label: qsTr("映像の遅延")
                        valueText: one.videoDelayMs.toString()
                        unit: "ms"
                        onStep: (direction) => app.nudgeVideoDelay(one.index, direction)
                    }
                    // The picture of this slot, a little brighter or flatter. The monitors and the tile show the same.
                    RailStepper {
                        Layout.topMargin: one.isShare ? 8 : 14
                        label: qsTr("明るさ")
                        valueText: (one.brightnessPct > 0 ? "+" : "") + one.brightnessPct
                        unit: "%"
                        onStep: (direction) => app.nudgeBrightness(one.index, direction)
                    }
                    RailStepper {
                        Layout.topMargin: 14
                        label: qsTr("コントラスト")
                        valueText: one.contrastPct.toString()
                        unit: "%"
                        onStep: (direction) => app.nudgeContrast(one.index, direction)
                    }
                    // A picture shot upright (a phone) can be turned a quarter to fill a wide output.
                    // The label above the choice: three choices and the label do not always share a line.
                    Text { Layout.fillWidth: true; Layout.topMargin: 14; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("向き"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    RailChoices {
                        name: qsTr("向き")
                        options: [qsTr("なし"), qsTr("右回転"), qsTr("左回転")]
                        current: one.rotation
                        onPicked: (index) => app.setRotation(one.index, index)
                    }
                    // The sharer's pointer over the slide, as in the slide role.
                    ShareCursorChoice {
                        visible: one.isShare
                        Layout.fillWidth: true
                        Layout.topMargin: 14
                        textSize: 13
                    }
                }

                // ---- where it goes out ----
                RailStretch {
                    bottomGap: 10
                    Text { text: qsTr("会場への出口"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                }
                RailStretch {
                    visible: app.playsAudio
                    node: "branch"
                    bottomGap: 20
                    RailExit {
                        name: one.channelText.length > 0 ? qsTr("卓 ") + one.channelText.replace(/・/g, "、") : qsTr("卓")
                        note: one.channelText.length > 0 ? "" : qsTr("chを選んでいません")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        spacing: 12
                        Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("会場へ出す音"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        Segmented {
                            Accessible.name: qsTr("会場へ出す音")
                            firstText: qsTr("出す")
                            secondText: qsTr("止める")
                            first: !one.held
                            onChosen: (first) => app.setHeld(one.index, !first)
                        }
                    }
                }
                RailStretch {
                    node: "branch"
                    last: root.soundOnly
                    bottomGap: root.soundOnly ? 0 : 20
                    RailExit {
                        name: qsTr("ファイル")
                        note: app.playsAudio ? qsTr("録音とスナップショット") : qsTr("スナップショット")
                    }
                    // Recording of this slot's sound to a file. Off unless switched on here.
                    RowLayout {
                        visible: app.playsAudio
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        spacing: 12
                        Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("録音"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        Segmented {
                            Accessible.name: qsTr("録音")
                            firstText: qsTr("切")
                            secondText: qsTr("入")
                            first: audio.recordOn[one.index] !== true
                            onChosen: (first) => audio.setRecording(one.index, !first)
                        }
                    }
                    Text {
                        visible: app.playsAudio && text.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        wrapMode: Text.WordWrap
                        text: audio.recordTexts[one.index] || ""
                        color: audio.recordFailed[one.index] === true ? Theme.stop : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    // Saves this slot's newest picture as a PNG next to the recordings. Not a change to the
                    // set-up, so it stays usable while locked; off while the slot has no picture.
                    PlainButton {
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        text: qsTr("スナップショットを保存")
                        textSize: 13
                        enabled: snapshots.ready[one.index] === true
                        onClicked: snapshots.save(one.index)
                    }
                    Text {
                        visible: text.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        wrapMode: Text.WrapAnywhere
                        text: snapshots.texts[one.index] || ""
                        color: snapshots.failed[one.index] === true ? Theme.stop : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                }
                RailStretch {
                    visible: !root.soundOnly
                    node: "branch"
                    last: true
                    bottomGap: 0
                    RailExit {
                        name: one.display.length > 0 ? one.display.replace(/・/g, "、") : qsTr("モニター")
                        note: one.display.length > 0 ? "" : qsTr("出力先を選んでいません")
                    }
                    Text { Layout.fillWidth: true; Layout.topMargin: 8; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("回線切れ時"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    RailChoices {  // a slide has no name card or image: it holds the last picture or goes black
                        name: qsTr("回線切れ時")
                        options: one.isShare ? [qsTr("静止"), qsTr("黒")] : [qsTr("静止"), qsTr("名前カード"), qsTr("画像")]
                        current: one.isShare ? (one.freezeOnLoss ? 0 : 1) : one.lossPolicy
                        onPicked: (index) => { if (one.isShare) app.setFreezeOnLoss(one.index, index === 0); else app.setLossPolicy(one.index, index) }
                    }
                    Text {
                        visible: one.lost && one.standIn.length > 0
                        Layout.fillWidth: true
                        Layout.topMargin: 6
                        wrapMode: Text.WordWrap
                        text: qsTr("いま「%1」で出しています").arg(one.standIn)
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    // The stand-in image: what was chosen, whether it can be shown, and where to change it.
                    RowLayout {
                        visible: !one.isShare && one.lossPolicy === 2
                        Layout.fillWidth: true
                        Layout.topMargin: 10
                        spacing: 10
                        Rectangle {
                            Layout.preferredWidth: 64
                            Layout.preferredHeight: 36
                            color: Theme.picture
                            border.width: 1
                            border.color: Theme.line
                            Image {
                                anchors.fill: parent
                                anchors.margins: 1
                                source: one.lossImageUrl
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                sourceSize.width: 128
                                sourceSize.height: 72
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text { Layout.fillWidth: true; elide: Text.ElideMiddle; text: one.lossImageName; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: one.lossImageLine.replace(/・/g, "　"); color: one.lossImageProblem ? Theme.stop : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
                        }
                    }
                    RowLayout {
                        visible: !one.isShare && one.lossPolicy === 2
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        spacing: 8
                        PlainButton {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("画像を選ぶ…")
                            enabled: !app.locked
                            onClicked: app.chooseLossImage(one.index)
                        }
                        PlainButton {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            text: qsTr("外す")
                            enabled: !app.locked && one.lossImageSet
                            onClicked: app.removeLossImage(one.index)
                        }
                    }
                }
            }
        }
    }
}
