import QtQuick
import QtQuick.Layouts
import Backhaul

// Slots: who they are for and how they behave.
ColumnLayout {
    id: root
    spacing: 0
    // While a row is being dragged: where it was and where it would land.
    property int dragFrom: -1
    property int dragTo: -1

    Text { text: qsTr("枠"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }

    RowLayout {
        Layout.fillWidth: true
        spacing: 32

        // The list of slots
        ColumnLayout {
            Layout.fillWidth: false
            Layout.preferredWidth: 220
            Layout.alignment: Qt.AlignTop
            spacing: 8
            Repeater {
                model: app.slotList
                delegate: Rectangle {
                    id: item
                    required property int index
                    required property string number
                    required property string label
                    required property bool isShare
                    readonly property bool on: app.selected === index
                    // A row is 44 high with 8 between, so 52 per place.
                    property int dropIndex: -1
                    Layout.fillWidth: true
                    implicitHeight: 44
                    radius: 2
                    color: on ? Theme.control : "transparent"
                    border.width: 1
                    border.color: on || activeFocus ? Theme.ink : Theme.line
                    z: grip.active ? 2 : 0
                    activeFocusOnTab: true
                    Accessible.role: Accessible.ListItem
                    Accessible.name: qsTr("枠") + number + " " + label
                    Accessible.description: item.isShare ? "" : qsTr("Alt＋↑↓で順番を変えられます")
                    Keys.onReturnPressed: app.selected = index
                    Keys.onSpacePressed: app.selected = index
                    Keys.onPressed: (event) => {
                        if (item.isShare || (event.modifiers & Qt.AltModifier) === 0) return
                        if (event.key === Qt.Key_Up) { app.moveSlot(item.index, item.index - 1); event.accepted = true }
                        else if (event.key === Qt.Key_Down) { app.moveSlot(item.index, item.index + 1); event.accepted = true }
                    }
                    transform: Translate { id: lift; y: 0 }
                    Row {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 12
                        spacing: 4
                        // The grip: take it and move the row up or down.
                        Item {
                            id: gripArea
                            width: 20; height: parent.height
                            Column {
                                visible: !item.isShare
                                anchors.centerIn: parent
                                spacing: 3
                                Repeater {
                                    model: 3
                                    Row {
                                        spacing: 3
                                        Rectangle { width: 3; height: 3; radius: 1.5; color: Theme.mute }
                                        Rectangle { width: 3; height: 3; radius: 1.5; color: Theme.mute }
                                    }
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
                                    item.dropIndex = Math.max(0, item.index + Math.round(translation.y / 52))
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
                        Text { anchors.verticalCenter: parent.verticalCenter; width: 16; text: item.number; color: Theme.mute; font.family: app.monoFamily; font.pixelSize: Theme.px(14) }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width - 48
                            elide: Text.ElideRight
                            text: item.label
                            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: item.on
                        }
                    }
                    MouseArea { x: 28; width: parent.width - 28; height: parent.height; onClicked: app.selected = item.index }
                    // Where the dragged row would land
                    Rectangle {
                        visible: root.dragFrom >= 0 && root.dragTo === item.index && root.dragFrom !== item.index && !item.isShare
                        width: parent.width; height: 2; color: Theme.ink
                        y: root.dragTo > root.dragFrom ? parent.height + 3 : -5
                    }
                }
            }
            Rectangle {
                id: addButton
                Layout.fillWidth: true
                implicitHeight: 44
                radius: 2
                color: addArea.pressed ? Theme.control : "transparent"
                opacity: app.canAddSlot ? 1.0 : Theme.dimOpacity
                activeFocusOnTab: app.canAddSlot
                Accessible.role: Accessible.Button
                Accessible.name: qsTr("枠を追加")
                Keys.onReturnPressed: app.addPersonSlot()
                Keys.onSpacePressed: app.addPersonSlot()
                // Dashed outline
                Canvas {
                    anchors.fill: parent
                    property color stroke: addButton.activeFocus ? Theme.ink : Theme.mute
                    onStrokeChanged: requestPaint()
                    onWidthChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        ctx.strokeStyle = stroke
                        ctx.lineWidth = 1
                        ctx.setLineDash([4, 3])
                        ctx.strokeRect(0.5, 0.5, width - 1, height - 1)
                    }
                }
                Text { anchors.centerIn: parent; text: qsTr("＋ 枠を追加"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
                MouseArea { id: addArea; anchors.fill: parent; enabled: app.canAddSlot; onClicked: app.addPersonSlot() }
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("左の点をつかんで上下に動かすと、枠の順番を変えられます。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 12
            }
        }

        // The selected slot
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 20

            Item {
                id: stack
                Layout.fillWidth: true
                implicitHeight: childrenRect.height

                Repeater {
                    model: app.slotList
                    delegate: GridLayout {
                        id: one
                        // Side by side when there is room, otherwise the sample goes below.
                        columns: stack.width >= 620 ? 2 : 1
                        columnSpacing: 24
                        rowSpacing: 20
                        required property int index
                        required property string label
                        required property string zoomName
                        required property bool freezeOnLoss
                        required property int lossPolicy
                        required property bool isShare
                        visible: app.selected === index
                        width: stack.width

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 16
                            LabeledInput {
                                Layout.fillWidth: true
                                label: one.isShare ? qsTr("本番用の名前") : qsTr("本番用の名前（名前カードに出ます）")
                                value: one.label
                                maxLength: 40
                                onEdited: (text) => app.setLabel(one.index, text)
                            }
                            LabeledInput {
                                Layout.fillWidth: true
                                visible: !one.isShare
                                label: qsTr("Zoom上の名前（復帰したとき、この枠へ自動で戻します）")
                                value: one.zoomName
                                maxLength: 100
                                onEdited: (text) => app.setZoomName(one.index, text)
                            }
                            ColumnLayout {
                                spacing: 6
                                Text { text: qsTr("回線が切れたとき"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                                ChoiceBar {
                                    Accessible.name: qsTr("回線が切れたとき")
                                    options: one.isShare ? [qsTr("最後の映像で静止"), qsTr("黒")] : [qsTr("最後の映像で静止"), qsTr("名前カード"), qsTr("画像")]
                                    current: one.isShare ? (one.freezeOnLoss ? 0 : 1) : one.lossPolicy
                                    onPicked: (index) => { if (one.isShare) app.setFreezeOnLoss(one.index, index === 0); else app.setLossPolicy(one.index, index) }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            visible: !one.isShare
                            spacing: 6
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: qsTr("名前カードの見本（カメラオフのとき出力に出ます）")
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                            }
                            Rectangle {
                                id: card
                                Layout.fillWidth: true
                                Layout.maximumWidth: 480
                                implicitHeight: width * 9 / 16
                                color: "#1c1f23"
                                border.width: 1
                                border.color: Theme.line
                                Column {
                                    anchors.centerIn: parent
                                    spacing: card.height * 0.045
                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: card.width * 0.22
                                        height: width
                                        radius: width / 2
                                        color: "#34383e"
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: Math.min(implicitWidth, card.width - 32)
                                        elide: Text.ElideRight
                                        text: one.label
                                        color: Theme.ink
                                        font.family: app.sansFamily
                                        font.pixelSize: Math.max(12, card.height * 0.1)
                                        font.bold: true
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.line }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8
                Text { text: qsTr("スライドの出し方"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("共有が16:9でないとき（16:10など）の出し方です。切り取ると上下あわせて高さの10%が切れます。")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                Segmented {
                    implicitHeight: 38
                    firstText: qsTr("16:9に切り取る")
                    secondText: qsTr("全体を出して黒帯を付ける")
                    first: app.cropSlides
                    onChosen: (first) => app.cropSlides = first
                }
            }
        }
    }
}
