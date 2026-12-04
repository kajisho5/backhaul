import QtQuick
import QtQuick.Layouts
import Backhaul

// Display: what changes this PC's operator screen (left), and the number and name over
// the output pictures (right). None of this changes what goes to the monitors.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: Math.min(width, 1100)
    readonly property var sizeKeys: ["standard", "large", "xlarge"]
    // Side by side where there is room for both, one under the other otherwise.
    readonly property bool wide: pageWidth >= 940
    readonly property int sampleWidth: wide ? 440 : Math.min(440, pageWidth)

    // The slot the sample picture shows: the first one that goes to an output, or else the
    // first slot. Its number and name are what F2 would show.
    property int sampleNumber: 0
    property string sampleLabel: ""
    property string sampleDisplay: ""
    function pickSample() {
        let chosen = null
        for (let i = 0; i < finder.count; ++i) {
            const it = finder.itemAt(i)
            if (!it) continue
            if (chosen === null) chosen = it
            if (it.display.length > 0) { chosen = it; break }
        }
        sampleNumber = chosen ? chosen.number : 0
        sampleLabel = chosen ? chosen.label : ""
        sampleDisplay = chosen ? chosen.display.replace(/・/g, "、") : ""
    }
    Repeater {
        id: finder
        model: app.slotList
        delegate: Item {
            required property int number
            required property string label
            required property string display
            visible: false
            onLabelChanged: root.pickSample()
            onDisplayChanged: root.pickSample()
        }
        onItemAdded: root.pickSample()
        onItemRemoved: root.pickSample()
    }

    Text { text: qsTr("表示"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.preferredHeight: 1; color: Theme.line }

    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        columns: root.wide ? 3 : 1
        columnSpacing: 0
        rowSpacing: 0

        // ---- this PC's operator screen ----
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignTop
            Layout.rightMargin: root.wide ? 32 : 0
            Layout.topMargin: 20
            spacing: 0
            Text { Layout.bottomMargin: 10; text: qsTr("このPCの操作画面"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
            Repeater {
                model: 3
                delegate: ColumnLayout {
                    id: line
                    required property int index
                    Layout.fillWidth: true
                    spacing: 0
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 16; Layout.bottomMargin: 16
                        spacing: 20
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: [qsTr("文字の大きさ"), qsTr("色"), qsTr("ボタンの大きさ")][line.index]
                                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: [qsTr("操作画面の文字だけが変わります"),
                                       qsTr("白と黒をはっきりさせ、枠線と文字を見やすくします"),
                                       qsTr("押す所を高さ48ピクセル以上にします（タッチ操作向け）")][line.index]
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                            }
                        }
                        ChoiceBar {
                            visible: line.index === 0
                            Accessible.name: qsTr("文字の大きさ")
                            options: [qsTr("標準"), qsTr("大"), qsTr("特大")]
                            current: Math.max(0, root.sizeKeys.indexOf(app.textSize))
                            onPicked: (index) => app.textSize = root.sizeKeys[index]
                        }
                        Segmented {
                            visible: line.index === 1
                            Accessible.name: qsTr("色")
                            firstText: qsTr("標準")
                            secondText: qsTr("見やすい配色")
                            first: !app.highContrast
                            onChosen: (first) => app.highContrast = !first
                        }
                        Segmented {
                            visible: line.index === 2
                            Accessible.name: qsTr("ボタンの大きさ")
                            firstText: qsTr("標準")
                            secondText: qsTr("大きく")
                            first: !app.touchMode
                            onChosen: (first) => app.touchMode = !first
                        }
                    }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                }
            }
        }

        // The divider between the two: down the middle, or across when stacked.
        Rectangle {
            Layout.fillHeight: root.wide
            Layout.fillWidth: !root.wide
            Layout.preferredWidth: 1
            Layout.preferredHeight: 1
            Layout.topMargin: root.wide ? 0 : 28
            color: root.wide ? Theme.line : "transparent"
        }

        // ---- the number and name over the outputs ----
        ColumnLayout {
            Layout.preferredWidth: root.wide ? 500 : -1
            Layout.fillWidth: !root.wide
            Layout.alignment: Qt.AlignTop
            Layout.leftMargin: root.wide ? 32 : 0
            Layout.topMargin: 20
            spacing: 0
            Text {
                Layout.fillWidth: true
                Layout.bottomMargin: 6
                wrapMode: Text.WordWrap
                text: qsTr("出力の画面に枠の番号と名前を出す")
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
            }
            Text {
                Layout.fillWidth: true
                Layout.maximumWidth: 640
                wrapMode: Text.WordWrap
                text: qsTr("F2キーを押すと、各出力の画面の左上に、枠の番号と名前が4秒だけ出ます。どのモニターがどの枠かを見分けるためのものです。ふだんは出ません。ロック中は、本番の映像に出てしまわないように、キーを押しても出ません。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            RowLayout {
                Layout.topMargin: 16
                Layout.bottomMargin: 18
                spacing: 14
                PlainButton {
                    text: qsTr("いま出してみる")
                    textSize: 13
                    implicitHeight: 40
                    enabled: !app.locked
                    onClicked: app.flashTags()
                }
                Text {
                    visible: app.tagsVisible
                    text: qsTr("出しています")
                    color: Theme.ink
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
            // What one output looks like with the number and name on it (a drawing, not
            // the output itself).
            Rectangle {
                Layout.preferredWidth: root.sampleWidth
                Layout.preferredHeight: Math.round(root.sampleWidth * 9 / 16)
                color: Theme.picture
                border.width: 1
                border.color: Theme.line
                Accessible.role: Accessible.Graphic
                Accessible.name: qsTr("出力の画面の見本。左上に枠の番号と名前が出ています")
                Canvas {
                    anchors.centerIn: parent
                    width: 110; height: 110
                    onPaint: {
                        const c = getContext("2d")
                        c.reset()
                        c.strokeStyle = "#4a4f56"
                        c.lineWidth = 110 / 24 * 1.2
                        const s = 110 / 24
                        c.beginPath()
                        c.arc(12 * s, 8 * s, 4 * s, 0, Math.PI * 2)
                        c.stroke()
                        c.beginPath()
                        c.moveTo(4 * s, 21 * s)
                        c.bezierCurveTo(5.5 * s, 17 * s, 8.5 * s, 15 * s, 12 * s, 15 * s)
                        c.bezierCurveTo(15.5 * s, 15 * s, 18.5 * s, 17 * s, 20 * s, 21 * s)
                        c.stroke()
                    }
                }
                Rectangle {
                    visible: root.sampleNumber > 0
                    x: 14; y: 14
                    width: Math.min(sampleTag.implicitWidth + 24, parent.width - 28)
                    height: sampleTag.implicitHeight + 12
                    color: "#bf000000"
                    Row {
                        id: sampleTag
                        x: 12
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 10
                        Text {
                            id: sampleNumberText
                            text: root.sampleNumber
                            color: "#ffffff"; font.family: app.sansFamily; font.pixelSize: 22; font.bold: true
                        }
                        Text {
                            anchors.baseline: sampleNumberText.baseline
                            width: Math.min(implicitWidth, root.sampleWidth - 28 - 24 - sampleNumberText.width - 10)
                            elide: Text.ElideRight
                            text: root.sampleLabel
                            color: "#ffffff"; font.family: app.sansFamily; font.pixelSize: 16; font.bold: true
                        }
                    }
                }
            }
            Text {
                visible: root.sampleDisplay.length > 0
                Layout.topMargin: 8
                Layout.maximumWidth: root.sampleWidth
                elide: Text.ElideRight
                text: root.sampleDisplay
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
    }

    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 32; Layout.preferredHeight: 1; color: Theme.line }
    Text {
        Layout.topMargin: 16
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        wrapMode: Text.WordWrap
        text: qsTr("モニターに出る映像、Zoomへ送る映像、録画は、ここでの設定に左右されません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
}
