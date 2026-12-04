import QtQuick
import QtQuick.Layouts
import Backhaul

// Video output: drawn as the wiring from what goes out, through each monitor, to the
// venue's equipment. The venue's frame rate sits at the far end; a monitor whose rate is
// not the venue's has its stretch of line dotted, and how to change it is written under it.
ColumnLayout {
    id: root
    signal identifyRequested()
    spacing: 0
    readonly property int pageWidth: 1100
    readonly property int pickWidth: Math.round(250 * Math.min(Theme.textScale, 1.1))
    readonly property int monitorWidth: Math.round(230 * Math.min(Theme.textScale, 1.1))
    readonly property int farWidth: Math.round(150 * Math.min(Theme.textScale, 1.2))
    readonly property int gap: 14

    // The venue's frame rate. The monitors are compared with it; their rate is changed in
    // the Windows settings, never from here.
    readonly property var venueRates: ["", "59.94", "60.00", "50"]
    readonly property string venueHz: venueRates[Math.max(0, Math.min(3, app.venueRate))]
    readonly property int offCount: app.venueRate > 0 ? app.offRateNames.length : 0

    // The title, what is wrong when something is, and the tools for finding the monitors.
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 20
        Flow {
            Layout.fillWidth: true
            spacing: 20
            Text { id: pageTitle; text: qsTr("映像出力"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true }
            Text {
                visible: root.offCount > 0
                height: pageTitle.height
                verticalAlignment: Text.AlignVCenter
                text: "▲ " + qsTr("周期が違うモニター %1").arg(root.offCount)
                color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
            }
        }
        PlainButton {
            Layout.alignment: Qt.AlignTop
            text: qsTr("各モニターに番号を出す")
            textSize: 13
            implicitHeight: 32
            enabled: !app.demo
            onClicked: root.identifyRequested()
        }
        PlainButton {
            Layout.alignment: Qt.AlignTop
            text: app.testPicture ? qsTr("カラーバーを止める") : qsTr("カラーバーを出す")
            strong: app.testPicture
            textSize: 13
            implicitHeight: 32
            onClicked: app.testPicture = !app.testPicture
        }
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 8
        wrapMode: Text.WordWrap
        text: qsTr("つながっているモニターごとに、全画面で出す枠を選びます。選んでいないモニターは黒を出します。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // The venue's way of running.
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 28
        spacing: 16
        Text {
            Layout.preferredWidth: root.pickWidth
            Layout.maximumWidth: root.pickWidth
            wrapMode: Text.WordWrap
            text: qsTr("会場の方式")
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
        }
        ChoiceBar {
            Accessible.name: qsTr("会場の方式")
            options: [qsTr("指定しない"), "59.94Hz", "60.00Hz", "50Hz"]
            current: app.venueRate
            enabled: !app.locked
            onPicked: (index) => app.venueRate = index
        }
        Item { Layout.fillWidth: true }
    }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: 640
        Layout.topMargin: 10
        Layout.leftMargin: root.width >= 760 ? root.pickWidth + 16 : 0
        spacing: 6
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            lineHeight: 1.2
            text: qsTr("会場の機材（スイッチャーやスケーラー）の方式を選ぶと、出力に使うモニターの周期（リフレッシュレート）が合っているかを確かめます。周期はWindowsの画面設定で変えます。このアプリからは変えません。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Text {
            visible: app.venueRate > 0 && app.roughRates
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            lineHeight: 1.2
            text: qsTr("周期を正確に読めないモニターがあります（おおよその値で比べています）。Windowsの画面設定で確かめてください。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
    }

    // The column heads of the wiring.
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 24
        Layout.bottomMargin: 10
        spacing: root.gap
        Text { Layout.preferredWidth: root.pickWidth; text: qsTr("出す物"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Item { Layout.fillWidth: true }
        Text { Layout.preferredWidth: root.monitorWidth; Layout.maximumWidth: root.monitorWidth; text: qsTr("モニター"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Item { Layout.fillWidth: true }
        Item { Layout.preferredWidth: 10 }
        Flow {
            Layout.preferredWidth: root.farWidth
            Layout.maximumWidth: root.farWidth
            spacing: 10
            Text { text: qsTr("会場の機材"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text { visible: app.venueRate > 0; text: root.venueHz + "Hz"; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; implicitHeight: 1; color: Theme.line }

    Text {
        visible: displayRows.count === 0
        Layout.topMargin: 14
        text: qsTr("モニターが見つかりません")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
    }

    Repeater {
        id: displayRows
        model: app.displays
        delegate: ColumnLayout {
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
            readonly property bool out: !isOperator && slot >= 0
            readonly property bool differs: rateState === "differs"
            // The note on changing the rate goes once, under the last monitor that differs.
            readonly property bool lastDiffering: differs && app.venueRate > 0 && app.offRateNames.length > 0
                                                  && title === app.offRateNames[app.offRateNames.length - 1]
            // The stretch from the monitor to the venue: drawn for what is compared with the venue.
            readonly property string farLook: differs ? "warn" : rateState === "unknown" ? "idle"
                                              : (rateState === "same" || (rateState === "" && out)) ? "solid" : ""
            Layout.fillWidth: true
            Layout.maximumWidth: root.pageWidth
            spacing: 0
            z: choice.open ? 100 : 0
            Accessible.role: Accessible.Grouping
            Accessible.name: qsTr("モニター%1 %2").arg(number).arg(title)

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 12
                Layout.bottomMargin: line.lastDiffering ? 4 : 12
                spacing: root.gap

                // What goes out. The operator's own monitor is never an output.
                Item {
                    Layout.preferredWidth: root.pickWidth
                    Layout.minimumWidth: root.pickWidth
                    implicitHeight: choice.height
                    Canvas {
                        visible: line.isOperator
                        anchors.fill: parent
                        property color stroke: Theme.line
                        onStrokeChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            ctx.strokeStyle = stroke
                            ctx.lineWidth = 1
                            ctx.setLineDash([3, 2])
                            ctx.strokeRect(0.5, 0.5, width - 1, height - 1)
                        }
                    }
                    Text {
                        visible: line.isOperator
                        anchors.verticalCenter: parent.verticalCenter
                        x: 12
                        width: parent.width - 24
                        elide: Text.ElideRight
                        text: line.slotText
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                    }
                    Dropdown {
                        id: choice
                        width: parent.width
                        visible: !line.isOperator
                        name: qsTr("モニター%1（%2）に出す物").arg(line.number).arg(line.title)
                        options: app.outputChoices
                        current: line.slot + 1
                        dimmed: line.slot < 0
                        onPicked: (index) => app.setDisplayChoice(line.index, index)
                    }
                }
                // The line from what goes out to the monitor.
                Item {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    implicitHeight: choice.height
                    StageLine {
                        visible: !line.isOperator
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        look: line.out ? "solid" : "idle"
                    }
                    Text {
                        visible: !line.isOperator && implicitWidth <= parent.width
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.verticalCenter
                        anchors.topMargin: 6
                        text: line.out ? (app.demo ? qsTr("割り当て済み") : qsTr("出力中")) : qsTr("黒")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
                    }
                }
                // The monitor.
                RowLayout {
                    Layout.preferredWidth: root.monitorWidth
                    Layout.minimumWidth: root.monitorWidth
                    Layout.maximumWidth: root.monitorWidth
                    spacing: 12
                    Rectangle {
                        implicitWidth: Math.round(30 * Math.max(1, Theme.textScale * 0.9))
                        implicitHeight: implicitWidth
                        radius: 3
                        color: "transparent"
                        border.width: 2
                        border.color: line.out ? Theme.ink : Theme.ring
                        Text {
                            anchors.centerIn: parent
                            text: line.number
                            color: line.out ? Theme.ink : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: line.title
                            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
                        }
                        Text {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: line.mode
                            color: line.differs ? Theme.warn : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: line.differs
                        }
                    }
                }
                // The line from the monitor to the venue's equipment.
                Item {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 30
                    implicitHeight: choice.height
                    StageLine {
                        visible: line.farLook.length > 0
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.rightMargin: -root.gap - 10
                        anchors.verticalCenter: parent.verticalCenter
                        look: line.farLook
                        head: true
                    }
                    Text {
                        id: venueSays
                        // Under the line when it fits there, otherwise at the venue's end.
                        readonly property bool fits: implicitWidth <= parent.width + 20
                        visible: line.differs && fits
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.verticalCenter
                        anchors.topMargin: 8
                        text: "▲ " + qsTr("会場は%1Hz").arg(root.venueHz)
                        color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                    }
                }
                Item { Layout.preferredWidth: 10 }
                // What the venue's end says.
                Text {
                    Layout.preferredWidth: root.farWidth
                    Layout.minimumWidth: root.farWidth
                    wrapMode: Text.WordWrap
                    text: line.isOperator ? qsTr("会場へは出しません")
                          : line.differs && !venueSays.fits ? venueSays.text
                          : line.rateState === "same" ? (line.rateRough ? qsTr("会場と同じ（おおよその値）") : qsTr("会場と同じ"))
                          : line.rateState === "unknown" ? qsTr("周期を確かめられません")
                          : line.rateState === "unused" ? qsTr("出力に使っていないため確かめません")
                          : ""
                    color: line.differs ? Theme.warn : Theme.mute; font.family: app.sansFamily; font.bold: line.differs
                    font.pixelSize: Theme.px(line.rateState === "unused" || line.rateState === "unknown" || line.differs ? 12 : 13)
                }
            }

            // Under the last monitor that differs: what it means, how to change it, and the
            // Windows settings (shown only while a monitor differs).
            GridLayout {
                visible: line.lastDiffering
                Layout.fillWidth: true
                Layout.leftMargin: root.width >= 760 ? root.pickWidth + root.gap : 0
                Layout.bottomMargin: 16
                columns: width >= 480 + openSettings.implicitWidth ? 2 : 1
                columnSpacing: 20
                rowSpacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        lineHeight: 1.2
                        textFormat: Text.StyledText
                        text: "<b><font color=\"" + Theme.warn + "\">" + qsTr("会場と違うモニターが%1台あります").arg(app.offRateNames.length) + "</font></b>　"
                              + root.escaped(root.offRateWords())
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        lineHeight: 1.2
                        text: qsTr("変え方：スタート → 設定 → システム → ディスプレイ → 詳細表示 → 「リフレッシュ レートの選択」で %1Hz を選ぶ").arg(root.venueHz)
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                }
                PlainButton {
                    id: openSettings
                    Layout.alignment: Qt.AlignVCenter
                    Layout.rightMargin: 16
                    text: qsTr("Windowsの画面設定を開く")
                    textSize: 13
                    implicitHeight: 32
                    enabled: app.canOpenDisplaySettings
                    onClicked: app.openDisplaySettings()
                }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }
        }
    }

    // The monitor that takes the 2×2 grid.
    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 20
        columns: root.width >= 760 ? 3 : 1
        columnSpacing: root.gap
        rowSpacing: 10
        z: gridChoice.open ? 100 : 0
        Text {
            Layout.preferredWidth: root.pickWidth
            Layout.maximumWidth: root.pickWidth
            wrapMode: Text.WordWrap
            text: qsTr("2×2まとめの出力先")
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
        }
        Dropdown {
            id: gridChoice
            Layout.preferredWidth: root.pickWidth
            name: qsTr("2×2まとめの出力先")
            options: app.gridChoices
            current: app.gridChoice
            dimmed: app.gridChoice === 0
            onPicked: (index) => app.setGridChoice(index)
        }
        Text {
            Layout.fillWidth: true
            Layout.leftMargin: root.width >= 760 ? 10 : 0
            wrapMode: Text.WordWrap
            text: qsTr("操作画面で「2×2まとめ」にしたとき、4人を1枚にまとめて出すモニターです。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
    }
    // Room for the open list above.
    Item { implicitHeight: 200 }

    // Monitor names go into styled text: their own "<" and "&" must stay letters.
    function escaped(text) {
        return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }
    // "HDMI 5 は 60Hz です。…" for every monitor that differs.
    function offRateWords() {
        const parts = []
        for (let i = 0; i < app.offRateNames.length; ++i)
            parts.push(qsTr("%1 は %2Hz").arg(app.offRateNames[i]).arg(app.offRateHz[i]))
        return qsTr("%1 です。会場の機材でコマ落ちや止まりが出ることがあります。").arg(parts.join(qsTr("、")))
    }
}
