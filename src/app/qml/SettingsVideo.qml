import QtQuick
import QtQuick.Layouts
import Backhaul

// Video output: which slot each connected monitor shows full screen.
ColumnLayout {
    id: root
    signal identifyRequested()
    spacing: 0
    readonly property int tableWidth: Math.min(width, 860)

    Text { text: qsTr("映像出力"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }

    // The venue's frame rate. The monitors are compared with it; their rate is changed in
    // the Windows settings, never from here.
    readonly property var venueRates: ["", "59.94", "60.00", "50"]
    readonly property string venueHz: venueRates[Math.max(0, Math.min(3, app.venueRate))]
    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.tableWidth
        spacing: 6
        Text { text: qsTr("会場の方式"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("会場の機材（スイッチャー・スケーラー）の方式を選ぶと、出力に使うモニターの周期（リフレッシュレート）が合っているかを確かめます。周期はWindowsの画面設定で変えます。このアプリからは変えません。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 8
            spacing: 16
            ChoiceBar {
                Accessible.name: qsTr("会場の方式")
                options: [qsTr("指定しない"), "59.94Hz", "60.00Hz", "50Hz"]
                current: app.venueRate
                enabled: !app.locked
                onPicked: (index) => app.venueRate = index
            }
            Item { Layout.fillWidth: true }
            PlainButton {
                text: qsTr("Windowsの画面設定を開く")
                textSize: 13
                implicitHeight: 40
                color: Theme.control
                enabled: app.canOpenDisplaySettings
                onClicked: app.openDisplaySettings()
            }
        }
        Text {
            visible: app.venueRate > 0
            Layout.fillWidth: true
            Layout.topMargin: 4
            wrapMode: Text.WordWrap
            text: qsTr("変え方：スタート → 設定 → システム → ディスプレイ → 詳細表示 → 「リフレッシュ レートの選択」で %1Hz を選ぶ").arg(root.venueHz)
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Text {
            visible: app.venueRate > 0 && app.roughRates
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("周期を正確に読めないモニターがあります（おおよその値で比べています）。Windowsの画面設定で確かめてください。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Rectangle {
            visible: app.venueRate > 0 && app.offRateNames.length > 0
            Layout.fillWidth: true
            Layout.topMargin: 6
            implicitHeight: offRateLine.implicitHeight + 20
            radius: 2
            color: Theme.highContrast ? Theme.bg : Qt.tint(Theme.panel, Qt.rgba(1, 0.78, 0.24, 0.08))
            border.width: Theme.highContrast ? 1 : 0
            border.color: Theme.muted
            RowLayout {
                id: offRateLine
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 14
                Text {
                    Layout.alignment: Qt.AlignTop
                    text: qsTr("会場と違うモニターが%1台あります").arg(app.offRateNames.length)
                    color: Theme.muted; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: {
                        const parts = []
                        for (let i = 0; i < app.offRateNames.length; ++i)
                            parts.push(qsTr("%1 は %2Hz").arg(app.offRateNames[i]).arg(app.offRateHz[i]))
                        return qsTr("%1 です。会場の機材でコマ落ち・止まりが出ることがあります。").arg(parts.join(qsTr("、")))
                    }
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
        }
    }

    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.tableWidth; Layout.topMargin: 22; Layout.bottomMargin: 22; implicitHeight: 1; color: Theme.line }

    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.tableWidth
        Layout.bottomMargin: 14
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6
            Text { text: qsTr("モニターと枠"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("つながっているモニターごとに、全画面で出す枠を選びます。選んでいないモニターは黒を出します。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
        PlainButton {
            Layout.alignment: Qt.AlignBottom
            text: qsTr("各モニターに番号を出す")
            textSize: 13
            implicitHeight: 40
            color: Theme.control
            enabled: !app.demo
            onClicked: root.identifyRequested()
        }
        PlainButton {
            Layout.alignment: Qt.AlignBottom
            text: app.testPicture ? qsTr("カラーバーを止める") : qsTr("カラーバーを出す")
            strong: app.testPicture
            textSize: 13
            implicitHeight: 40
            color: app.testPicture ? Theme.ink : Theme.control
            onClicked: app.testPicture = !app.testPicture
        }
    }

    Text {
        visible: displayRows.count === 0
        text: qsTr("モニターが見つかりません")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
    }

    Repeater {
        id: displayRows
        model: app.displays
        delegate: RowLayout {
            id: line
            required property int index
            required property int number
            required property string title
            required property string mode
            required property bool isOperator
            required property int slot
            required property string slotText
            required property string rateState
            required property bool rateRough
            Layout.fillWidth: true
            Layout.maximumWidth: root.tableWidth
            Layout.bottomMargin: 10
            spacing: 16
            z: choice.open ? 100 : 0

            Text {
                Layout.preferredWidth: 32
                text: line.number
                color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(20); font.bold: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 140
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: line.title
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
                // The mark goes under the mode when there is no room beside it.
                Flow {
                    id: modeLine
                    Layout.fillWidth: true
                    spacing: 12
                    Text { text: line.mode; color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(12) }
                    // Against the venue's rate; nothing for the operator's monitor or when no rate is chosen.
                    Text {
                        width: Math.min(implicitWidth, modeLine.width)
                        wrapMode: Text.WordWrap
                        visible: line.rateState.length > 0
                        text: line.rateState === "same" ? (line.rateRough ? qsTr("● 会場と同じ（おおよその値）") : qsTr("● 会場と同じ"))
                              : line.rateState === "differs" ? qsTr("▲ 会場は%1Hz").arg(root.venueHz)
                              : line.rateState === "unknown" ? qsTr("周期を確かめられません")
                              : qsTr("出力に使っていないため確かめません")
                        color: line.rateState === "same" ? Theme.ok : line.rateState === "differs" ? Theme.muted : Theme.mute
                        font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: line.rateState === "same" || line.rateState === "differs"
                    }
                }
            }
            Item {
                Layout.preferredWidth: 320
                Layout.minimumWidth: 200
                implicitHeight: 40
                // The operator's own monitor is never an output.
                Rectangle {
                    anchors.fill: parent
                    visible: line.isOperator
                    color: "transparent"
                    Canvas {
                        anchors.fill: parent
                        onWidthChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = Theme.line
                            ctx.lineWidth = 1
                            ctx.setLineDash([4, 3])
                            ctx.strokeRect(0.5, 0.5, width - 1, height - 1)
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        x: 12
                        width: parent.width - 24
                        elide: Text.ElideRight
                        text: line.slotText
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                    }
                }
                Dropdown {
                    id: choice
                    anchors.fill: parent
                    visible: !line.isOperator
                    name: line.title
                    options: app.outputChoices
                    current: line.slot + 1
                    dimmed: line.slot < 0
                    onPicked: (index) => app.setDisplayChoice(line.index, index)
                }
            }
            // Wide enough for the longest of its words at the chosen text size (a fixed width ran into the choice at "xlarge").
            TextMetrics { id: assigned; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true; text: qsTr("割り当て済み") }
            TextMetrics { id: outputting; font: assigned.font; text: qsTr("出力中") }
            Text {
                Layout.preferredWidth: Math.max(72, Math.ceil(Math.max(assigned.advanceWidth, outputting.advanceWidth)) + 4)
                horizontalAlignment: Text.AlignRight
                text: line.isOperator ? "—" : (line.slot >= 0 ? (app.demo ? qsTr("割り当て済み") : qsTr("出力中")) : qsTr("黒"))
                color: line.slot >= 0 && !line.isOperator && !app.demo ? Theme.ok : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
            }
        }
    }

    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.tableWidth; Layout.topMargin: 18; Layout.bottomMargin: 22; implicitHeight: 1; color: Theme.line }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: 420
        spacing: 10
        z: gridChoice.open ? 100 : 0
        Text { text: qsTr("2×2まとめの出力先"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("操作画面で「2×2まとめ」にしたとき、4人を1枚にまとめて出すモニターです。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        Dropdown {
            id: gridChoice
            Layout.preferredWidth: 320
            name: qsTr("2×2まとめの出力先")
            options: app.gridChoices
            current: app.gridChoice
            dimmed: app.gridChoice === 0
            onPicked: (index) => app.setGridChoice(index)
        }
        // Room for the open list above.
        Item { implicitHeight: 200 }
    }
}
