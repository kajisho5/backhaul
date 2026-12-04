import QtQuick
import QtQuick.Layouts
import Backhaul

// Audio output: the device first, then the patch sheet of the desk (which slot goes out on
// which channel), then the protection of the outputs and where recordings go.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: 1140
    readonly property int nameWidth: Math.round(190 * Math.min(Theme.textScale, 1.25))
    readonly property int gainWidth: Math.round(72 * Math.min(Theme.textScale, 1.3))
    readonly property int delayWidth: Math.round(64 * Math.min(Theme.textScale, 1.3))
    readonly property int gap: 8
    readonly property int deviceWidth: Math.round(280 * Math.min(Theme.textScale, 1.2))
    // The rate the device itself runs at (inside, everything is 48 kHz), while it runs.
    readonly property bool rateKnown: app.audioOk && app.audioSampleRate > 0
    readonly property string rateLabel: (app.audioSampleRate / 1000) + "kHz"
    readonly property bool converted: rateKnown && app.audioSampleRate !== 48000
    // A spare is chosen but not plugged in: the show goes on, but not past a lost main device.
    readonly property bool spareMissing: app.spareDeviceName.length > 0 && !audio.spareThere && !audio.onSpare

    // The title, and what needs a hand.
    Flow {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 20
        Text { id: pageTitle; text: qsTr("音声出力"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true }
        Text {
            visible: audio.problem.length > 0 || root.spareMissing
            height: pageTitle.height
            verticalAlignment: Text.AlignVCenter
            text: audio.problem.length > 0 ? "■ " + qsTr("音声の機器に問題があります") : "▲ " + qsTr("予備の機器が見つかりません")
            color: audio.problem.length > 0 ? Theme.stop : Theme.warn
            font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
        }
    }

    // The device: the method, the main device, its state, and the spare under it.
    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 22
        spacing: 0
        z: 50

        Flow {
            id: deviceLine
            Layout.fillWidth: true
            spacing: 20
            z: deviceChoice.open ? 100 : 0
            ColumnLayout {
                id: methodColumn
                spacing: 6
                Text { text: qsTr("方式"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Segmented {
                    visible: audio.asioAvailable
                    implicitHeight: 40
                    Accessible.name: qsTr("方式")
                    firstText: "ASIO"
                    secondText: "WASAPI"
                    first: app.audioAsio
                    onChosen: (first) => audio.setAsio(first)
                }
                Text {
                    visible: !audio.asioAvailable
                    Layout.preferredHeight: 40
                    verticalAlignment: Text.AlignVCenter
                    text: "WASAPI"
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
            }
            LabeledInput {
                visible: !audio.available
                width: root.deviceWidth
                label: qsTr("機器")
                value: app.audioDeviceName
                placeholder: qsTr("未選択")
                readOnly: true
            }
            ColumnLayout {
                visible: audio.available
                width: root.deviceWidth
                spacing: 6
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
            // How it runs, and whether it does.
            Item {
                width: stateRow.implicitWidth
                height: methodColumn.height
                Row {
                    id: stateRow
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 11
                    spacing: 14
                    Text {
                        text: qsTr("%1　出力 %2ch")
                                .arg(!root.rateKnown ? "—"
                                     : !root.converted ? root.rateLabel
                                     : app.audioAsio ? qsTr("%1（変換あり）").arg(root.rateLabel)
                                     : qsTr("%1（Windowsが変換）").arg(root.rateLabel))
                                .arg(app.audioChannels)
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                    Text {
                        text: app.audioOk ? qsTr("正常") : qsTr("停止中")
                        color: Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                }
            }
            Item {
                visible: audio.available
                width: findAgain.width
                height: methodColumn.height
                PlainButton {
                    id: findAgain
                    anchors.bottom: parent.bottom
                    text: qsTr("探し直す")
                    textSize: 13
                    implicitHeight: 40
                    onClicked: audio.refreshDevices()
                }
            }
        }

        // The spare output device: takes over by itself when the main one stays away.
        Flow {
            Layout.fillWidth: true
            Layout.topMargin: 14
            leftPadding: methodColumn.width + deviceLine.spacing
            spacing: 20
            z: spareChoice.open ? 100 : 0
            // Without a sound output on this system the saved name is only shown.
            LabeledInput {
                visible: !audio.available
                width: root.deviceWidth
                label: qsTr("予備の機器")
                value: app.spareDeviceName
                placeholder: qsTr("なし")
                readOnly: true
            }
            ColumnLayout {
                visible: audio.available
                width: root.deviceWidth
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
                    border.color: activeFocus || open ? Theme.ink : root.spareMissing ? Theme.warn : Theme.line
                    onPicked: (index) => audio.chooseSpare(index)
                }
            }
            Column {
                visible: root.spareMissing
                width: Math.min(Math.max(spareWarn.implicitWidth, spareWhy.implicitWidth), parent.width - parent.leftPadding)
                topPadding: Theme.px(12) + 6
                spacing: 2
                Text {
                    id: spareWarn
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: "▲ " + qsTr("「%1」がつながっていません").arg(app.spareDeviceName)
                    color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
                Text {
                    id: spareWhy
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: qsTr("このままだと、主の機器が抜けたときに音が止まります")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 10
            leftPadding: methodColumn.width + deviceLine.spacing
            wrapMode: Text.WordWrap
            lineHeight: 1.2
            text: qsTr("主の機器が3秒戻らないとき、予備へ自動で切り替えます。主の機器が戻っても、「元の機器に戻す」を押すまで予備のままです。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 2
            leftPadding: methodColumn.width + deviceLine.spacing
            wrapMode: Text.WordWrap
            lineHeight: 1.2
            text: audio.problem.length > 0 ? "■ " + audio.problem
                    : !audio.asioAvailable ? qsTr("このプログラムにはASIOが入っていません。Windowsの音声（WASAPI）で出します。")
                    : app.audioAsio ? (root.rateKnown && !root.converted
                                       ? qsTr("ASIOは機器の今の周波数のまま動かします。機器が48kHzなので変換はしません。")
                                       : qsTr("ASIOは機器の今の周波数のまま動かし、アプリの中の48kHzとの間を変換します（遅れは1ミリ秒未満）。周波数は機器の設定で変えます。"))
                    : root.converted ? qsTr("Windowsの音声（WASAPI）で出します。機器が%1で動いているため、48kHzからの変換はWindowsが行います。").arg(root.rateLabel)
                    : root.rateKnown ? qsTr("Windowsの音声（WASAPI）で出します。機器が48kHzなので変換はしません。")
                    : qsTr("Windowsの音声（WASAPI）で出します。機器側の周波数へはWindowsが変換します。")
            color: audio.problem.length > 0 ? Theme.stop : Theme.mute
            font.family: app.sansFamily; font.pixelSize: Theme.px(audio.problem.length > 0 ? 13 : 12); font.bold: audio.problem.length > 0
        }
        Rectangle { Layout.fillWidth: true; Layout.topMargin: 22; implicitHeight: 1; color: Theme.line }
    }

    // The patch sheet.
    Flow {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 24
        spacing: 16
        Text { id: sheetTitle; text: qsTr("割り当て表"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Text {
            height: sheetTitle.height
            verticalAlignment: Text.AlignVCenter
            text: qsTr("マスを押すと、その枠の音がそのchから出ます")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
    }

    // Column heads
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 16
        Layout.bottomMargin: 8
        spacing: root.gap
        Text { Layout.preferredWidth: root.nameWidth; text: qsTr("枠"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Repeater {
            model: app.audioChannels
            delegate: Text {
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.maximumWidth: 86
                horizontalAlignment: Text.AlignHCenter
                text: "ch " + (index + 1)
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
            }
        }
        Text { Layout.preferredWidth: root.gainWidth; horizontalAlignment: Text.AlignRight; text: qsTr("音量"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { Layout.preferredWidth: root.delayWidth; horizontalAlignment: Text.AlignRight; text: qsTr("遅延"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    }

    // Names of the output channels (kept with the device: a Dante card or a mixer's USB has its own).
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: root.gap
        Text { Layout.preferredWidth: root.nameWidth; text: qsTr("chの名前"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Repeater {
            model: app.audioChannels
            delegate: Rectangle {
                id: nameBox
                required property int index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.maximumWidth: 86
                implicitHeight: Math.max(32, nameInput.implicitHeight + 12)
                radius: 3
                color: "transparent"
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
                    font.pixelSize: Theme.px(12)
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
                    color: Theme.dim
                    font: nameInput.font
                }
            }
        }
        Item { Layout.preferredWidth: root.gainWidth + root.delayWidth + root.gap }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 10; Layout.bottomMargin: 6; implicitHeight: 1; color: Theme.line }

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
            Layout.maximumWidth: root.pageWidth
            Layout.topMargin: 6
            Layout.bottomMargin: 6
            spacing: root.gap

            RowLayout {
                Layout.fillWidth: false
                Layout.preferredWidth: root.nameWidth
                Layout.maximumWidth: root.nameWidth
                spacing: 12
                Rectangle {
                    implicitWidth: Math.round(26 * Math.max(1, Theme.textScale * 0.9))
                    implicitHeight: implicitWidth
                    radius: implicitWidth / 2
                    color: "transparent"
                    border.width: 2
                    border.color: Theme.ink
                    Text {
                        anchors.centerIn: parent
                        text: line.number
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                    }
                }
                Text {
                    Layout.fillWidth: true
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
                    Layout.maximumWidth: 86
                    implicitHeight: 44
                    radius: 3
                    color: on ? Theme.ink : Theme.field
                    border.width: activeFocus ? 2 : 1
                    border.color: activeFocus ? (on ? Theme.mute : Theme.ink) : (on ? Theme.ink : Theme.line)
                    activeFocusOnTab: true
                    Accessible.role: Accessible.CheckBox
                    Accessible.name: qsTr("枠") + line.number + qsTr("をch ") + (index + 1) + (app.channelNames[index] ? " " + app.channelNames[index] : "") + qsTr("へ")
                    Accessible.checkable: true
                    Accessible.checked: on
                    Keys.onReturnPressed: app.toggleRoute(line.index, index + 1)
                    Keys.onSpacePressed: app.toggleRoute(line.index, index + 1)
                    Text {
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width - 4)
                        elide: Text.ElideRight
                        visible: cell.on
                        text: qsTr("出力")
                        color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                    }
                    MouseArea { anchors.fill: parent; onClicked: app.toggleRoute(line.index, cell.index + 1) }
                }
            }
            Row {
                Layout.preferredWidth: root.gainWidth
                layoutDirection: Qt.RightToLeft
                spacing: 4
                Text { anchors.baseline: gainText.baseline; text: "dB"; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
                Text { id: gainText; text: (line.gainDb > 0 ? "+" : line.gainDb < 0 ? "−" : "") + Math.abs(line.gainDb).toFixed(1); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
            }
            Row {
                Layout.preferredWidth: root.delayWidth
                layoutDirection: Qt.RightToLeft
                spacing: 4
                Text { anchors.baseline: delayText.baseline; text: "ms"; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11) }
                Text { id: delayText; text: line.delayMs; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
            }
            Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
        }
    }

    // The all-mix: everyone added together, also on one channel (or none), chosen in the same sheet.
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 6; implicitHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 10
        spacing: root.gap
        Accessible.role: Accessible.Grouping
        Accessible.name: qsTr("全員ミックスの出し先")
        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: root.nameWidth
            Layout.maximumWidth: root.nameWidth
            spacing: 2
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("全員ミックス"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: app.allMixChannel === 0 ? qsTr("出さない") : "ch " + app.allMixChannel
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
        Repeater {
            model: app.audioChannels
            delegate: Item {
                id: mixCell
                required property int index
                readonly property bool on: app.allMixChannel === index + 1
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.maximumWidth: 86
                implicitHeight: 36
                activeFocusOnTab: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: qsTr("全員ミックスをch %1へ").arg(index + 1)
                Accessible.checkable: true
                Accessible.checked: on
                Keys.onReturnPressed: app.allMixChannel = index + 1
                Keys.onSpacePressed: app.allMixChannel = index + 1
                Rectangle {
                    anchors.centerIn: parent
                    width: 18; height: 18; radius: 9
                    color: "transparent"
                    border.width: mixCell.activeFocus || mixCell.on ? 2 : 1.5
                    border.color: mixCell.on || mixCell.activeFocus ? Theme.ink : Theme.ring
                    Rectangle { visible: mixCell.on; anchors.centerIn: parent; width: 8; height: 8; radius: 4; color: Theme.ink }
                }
                MouseArea { anchors.fill: parent; onClicked: app.allMixChannel = mixCell.index + 1 }
            }
        }
        Item {
            Layout.preferredWidth: root.gainWidth + root.delayWidth + root.gap
            implicitHeight: noMix.height
            PlainButton {
                id: noMix
                x: 8
                text: qsTr("出さない")
                strong: app.allMixChannel === 0
                textSize: 13
                implicitHeight: 32
                Accessible.name: qsTr("全員ミックスを出さない")
                onClicked: app.allMixChannel = 0
            }
        }
        Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: 900
        Layout.topMargin: 14
        wrapMode: Text.WordWrap
        lineHeight: 1.2
        text: qsTr("同じchに複数の枠を入れると、まとめて出ます。chの名前と割り当ては、出力の機器ごとに覚えます。別の機器に切り替えると、その機器の分に変わります（初めての機器は、名前なし、割り当てはそのままです）。全員ミックスは、各枠の音とは別に全員を足した音を、選んだchにも出します。音量と音止めを掛けた後の音を足し、出力の保護もかかります。標準では出しません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
    Text {
        visible: app.allMixWarning.length > 0
        Layout.fillWidth: true
        Layout.maximumWidth: 900
        Layout.topMargin: 6
        wrapMode: Text.WordWrap
        text: "▲ " + app.allMixWarning
        color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
    }

    // The protection of the outputs, and where the recordings of single slots go.
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 28; implicitHeight: 1; color: Theme.line }
    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 20
        columns: root.width >= 820 ? 2 : 1
        columnSpacing: 48
        rowSpacing: 28
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 10
            RowLayout {
                spacing: 16
                Text { text: qsTr("出力の保護"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
                Segmented {
                    Accessible.name: qsTr("出力の保護")
                    firstText: qsTr("入")
                    secondText: qsTr("切")
                    first: app.limitOutputs
                    onChosen: (first) => app.limitOutputs = first
                }
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                lineHeight: 1.2
                text: qsTr("どのchも −1 dB（音の最大の手前）を超えないよう、超えそうな瞬間だけ音量を下げます。音は遅れません。働いたchは、音声の役割の画面でメーターが赤くなります。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                Text { text: qsTr("録音の保存先"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideLeft
                    text: app.recordFolder.length > 0 ? app.recordFolder : qsTr("選ばれていません")
                    color: app.recordFolder.length > 0 ? Theme.ink : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                PlainButton {
                    text: qsTr("フォルダを選ぶ")
                    textSize: 13
                    implicitHeight: 32
                    enabled: audio.canPickRecordFolder && !audio.recordOn.some(on => on === true)
                    onClicked: audio.chooseRecordFolder()
                }
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                lineHeight: 1.2
                text: qsTr("枠の詳細で「録音」を入にすると、その枠に届いた声を、音量と遅延と音止めを掛ける前のまま、ここへWAV（48kHz　16ビット　モノラル）で書きます。標準では切です。保存先の空きがなくなると、その枠の録音だけを止めて知らせます。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
    }
}
