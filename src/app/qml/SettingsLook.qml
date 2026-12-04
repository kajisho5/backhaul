import QtQuick
import QtQuick.Layouts
import Backhaul

// Display: text size, colours, big buttons, and the number over the outputs.
// None of this changes what goes to the monitors.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int textWidth: Math.min(width, 860)
    readonly property var sizeKeys: ["standard", "large", "xlarge"]

    Text { text: qsTr("表示"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }

    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.textWidth; Layout.preferredHeight: 1; color: Theme.line }
    Repeater {
        model: 3
        delegate: ColumnLayout {
            id: line
            required property int index
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 12; Layout.bottomMargin: 12
                spacing: 14
                ColumnLayout {
                    Layout.preferredWidth: 300
                    Layout.alignment: Qt.AlignTop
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
                    Layout.alignment: Qt.AlignTop
                    options: [qsTr("標準"), qsTr("大"), qsTr("特大")]
                    current: Math.max(0, root.sizeKeys.indexOf(app.textSize))
                    onPicked: (index) => app.textSize = root.sizeKeys[index]
                }
                Segmented {
                    visible: line.index === 1
                    Layout.alignment: Qt.AlignTop
                    Accessible.name: qsTr("色")
                    firstText: qsTr("標準")
                    secondText: qsTr("見やすい配色")
                    first: !app.highContrast
                    onChosen: (first) => app.highContrast = !first
                }
                Segmented {
                    visible: line.index === 2
                    Layout.alignment: Qt.AlignTop
                    Accessible.name: qsTr("ボタンの大きさ")
                    firstText: qsTr("標準")
                    secondText: qsTr("大きく")
                    first: !app.touchMode
                    onChosen: (first) => app.touchMode = !first
                }
                Item { Layout.fillWidth: true }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
        }
    }

    Text {
        Layout.topMargin: 28; Layout.bottomMargin: 8
        text: qsTr("出力の画面に枠の番号と名前を出す")
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: Math.min(root.width, 640)
        Layout.bottomMargin: 14
        wrapMode: Text.WordWrap
        text: qsTr("F2キーを押すと、各出力の画面の左上に、枠の番号と名前が4秒だけ出ます。どのモニターがどの枠かを見分けるためのものです。ふだんは出ません。ロック中は、本番の映像に出てしまわないように、キーを押しても出ません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
    RowLayout {
        spacing: 12
        PlainButton {
            text: qsTr("いま出してみる")
            textSize: 13
            implicitHeight: 40
            color: Theme.control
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

    Text {
        Layout.topMargin: 28
        Layout.fillWidth: true
        Layout.maximumWidth: Math.min(root.width, 640)
        wrapMode: Text.WordWrap
        text: qsTr("モニターに出る映像、Zoomへ送る映像、録画は、ここでの設定に左右されません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
}
