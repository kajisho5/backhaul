import QtQuick
import QtQuick.Layouts
import Backhaul

// The check before the show: the points that stop shows, looked at in one go and laid out
// in the order of the signal (the line out, Zoom, the meeting, the slots, the ways out to the
// venue, the return, the PC). Looking changes nothing.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: 1000
    readonly property int stageWidth: Math.round(140 * Math.min(Theme.textScale, 1.25))
    readonly property int nameWidth: Math.round(200 * Math.min(Theme.textScale, 1.25))
    readonly property int wordWidth: Math.max(84, Math.ceil(Math.max(fixWord.advanceWidth, noteWord.advanceWidth, okWord.advanceWidth)) + 4)
    TextMetrics { id: fixWord; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true; text: "■ " + qsTr("要対応") }
    TextMetrics { id: noteWord; font: fixWord.font; text: "▲ " + qsTr("注意") }
    TextMetrics { id: okWord; font: fixWord.font; text: qsTr("OK") }

    // A fresh look whenever the page is opened (the demo shows a sample result).
    onVisibleChanged: if (visible && !app.demo) check.run()
    Component.onCompleted: if (visible && !app.demo) check.run()

    function stageName(stage) {
        switch (stage) {
        case "net": return qsTr("ネット")
        case "zoom": return "Zoom"
        case "meeting": return qsTr("会議")
        case "slots": return qsTr("枠")
        case "video": return qsTr("映像の出口")
        case "audio": return qsTr("音の出口")
        case "return": return qsTr("返し")
        default: return "PC"
        }
    }
    // The points come in the order of the signal; the ones of one stage go together.
    readonly property var groups: {
        const out = []
        const items = check.items
        for (let i = 0; i < items.length; ++i) {
            const item = items[i]
            if (out.length === 0 || out[out.length - 1].stage !== item.stage)
                out.push({ stage: item.stage, items: [], worst: "ok" })
            const group = out[out.length - 1]
            group.items.push(item)
            if (item.level === "bad") group.worst = "bad"
            else if (item.level === "warn" && group.worst !== "bad") group.worst = "warn"
        }
        return out
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 24
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            Text { text: qsTr("本番前チェック"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("本番の前に、止まりやすいところをまとめて確かめます。何も変更しません。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
        PlainButton {
            Layout.alignment: Qt.AlignTop
            text: check.running ? qsTr("確かめています…") : qsTr("もう一度確かめる")
            strong: true; textSize: 13; implicitHeight: 40
            enabled: !check.running && !app.demo
            onClicked: check.run()
        }
    }

    // How many of each, then when.
    Flow {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 24
        spacing: 24
        Accessible.role: Accessible.StaticText
        Accessible.name: qsTr("要対応 %1").arg(check.badCount) + "、" + qsTr("注意 %1").arg(check.warnCount) + "、" + qsTr("OK %1").arg(check.okCount)
        Text { visible: check.badCount > 0; text: "■ " + qsTr("要対応 %1").arg(check.badCount); color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
        Text { visible: check.warnCount > 0; text: "▲ " + qsTr("注意 %1").arg(check.warnCount); color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
        Text { text: qsTr("OK %1").arg(check.okCount); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
        Text {
            visible: check.checkedAt.length > 0
            height: parent.children[2].height
            verticalAlignment: Text.AlignVCenter
            text: qsTr("%1 に確認").arg(check.checkedAt)
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }

    // The column heads.
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 18
        Layout.bottomMargin: 8
        spacing: 20
        Text { Layout.preferredWidth: root.stageWidth; text: qsTr("信号の順"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { Layout.preferredWidth: root.nameWidth; text: qsTr("確かめた所"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { Layout.fillWidth: true; text: qsTr("結果"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; implicitHeight: 1; color: Theme.line }

    Repeater {
        model: root.groups
        delegate: RowLayout {
            id: group
            required property var modelData
            required property int index
            readonly property bool last: index === root.groups.length - 1
            readonly property color nodeColor: modelData.worst === "bad" ? Theme.stop : modelData.worst === "warn" ? Theme.warn : Theme.ink
            Layout.fillWidth: true
            Layout.maximumWidth: root.pageWidth
            spacing: 20
            Accessible.role: Accessible.Grouping
            Accessible.name: root.stageName(modelData.stage)

            // The stage on the signal: a ring, its name, and the line down to the next stage.
            Item {
                Layout.preferredWidth: root.stageWidth
                Layout.fillHeight: true
                implicitHeight: stageRow.implicitHeight + 12
                StageLine {
                    visible: !group.last
                    down: true
                    x: 12 - width / 2
                    y: 12 + node.height
                    height: parent.height - y + 12
                    width: 4
                    look: group.modelData.worst === "bad" ? "stop" : group.modelData.worst === "warn" ? "warn" : "idle"
                }
                Row {
                    id: stageRow
                    y: 12
                    spacing: 12
                    Rectangle {
                        id: node
                        width: 24; height: 24; radius: 12
                        color: Theme.bg
                        border.width: 2
                        border.color: group.nodeColor
                    }
                    Text {
                        anchors.verticalCenter: node.verticalCenter
                        width: root.stageWidth - node.width - stageRow.spacing
                        wrapMode: Text.WordWrap
                        text: root.stageName(group.modelData.stage)
                        color: group.modelData.worst === "ok" ? Theme.mute : Theme.ink
                        font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 0
                Repeater {
                    model: group.modelData.items
                    delegate: Item {
                        id: line
                        required property var modelData
                        readonly property string word: modelData.level === "ok" ? qsTr("OK") : modelData.level === "warn" ? qsTr("注意") : qsTr("要対応")
                        Layout.fillWidth: true
                        implicitHeight: Math.max(48, lineRow.implicitHeight + 26)
                        Accessible.role: Accessible.StaticText
                        Accessible.name: modelData.name + "：" + word + "。" + modelData.text
                        RowLayout {
                            id: lineRow
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.topMargin: 13
                            spacing: 20
                            Text {
                                Layout.preferredWidth: root.nameWidth
                                Layout.alignment: Qt.AlignTop
                                wrapMode: Text.WordWrap
                                text: line.modelData.name
                                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                            }
                            Text {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 1
                                wrapMode: Text.WordWrap
                                lineHeight: 1.15
                                text: line.modelData.text
                                // Only what needs a hand is in the text colour; the rest stays quiet.
                                color: line.modelData.level === "ok" ? Theme.mute : Theme.ink
                                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                            }
                            Text {
                                Layout.preferredWidth: root.wordWidth
                                Layout.alignment: Qt.AlignTop
                                Layout.topMargin: 1
                                horizontalAlignment: Text.AlignRight
                                text: line.modelData.level === "ok" ? line.word : (line.modelData.level === "warn" ? "▲ " : "■ ") + line.word
                                color: line.modelData.level === "ok" ? Theme.mute : line.modelData.level === "warn" ? Theme.warn : Theme.stop
                                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: line.modelData.level !== "ok"
                            }
                        }
                        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                    }
                }
            }
        }
    }
}
