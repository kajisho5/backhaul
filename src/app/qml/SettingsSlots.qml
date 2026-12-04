import QtQuick
import QtQuick.Layouts
import Backhaul

// Slots: the cast list. One row per slot with the names it goes by and what it shows when
// the line drops; the name card of the chosen slot beside it.
ColumnLayout {
    id: root
    spacing: 0
    // While a row is being dragged: where it was and where it would land.
    property int dragFrom: -1
    property int dragTo: -1
    readonly property int pageWidth: 1160
    readonly property int cardWidth: 300
    // The card stands beside the table when there is room, otherwise below it.
    readonly property int tableNeed: 26 + gripWidth + ringWidth + 150 * Theme.textScale + 130 * Theme.textScale + choiceWidth + gap * 4
    readonly property bool cardBeside: Math.min(width, pageWidth) - cardWidth - 32 >= tableNeed
    readonly property int tableWidth: Math.min(width, pageWidth) - (cardBeside ? cardWidth + 32 : 0)
    // The columns of the table. The two names share what the choice of the drop leaves.
    readonly property int gripWidth: 24
    readonly property int ringWidth: Math.round(30 * Math.max(1, Theme.textScale * 0.9))
    readonly property int gap: 16
    readonly property int choiceWidth: Math.ceil(choiceMeasure.implicitWidth)
    // When the two names would get too little room, the choice of the drop goes under them.
    readonly property int fixedRoom: tableWidth - 26 - gripWidth - ringWidth - gap * 3
    readonly property bool stacked: fixedRoom - choiceWidth - gap < 300 * Theme.textScale
    readonly property int choiceIndent: 10 + gripWidth + gap + ringWidth + gap
    readonly property int nameRoom: Math.max(240, stacked ? fixedRoom : fixedRoom - choiceWidth - gap)
    readonly property int liveWidth: Math.min(200 * Theme.textScale, Math.round(nameRoom * 200 / 380))
    readonly property int zoomWidth: Math.min(180 * Theme.textScale, nameRoom - liveWidth)
    readonly property var selectedRow: app.selected >= 0 && app.selected < slotRows.count ? slotRows.itemAt(app.selected) : null
    ChoiceBar { id: choiceMeasure; visible: false; options: [qsTr("最後の映像で静止"), qsTr("名前カード"), qsTr("画像")] }

    Text { text: qsTr("枠"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true }

    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 24
        columns: root.cardBeside ? 2 : 1
        columnSpacing: 32
        rowSpacing: 28

        ColumnLayout {
            Layout.preferredWidth: root.tableWidth
            Layout.alignment: Qt.AlignTop
            spacing: 0

            // The column heads.
            Row {
                leftPadding: 10
                bottomPadding: 8
                spacing: root.gap
                Item { width: root.gripWidth; height: 1 }
                Text { width: root.ringWidth; text: qsTr("枠"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { width: root.liveWidth; elide: Text.ElideRight; text: qsTr("本番用の名前"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { width: root.zoomWidth; elide: Text.ElideRight; text: qsTr("Zoom上の名前"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { visible: !root.stacked; width: root.choiceWidth; elide: Text.ElideRight; text: qsTr("回線が切れたとき"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            }
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

            Repeater {
                id: slotRows
                model: app.slotList
                delegate: Rectangle {
                    id: item
                    required property int index
                    required property string number
                    required property string label
                    required property string zoomName
                    required property bool freezeOnLoss
                    required property int lossPolicy
                    required property bool isShare
                    readonly property bool on: app.selected === index
                    property int dropIndex: -1
                    Layout.fillWidth: true
                    implicitHeight: column.implicitHeight
                    color: on ? Theme.panel : "transparent"
                    border.width: activeFocus ? 1 : 0
                    border.color: Theme.ink
                    z: grip.active ? 2 : 0
                    activeFocusOnTab: true
                    Accessible.role: Accessible.ListItem
                    Accessible.name: qsTr("枠") + number + " " + label
                    Accessible.description: item.isShare ? "" : qsTr("Alt＋↑↓で順番を変えられます")
                    Accessible.selected: on
                    Keys.onReturnPressed: app.selected = index
                    Keys.onSpacePressed: app.selected = index
                    Keys.onPressed: (event) => {
                        if (item.isShare || (event.modifiers & Qt.AltModifier) === 0) return
                        if (event.key === Qt.Key_Up) { app.moveSlot(item.index, item.index - 1); event.accepted = true }
                        else if (event.key === Qt.Key_Down) { app.moveSlot(item.index, item.index + 1); event.accepted = true }
                    }
                    transform: Translate { id: lift; y: 0 }
                    // A press anywhere on the row, the fields included, chooses the slot.
                    TapHandler { onTapped: app.selected = item.index }

                    Column {
                        id: column
                        width: parent.width
                        Flow {
                            id: mainLine
                            width: parent.width
                            leftPadding: 10
                            topPadding: 12
                            bottomPadding: item.isShare ? 8 : 12
                            spacing: root.gap
                            // The grip: take it and move the row up or down.
                            Item {
                                width: root.gripWidth
                                height: liveField.height
                                Grid {
                                    visible: !item.isShare
                                    anchors.centerIn: parent
                                    columns: 2
                                    spacing: 3
                                    Repeater {
                                        model: 6
                                        Rectangle { width: 3; height: 3; radius: 1.5; color: Theme.mute }
                                    }
                                }
                                DragHandler {
                                    id: grip
                                    enabled: !item.isShare
                                    target: null
                                    xAxis.enabled: false
                                    cursorShape: Qt.SizeVerCursor
                                    onTranslationChanged: {
                                        if (!active) return
                                        lift.y = translation.y
                                        item.dropIndex = Math.max(0, item.index + Math.round(translation.y / item.height))
                                        root.dragFrom = item.index
                                        root.dragTo = item.dropIndex
                                    }
                                    onActiveChanged: {
                                        if (active) return
                                        const to = item.dropIndex
                                        lift.y = 0
                                        item.dropIndex = -1
                                        root.dragFrom = -1
                                        root.dragTo = -1
                                        if (to >= 0 && to !== item.index) app.moveSlot(item.index, to)
                                    }
                                }
                            }
                            // The slot's number in its ring.
                            Item {
                                width: root.ringWidth
                                height: liveField.height
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: root.ringWidth; height: width; radius: width / 2
                                    color: "transparent"
                                    border.width: 2
                                    border.color: Theme.ink
                                    Text {
                                        anchors.centerIn: parent
                                        text: item.number
                                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                                    }
                                }
                            }
                            LabeledInput {
                                id: liveField
                                width: root.liveWidth
                                labelShown: false
                                label: item.isShare ? qsTr("本番用の名前") : qsTr("本番用の名前（名前カードに出ます）")
                                value: item.label
                                maxLength: 40
                                onEdited: (text) => app.setLabel(item.index, text)
                            }
                            LabeledInput {
                                visible: !item.isShare
                                width: root.zoomWidth
                                labelShown: false
                                label: qsTr("Zoom上の名前（復帰したとき、この枠へ自動で戻します）")
                                value: item.zoomName
                                maxLength: 100
                                onEdited: (text) => app.setZoomName(item.index, text)
                            }
                            Text {
                                visible: item.isShare
                                width: root.zoomWidth
                                height: liveField.height
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                text: qsTr("共有画面")
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                            }
                            // Beside the names, or on its own line under them when the page is narrow.
                            Item {
                                width: root.stacked ? mainLine.width - mainLine.leftPadding - 1 : lossChoice.width
                                height: liveField.height
                                ChoiceBar {
                                    id: lossChoice
                                    x: root.stacked ? root.choiceIndent - mainLine.leftPadding : 0
                                    anchors.verticalCenter: parent.verticalCenter
                                    Accessible.name: qsTr("枠%1 回線が切れたとき").arg(item.number)
                                    options: item.isShare ? [qsTr("最後の映像で静止"), qsTr("黒")] : [qsTr("最後の映像で静止"), qsTr("名前カード"), qsTr("画像")]
                                    current: item.isShare ? (item.freezeOnLoss ? 0 : 1) : item.lossPolicy
                                    onPicked: (index) => {
                                        app.selected = item.index
                                        if (item.isShare) app.setFreezeOnLoss(item.index, index === 0)
                                        else app.setLossPolicy(item.index, index)
                                    }
                                }
                            }
                        }
                        // The slides' own choice lives with their row.
                        Flow {
                            visible: item.isShare
                            x: 10 + root.gripWidth + root.gap
                            width: parent.width - x - 16
                            spacing: 16
                            Text {
                                width: root.ringWidth + root.gap + root.liveWidth - 6
                                height: cropChoice.height
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.WordWrap
                                leftPadding: 0
                                text: qsTr("スライドの出し方")
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                            }
                            Segmented {
                                id: cropChoice
                                Accessible.name: qsTr("スライドの出し方")
                                firstText: qsTr("16:9に切り取る")
                                secondText: qsTr("全体を出して黒帯を付ける")
                                first: app.cropSlides
                                onChosen: (first) => app.cropSlides = first
                            }
                        }
                        Text {
                            visible: item.isShare
                            x: 10 + root.gripWidth + root.gap
                            width: parent.width - x - 16
                            topPadding: 12
                            bottomPadding: 14
                            wrapMode: Text.WordWrap
                            text: qsTr("共有が16:9でないとき（16:10など）の出し方です。切り取ると上下あわせて高さの10%が切れます。")
                            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                    }
                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                    // Where the dragged row would land
                    Rectangle {
                        visible: root.dragFrom >= 0 && root.dragTo === item.index && root.dragFrom !== item.index && !item.isShare
                        width: parent.width; height: 2; color: Theme.ink
                        y: root.dragTo > root.dragFrom ? parent.height - 1 : -1
                    }
                }
            }

            Flow {
                Layout.fillWidth: true
                Layout.topMargin: 14
                leftPadding: 10 + root.gripWidth + root.gap
                spacing: 20
                PlainButton {
                    id: addButton
                    text: qsTr("＋ 枠を追加")
                    Accessible.name: qsTr("枠を追加")
                    textSize: 13
                    implicitHeight: 32
                    enabled: app.canAddSlot
                    onClicked: app.addPersonSlot()
                }
                Text {
                    width: Math.min(implicitWidth, parent.width - parent.leftPadding)
                    height: addButton.height
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: qsTr("左の点をつかんで上下に動かすと、枠の順番を変えられます。")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 16
                leftPadding: 10 + root.gripWidth + root.gap
                wrapMode: Text.WordWrap
                lineHeight: 1.3
                text: qsTr("本番用の名前は、名前カードに出ます。") + "\n" + qsTr("Zoom上の名前は、その人が復帰したとき、この枠へ自動で戻すのに使います。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }

        // The name card of the chosen slot, as it goes out.
        ColumnLayout {
            Layout.preferredWidth: root.cardWidth
            Layout.maximumWidth: root.cardWidth
            Layout.alignment: Qt.AlignTop
            spacing: 8
            readonly property bool person: root.selectedRow !== null && !root.selectedRow.isShare
            Text {
                visible: parent.person
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("名前カードの見本（カメラオフのとき出力に出ます）")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Rectangle {
                id: card
                visible: parent.person
                Layout.fillWidth: true
                implicitHeight: width * 9 / 16
                color: "#1c1f23"
                border.width: 1
                border.color: Theme.line
                Accessible.role: Accessible.Graphic
                Accessible.name: root.selectedRow !== null ? qsTr("枠%1 %2 の名前カード").arg(root.selectedRow.number).arg(root.selectedRow.label) : ""
                Column {
                    anchors.centerIn: parent
                    spacing: card.height * 0.06
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: card.width * 0.24
                        height: width
                        radius: width / 2
                        color: "#34383e"
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(implicitWidth, card.width - 32)
                        elide: Text.ElideRight
                        text: root.selectedRow !== null ? root.selectedRow.label : ""
                        color: Theme.ink
                        font.family: app.sansFamily
                        font.pixelSize: Math.max(12, card.height * 0.12)
                        font.bold: true
                    }
                }
            }
            Text {
                visible: root.selectedRow !== null
                Layout.fillWidth: true
                Layout.topMargin: 2
                wrapMode: Text.WordWrap
                text: root.selectedRow !== null ? qsTr("枠%1 を選んでいます。行を押すと切り替わります。").arg(root.selectedRow.number) : ""
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
    }
}
