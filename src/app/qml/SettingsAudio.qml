import QtQuick
import QtQuick.Layouts
import Backhaul

// Audio output: method, device, and which slot goes to which channel.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int nameWidth: 150
    readonly property int numberWidth: 76
    readonly property int gap: 8
    // The rate the device itself runs at (inside, everything is 48 kHz), while it runs.
    readonly property bool rateKnown: app.audioOk && app.audioSampleRate > 0
    readonly property string rateLabel: (app.audioSampleRate / 1000) + "kHz"
    readonly property bool converted: rateKnown && app.audioSampleRate !== 48000

    Text { text: qsTr("音声出力"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }

    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 28
        spacing: 24
        z: 50

        ColumnLayout {
            id: methodColumn
            spacing: 6
            Layout.alignment: Qt.AlignBottom
            Text { text: qsTr("方式"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Segmented {
                visible: audio.asioAvailable
                implicitHeight: 40
                firstText: "ASIO"
                secondText: "WASAPI"
                first: app.audioAsio
                onChosen: (first) => audio.setAsio(first)
            }
            Item {
                visible: !audio.asioAvailable
                implicitWidth: methodText.implicitWidth
                implicitHeight: 40
                Text {
                    id: methodText
                    anchors.verticalCenter: parent.verticalCenter
                    text: "WASAPI"
                    color: Theme.ink; font.family: app.monoFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
            }
        }
        LabeledInput {
            visible: !audio.available
            Layout.fillWidth: true
            Layout.minimumWidth: 160
            Layout.maximumWidth: 320
            Layout.alignment: Qt.AlignBottom
            label: qsTr("機器")
            value: app.audioDeviceName
            placeholder: qsTr("未選択")
            readOnly: true
        }
        ColumnLayout {
            visible: audio.available
            Layout.fillWidth: true
            Layout.minimumWidth: 160
            Layout.maximumWidth: 320
            Layout.alignment: Qt.AlignBottom
            spacing: 6
            z: deviceChoice.open ? 100 : 0
            Text { text: qsTr("機器"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Dropdown {
                id: deviceChoice
                Layout.fillWidth: true
                name: qsTr("音声の機器")
                options: audio.deviceNames
                current: audio.deviceIndex
                dimmed: audio.deviceIndex === 0
                onPicked: (index) => audio.chooseDevice(index)
            }
        }
        PlainButton {
            visible: audio.available
            Layout.alignment: Qt.AlignBottom
            text: qsTr("探し直す")
            textSize: 13
            implicitHeight: 40
            onClicked: audio.refreshDevices()
        }
        Row {
            Layout.alignment: Qt.AlignBottom
            Layout.bottomMargin: 11
            spacing: 12
            Text {
                text: qsTr("機器 %1・出力 %2ch")
                        .arg(!root.rateKnown ? "—"
                             : !root.converted ? root.rateLabel
                             : app.audioAsio ? qsTr("%1・変換あり").arg(root.rateLabel)
                             : qsTr("%1・Windowsが変換").arg(root.rateLabel))
                        .arg(app.audioChannels)
                color: Theme.ink; font.family: app.monoFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                text: app.audioOk ? qsTr("正常") : qsTr("停止中")
                color: app.audioOk ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
        }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    }


    // The spare output device: takes over by itself when the main one stays away.
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.topMargin: -20
        Layout.bottomMargin: 8
        spacing: 24
        z: spareChoice.open ? 100 : 0
        // Under the main device's field, not under the method.
        Item { implicitWidth: methodColumn.width; implicitHeight: 1 }
        // Without a sound output on this system the saved name is only shown.
        LabeledInput {
            visible: !audio.available
            Layout.fillWidth: true
            Layout.minimumWidth: 160
            Layout.maximumWidth: 320
            label: qsTr("予備の機器")
            value: app.spareDeviceName
            placeholder: qsTr("なし")
            readOnly: true
        }
        ColumnLayout {
            visible: audio.available
            Layout.fillWidth: true
            Layout.minimumWidth: 160
            Layout.maximumWidth: 320
            spacing: 6
            Text { text: qsTr("予備の機器"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Dropdown {
                id: spareChoice
                Layout.fillWidth: true
                name: qsTr("予備の音声機器")
                options: audio.spareNames
                current: audio.spareIndex
                dimmed: audio.spareIndex === 0
                enabled: app.audioDeviceName.length > 0
                opacity: enabled ? 1.0 : Theme.dimOpacity
                onPicked: (index) => audio.chooseSpare(index)
            }
        }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.leftMargin: methodColumn.width + 24
        Layout.bottomMargin: 36
        wrapMode: Text.WordWrap
        text: qsTr("主の機器が3秒戻らないとき、予備へ自動で切り替えます。主の機器が戻っても、「元の機器に戻す」を押すまで予備のままです。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    Text {
        Layout.fillWidth: true
        Layout.topMargin: -16
        Layout.bottomMargin: 20
        wrapMode: Text.WordWrap
        text: audio.problem.length > 0 ? audio.problem
                : !audio.asioAvailable ? qsTr("このプログラムにはASIOが入っていません。Windowsの音声（WASAPI）で出します。")
                : app.audioAsio ? (root.rateKnown && !root.converted
                                   ? qsTr("ASIOは機器の今の周波数のまま動かします。機器が48kHzなので変換はしません。")
                                   : qsTr("ASIOは機器の今の周波数のまま動かし、アプリの中の48kHzとの間を変換します（遅れは1ミリ秒未満）。周波数は機器の設定で変えます。"))
                : root.converted ? qsTr("Windowsの音声（WASAPI）で出します。機器が%1で動いているため、48kHzからの変換はWindowsが行います。").arg(root.rateLabel)
                : root.rateKnown ? qsTr("Windowsの音声（WASAPI）で出します。機器が48kHzなので変換はしません。")
                : qsTr("Windowsの音声（WASAPI）で出します。機器側の周波数へはWindowsが変換します。")
        color: audio.problem.length > 0 ? Theme.stop : Theme.mute
        font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // The protection of the outputs.
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 6
        spacing: 16
        Text { text: qsTr("出力の保護"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Segmented {
            Accessible.name: qsTr("出力の保護")
            firstText: qsTr("入")
            secondText: qsTr("切")
            first: app.limitOutputs
            onChosen: (first) => app.limitOutputs = first
        }
        Item { Layout.fillWidth: true }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.bottomMargin: 28
        wrapMode: Text.WordWrap
        text: qsTr("どのchも −1 dB（音の最大の手前）を超えないよう、超えそうな瞬間だけ音量を下げます。音は遅れません。働いたchは、音声の役割の画面でメーターが赤くなります。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // The all-mix: everyone added together, also on one more channel.
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 6
        spacing: 16
        z: allMixChoice.open ? 100 : 0
        Text { text: qsTr("全員ミックスの出し先"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Dropdown {
            id: allMixChoice
            Layout.preferredWidth: 160
            name: qsTr("全員ミックスの出し先")
            options: {
                const list = [qsTr("出さない")]
                for (let i = 1; i <= app.audioChannels; ++i) list.push("ch " + i)
                if (app.allMixChannel > app.audioChannels) list.push("ch " + app.allMixChannel)
                return list
            }
            current: app.allMixChannel
            dimmed: app.allMixChannel === 0
            onPicked: (index) => app.allMixChannel = index
        }
        Item { Layout.fillWidth: true }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.bottomMargin: app.allMixWarning.length > 0 ? 6 : 28
        wrapMode: Text.WordWrap
        text: qsTr("各枠の音とは別に、全員を足した音をこのchにも出します。音量と音止めを掛けた後の音を足し、出力の保護もかかります。標準では出しません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
    Text {
        visible: app.allMixWarning.length > 0
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.bottomMargin: 28
        wrapMode: Text.WordWrap
        text: app.allMixWarning
        color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
    }

    // Where the recordings of single slots go.
    Text { text: qsTr("録音の保存先"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true; Layout.bottomMargin: 6 }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.bottomMargin: 6
        spacing: 16
        Text {
            Layout.fillWidth: true
            elide: Text.ElideLeft
            text: app.recordFolder.length > 0 ? app.recordFolder : qsTr("選ばれていません")
            color: app.recordFolder.length > 0 ? Theme.ink : Theme.mute
            font.family: app.recordFolder.length > 0 ? app.monoFamily : app.sansFamily; font.pixelSize: Theme.px(13)
        }
        PlainButton {
            text: qsTr("フォルダを選ぶ")
            textSize: 13
            implicitHeight: 40
            enabled: audio.canPickRecordFolder && !audio.recordOn.some(on => on === true)
            onClicked: audio.chooseRecordFolder()
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: 860
        Layout.bottomMargin: 28
        wrapMode: Text.WordWrap
        text: qsTr("枠の詳細で「録音」を入にすると、その枠に届いた声を、音量・遅延・音止めを掛ける前のまま、ここへWAV（48kHz・16ビット・モノラル）で書きます。標準では切です。保存先の空きがなくなると、その枠の録音だけを止めて知らせます。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    Text { text: qsTr("割り当て表"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true; Layout.bottomMargin: 6 }
    Text {
        Layout.fillWidth: true
        Layout.bottomMargin: 16
        wrapMode: Text.WordWrap
        text: qsTr("マスを押すと、その枠の音がそのchから出ます。同じchに複数の枠を入れると、まとめて出ます。chの名前と割り当ては、出力の機器ごとに覚えます。別の機器に切り替えると、その機器の分に変わります（初めての機器は、名前なし・割り当てはそのままです）。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // Column headings
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 8
        spacing: root.gap
        Text { Layout.preferredWidth: root.nameWidth; text: qsTr("枠"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
        Repeater {
            model: app.audioChannels
            delegate: Text {
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                horizontalAlignment: Text.AlignHCenter
                text: "ch " + (index + 1)
                color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(12)
            }
        }
        Text { Layout.preferredWidth: root.numberWidth; horizontalAlignment: Text.AlignHCenter; text: qsTr("音量"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
        Text { Layout.preferredWidth: root.numberWidth; horizontalAlignment: Text.AlignHCenter; text: qsTr("遅延"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
    }

    // Names of the output channels (kept with the device: a Dante card or a mixer's USB has its own).
    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: 12
        spacing: root.gap
        Text { Layout.preferredWidth: root.nameWidth; text: qsTr("chの名前"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 11 }
        Repeater {
            model: app.audioChannels
            delegate: Rectangle {
                id: nameBox
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 32
                radius: 2
                color: "#0f1113"
                border.width: 1
                border.color: nameInput.activeFocus ? Theme.ink : Theme.line
                TextInput {
                    id: nameInput
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    verticalAlignment: TextInput.AlignVCenter
                    horizontalAlignment: TextInput.AlignHCenter
                    clip: true
                    selectByMouse: true
                    maximumLength: 16
                    color: Theme.ink
                    selectionColor: Theme.ink
                    selectedTextColor: Theme.bg
                    font.family: app.sansFamily
                    font.pixelSize: 12
                    text: app.channelNames[nameBox.index] === undefined ? "" : app.channelNames[nameBox.index]
                    Accessible.name: qsTr("chの名前") + " " + (nameBox.index + 1)
                    onTextEdited: app.setChannelName(nameBox.index + 1, text)
                    onEditingFinished: text = app.channelNames[nameBox.index]
                }
                Text {
                    anchors.fill: nameInput
                    verticalAlignment: Text.AlignVCenter
                    horizontalAlignment: Text.AlignHCenter
                    visible: nameInput.text.length === 0 && nameInput.preeditText.length === 0
                    text: qsTr("名前")
                    color: Theme.mute
                    font: nameInput.font
                }
            }
        }
        Item { Layout.preferredWidth: root.numberWidth * 2 + root.gap }
    }

    Repeater {
        model: app.slotList
        delegate: RowLayout {
            id: line
            required property int index
            required property string number
            required property string label
            required property int channels
            required property double gainDb
            required property int delayMs
            Layout.fillWidth: true
            Layout.bottomMargin: root.gap
            spacing: root.gap

            Row {
                Layout.preferredWidth: root.nameWidth
                spacing: 12
                Text { width: 14; text: line.number; color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(14) }
                Text {
                    width: root.nameWidth - 26
                    elide: Text.ElideRight
                    text: line.label
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
            }
            Repeater {
                model: app.audioChannels
                delegate: Rectangle {
                    id: cell
                    required property int index
                    readonly property bool on: (line.channels & (1 << index)) !== 0
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: 44
                    radius: 2
                    color: on ? Theme.ink : Theme.field
                    border.width: activeFocus ? 2 : 1
                    border.color: activeFocus ? Theme.ink : (on ? Theme.ink : Theme.line)
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("枠") + line.number + qsTr("をch ") + (index + 1) + (app.channelNames[index] ? " " + app.channelNames[index] : "") + qsTr("へ")
                    Accessible.checkable: true
                    Accessible.checked: on
                    Keys.onReturnPressed: app.toggleRoute(line.index, index + 1)
                    Keys.onSpacePressed: app.toggleRoute(line.index, index + 1)
                    Text {
                        anchors.centerIn: parent
                        visible: cell.on
                        text: qsTr("出力")
                        color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                    }
                    MouseArea { anchors.fill: parent; onClicked: app.toggleRoute(line.index, cell.index + 1) }
                }
            }
            Item {
                Layout.preferredWidth: root.numberWidth
                implicitHeight: 44
                Row {
                    anchors.centerIn: parent
                    spacing: 6
                    Text { id: gainText; text: (line.gainDb > 0 ? "+" : "") + line.gainDb.toFixed(1); color: Theme.ink; font.family: app.monoFamily; font.pixelSize: Theme.px(14) }
                    Text { anchors.baseline: gainText.baseline; text: "dB"; color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(11) }
                }
            }
            Item {
                Layout.preferredWidth: root.numberWidth
                implicitHeight: 44
                Row {
                    anchors.centerIn: parent
                    spacing: 6
                    Text { id: delayText; text: line.delayMs; color: Theme.ink; font.family: app.monoFamily; font.pixelSize: Theme.px(14) }
                    Text { anchors.baseline: delayText.baseline; text: "ms"; color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(11) }
                }
            }
        }
    }
}
