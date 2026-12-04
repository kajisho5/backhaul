import QtQuick
import QtQuick.Layouts
import Backhaul

// Settings of the selected slot. One copy per slot exists; only the selected one shows.
Item {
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

                visible: app.selected === index
                width: stack.width
                spacing: 4

                Text { text: qsTr("選択中"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
                Text {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                    text: qsTr("枠 ") + one.number + "　" + one.label
                    elide: Text.ElideRight
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true
                }

                Repeater {
                    model: [
                        { k: qsTr("参加者"), v: one.zoomName.length > 0 ? one.zoomName : qsTr("未割り当て"), mono: false },
                        { k: qsTr("映像"), v: one.sizeText + (one.detailText.length > 0 ? "　" + one.detailText : ""), mono: false },
                        { k: qsTr("出力先"), v: [one.display.replace(/・/g, "、"), one.channelText.replace(/・/g, ", ")].filter(t => t.length > 0).join("　") || qsTr("未設定"), mono: false }
                    ]
                    delegate: Item {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 34
                        Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.k; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.right: parent.right
                            width: parent.width - 70
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideLeft
                            text: modelData.v
                            color: Theme.ink
                            font.family: app.sansFamily
                            font.pixelSize: Theme.px(13)
                        }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                    }
                }

                // Saves this slot's newest picture as a PNG next to the recordings. Not a change to the
                // set-up, so it stays usable while locked; off while the slot has no picture.
                PlainButton {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    text: qsTr("スナップショットを保存")
                    textSize: 13
                    implicitHeight: 40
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

                Stepper {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    label: qsTr("音量")
                    valueText: (one.gainDb > 0 ? "+" : "") + one.gainDb.toFixed(1)
                    unit: "dB"
                    onStep: (direction) => app.nudgeGain(one.index, direction)
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }
                RowLayout {
                    visible: app.playsAudio
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("会場へ出す音"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Segmented {
                        Accessible.name: qsTr("会場へ出す音")
                        firstText: qsTr("出す")
                        secondText: qsTr("止める")
                        first: !one.held
                        onChosen: (first) => app.setHeld(one.index, !first)
                    }
                }
                Rectangle { visible: app.playsAudio; Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }
                // Keeps this slot's sound near a target loudness by itself. Off unless switched on.
                RowLayout {
                    visible: app.playsAudio
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("自動の音量そろえ"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Segmented {
                        Accessible.name: qsTr("自動の音量そろえ")
                        firstText: qsTr("切")
                        secondText: qsTr("入")
                        first: !one.autoLevel
                        onChosen: (first) => app.setAutoLevel(one.index, !first)
                    }
                }
                Stepper {
                    visible: app.playsAudio && one.autoLevel
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    label: qsTr("目標")
                    valueText: one.autoTargetDb.toString()
                    unit: "dBFS"
                    onStep: (direction) => app.nudgeAutoTarget(one.index, direction)
                }
                Rectangle { visible: app.playsAudio; Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }
                // Recording of this slot's sound to a file. Off unless switched on here.
                RowLayout {
                    visible: app.playsAudio
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Text { Layout.fillWidth: true; text: qsTr("録音"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13 }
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
                    font.family: app.sansFamily; font.pixelSize: 12
                }
                Rectangle { visible: app.playsAudio; Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }
                Stepper {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    label: qsTr("音の遅延")
                    labelWidth: 92
                    valueText: one.delayMs.toString()
                    unit: "ms"
                    onStep: (direction) => app.nudgeDelay(one.index, direction)
                }
                // The picture held back to line it up with a sound that comes later. A slide takes none.
                Stepper {
                    visible: !one.isShare
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    label: qsTr("映像の遅延")
                    labelWidth: 92
                    valueText: one.videoDelayMs.toString()
                    unit: "ms"
                    onStep: (direction) => app.nudgeVideoDelay(one.index, direction)
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }
                // The picture of this slot, a little brighter or flatter. The monitors and the tile show the same.
                Stepper {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    label: qsTr("明るさ")
                    labelWidth: 92
                    valueText: (one.brightnessPct > 0 ? "+" : "") + one.brightnessPct
                    unit: "%"
                    onStep: (direction) => app.nudgeBrightness(one.index, direction)
                }
                Stepper {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    label: qsTr("コントラスト")
                    labelWidth: 92
                    valueText: one.contrastPct.toString()
                    unit: "%"
                    onStep: (direction) => app.nudgeContrast(one.index, direction)
                }
                // A picture shot upright (a phone) can be turned a quarter to fill a wide output.
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Text { Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap; text: qsTr("向き"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    ChoiceBar {
                        Accessible.name: qsTr("向き")
                        options: [qsTr("なし"), qsTr("右回転"), qsTr("左回転")]
                        current: one.rotation
                        onPicked: (index) => app.setRotation(one.index, index)
                    }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }

                PluginRack {
                    visible: !one.isShare && app.playsAudio
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    target: one.index
                }
                Rectangle { visible: !one.isShare && app.playsAudio; Layout.fillWidth: true; Layout.preferredHeight: 1; Layout.topMargin: 4; color: Theme.line }

                // Label above the bar: three options are too wide to share a row with the label in a 300px panel.
                Text { Layout.fillWidth: true; Layout.topMargin: 8; text: qsTr("回線切れ時"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                ChoiceBar {  // a slide has no name card or image: it holds the last picture or goes black
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    Accessible.name: qsTr("回線切れ時")
                    options: one.isShare ? [qsTr("静止"), qsTr("黒")] : [qsTr("静止"), qsTr("名前カード"), qsTr("画像")]
                    current: one.isShare ? (one.freezeOnLoss ? 0 : 1) : one.lossPolicy
                    onPicked: (index) => { if (one.isShare) app.setFreezeOnLoss(one.index, index === 0); else app.setLossPolicy(one.index, index) }
                }
                // The sharer's pointer over the slide, as in the slide role.
                ShareCursorChoice {
                    visible: one.isShare
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    textSize: 13
                }
                // The stand-in image: what was chosen, whether it can be shown, and where to change it.
                RowLayout {
                    visible: !one.isShare && one.lossPolicy === 2
                    Layout.fillWidth: true
                    Layout.topMargin: 8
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
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: one.lossImageLine; color: one.lossImageProblem ? Theme.stop : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
                    }
                }
                RowLayout {
                    visible: !one.isShare && one.lossPolicy === 2
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    spacing: 8
                    PlainButton {
                        Layout.fillWidth: true
                        text: qsTr("画像を選ぶ…")
                        enabled: !app.locked
                        onClicked: app.chooseLossImage(one.index)
                    }
                    PlainButton {
                        Layout.fillWidth: true
                        text: qsTr("外す")
                        enabled: !app.locked && one.lossImageSet
                        onClicked: app.removeLossImage(one.index)
                    }
                }
            }
        }
    }
}
