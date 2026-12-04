import QtQuick
import QtQuick.Layouts
import Backhaul

// The plug-ins the sound into the meeting goes through, drawn the way the sound runs on the
// return page: from the venue on the right to Zoom on the left. Plug-in 1 sits on the right.
// The same controls as PluginRack (open, bypass, try again, remove, add).
ColumnLayout {
    id: root
    readonly property int target: -1
    readonly property var rack: plugins.micRack
    readonly property real delayMs: plugins.micDelayMs
    readonly property bool full: rack.length >= plugins.maxPerRack
    property bool picking: false
    spacing: 8

    // The narrowest a plug-in can be drawn: its buttons side by side, plus the padding.
    readonly property real cardMin: Math.max(probe.implicitWidth, retryProbe.implicitWidth + crossProbe.implicitWidth + 6) + 24
    readonly property real arrowWidth: 10
    readonly property real minGap: 16
    // How wide the chain needs to be to show every plug-in without squeezing it.
    readonly property real neededWidth: rack.length * cardMin + (rack.length + 1) * minGap + arrowWidth
    readonly property real cardWidth: rack.length === 0 ? 0
        : Math.max(cardMin, Math.min(Math.max(cardMin, 200), (chain.width - arrowWidth - (rack.length + 1) * 28) / rack.length))

    // Measured only, never shown: the widest row of buttons a plug-in can have.
    Row {
        id: probe
        visible: false
        spacing: 6
        PlainButton { text: qsTr("画面"); implicitWidth: 44 }
        PlainButton { text: qsTr("入"); implicitWidth: 34 }
        PlainButton { text: "×"; implicitWidth: 30 }
    }
    PlainButton { id: retryProbe; visible: false; text: qsTr("もう一度試す") }
    PlainButton { id: crossProbe; visible: false; text: "×"; implicitWidth: 30 }

    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: root.rack.length > 1 ? qsTr("プラグイン　1から順に通ります") : qsTr("プラグイン")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        // No colour: a little delay is what plug-ins do, not something to fix (DESIGN.md).
        Text {
            visible: root.rack.length > 0
            text: root.delayMs > 0.05 ? qsTr("遅れ ＋") + root.delayMs.toFixed(1) + " ms" : qsTr("遅れなし")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
    }

    // The line with the plug-ins on it. The line runs under the boxes; the arrow at the left
    // end says which way the sound goes (into Zoom).
    Item {
        id: chain
        Layout.fillWidth: true
        implicitHeight: Math.max(baseHeight, cards.tallest)
        readonly property real baseHeight: cards.base > 0 ? cards.base : 2
        readonly property real lineY: Math.round(baseHeight / 2)
        Accessible.role: Accessible.List
        Accessible.name: qsTr("プラグイン（通る順）")

        // The pieces of line between the boxes (not under them, so nothing shows through
        // a box when the page is dimmed). With no plug-in, one piece across.
        Repeater {
            model: root.rack.length + 1
            delegate: Rectangle {
                required property int index
                readonly property real gap: (chain.width - root.arrowWidth - root.rack.length * root.cardWidth) / (root.rack.length + 1)
                x: index === root.rack.length ? root.arrowWidth : chain.width - index * (gap + root.cardWidth) - gap
                y: chain.lineY - 1
                width: index === root.rack.length ? gap + 1 : gap
                height: 2
                color: Theme.ink
            }
        }
        Canvas {
            id: arrowHead
            x: 0
            y: chain.lineY - 6
            width: root.arrowWidth
            height: 12
            readonly property color ink: Theme.ink
            onInkChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.fillStyle = ink
                c.beginPath()
                c.moveTo(width, 0); c.lineTo(0, height / 2); c.lineTo(width, height); c.closePath()
                c.fill()
            }
        }

        Repeater {
            id: cards
            model: root.rack
            // The height of the boxes without their notes, and with them.
            property real base: 0
            property real tallest: 0
            function measure() {
                let b = 0, t = 0
                for (let i = 0; i < count; ++i) {
                    const it = itemAt(i)
                    if (!it) continue
                    b = Math.max(b, it.boxHeight)
                    t = Math.max(t, it.height)
                }
                base = b
                tallest = t
            }
            onItemAdded: measure()
            onItemRemoved: measure()
            delegate: Item {
                id: card
                required property int index
                required property var modelData
                readonly property real gap: root.rack.length > 0
                    ? (chain.width - root.arrowWidth - root.rack.length * root.cardWidth) / (root.rack.length + 1) : 0
                readonly property real boxHeight: box.height
                x: chain.width - (index + 1) * (gap + root.cardWidth)
                width: root.cardWidth
                height: box.height + (noteText.visible ? noteText.implicitHeight + 6 : 0)
                onHeightChanged: cards.measure()
                Accessible.role: Accessible.ListItem
                Accessible.name: (index + 1) + " " + modelData.name

                Rectangle {
                    id: box
                    width: parent.width
                    height: inner.implicitHeight + 20
                    radius: 4
                    color: Theme.bg
                    border.width: 1
                    border.color: Theme.line
                    ColumnLayout {
                        id: inner
                        x: 12; y: 10
                        width: parent.width - 24
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                text: card.index + 1
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                            }
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: card.modelData.name
                                color: card.modelData.loaded && !card.modelData.bypassed ? Theme.ink : Theme.mute
                                font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                                font.bold: card.modelData.loaded && !card.modelData.bypassed
                            }
                        }
                        RowLayout {
                            spacing: 6
                            PlainButton {
                                visible: card.modelData.hasEditor
                                text: qsTr("画面")
                                implicitWidth: 44
                                Accessible.name: card.modelData.name + qsTr("の画面を開く")
                                onClicked: plugins.openEditor(root.target, card.index)
                            }
                            PlainButton {
                                visible: card.modelData.loaded
                                text: card.modelData.bypassed ? qsTr("切") : qsTr("入")
                                strong: !card.modelData.bypassed
                                tint: card.modelData.bypassed ? Theme.mute : Theme.ink
                                implicitWidth: 34
                                Accessible.name: card.modelData.name + (card.modelData.bypassed ? qsTr("を入れる（今はバイパス）") : qsTr("をバイパスする（今は入）"))
                                onClicked: plugins.setBypassed(root.target, card.index, !card.modelData.bypassed)
                            }
                            PlainButton {
                                visible: !card.modelData.loaded
                                text: qsTr("もう一度試す")
                                onClicked: plugins.retry(root.target, card.index)
                            }
                            PlainButton {
                                text: "×"
                                implicitWidth: 30
                                Accessible.name: card.modelData.name + qsTr("を外す")
                                onClicked: plugins.remove(root.target, card.index)
                            }
                        }
                    }
                }
                Text {
                    id: noteText
                    visible: card.modelData.note.length > 0
                    y: box.height + 6
                    width: parent.width
                    wrapMode: Text.WordWrap
                    text: card.modelData.note
                    color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
                }
            }
        }
    }

    // A file that holds several effects: which one?
    ColumnLayout {
        visible: plugins.choiceTarget === root.target && plugins.choices.length > 0
        Layout.fillWidth: true
        spacing: 4
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("このファイルには複数入っています。どれを使いますか"); color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(choiceColumn.height, 190) + 2
            color: Theme.picture; border.width: 1; border.color: Theme.line
            Flickable {
                anchors.fill: parent; anchors.margins: 1
                contentHeight: choiceColumn.height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                Column {
                    id: choiceColumn
                    width: parent.width
                    Repeater {
                        model: plugins.choices
                        delegate: PickLine { text: modelData; onChosen: plugins.choose(index) }
                    }
                }
            }
        }
        PlainButton { text: qsTr("やめる"); onClicked: plugins.cancelChoice() }
    }

    PlainButton {
        visible: plugins.available && !root.full
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 4
        textSize: 13
        text: root.picking ? qsTr("閉じる") : qsTr("＋ プラグインを追加")
        onClicked: {
            if (!root.picking) plugins.refreshModules()
            root.picking = !root.picking
        }
    }
    Rectangle {
        visible: root.picking && !root.full && plugins.moduleNames.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(moduleColumn.height, 228) + 2
        color: Theme.picture; border.width: 1; border.color: Theme.line
        Flickable {
            anchors.fill: parent; anchors.margins: 1
            contentHeight: moduleColumn.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Column {
                id: moduleColumn
                width: parent.width
                Repeater {
                    model: plugins.moduleNames
                    delegate: PickLine {
                        text: modelData
                        onChosen: {
                            root.picking = false
                            plugins.add(root.target, index)
                        }
                    }
                }
            }
        }
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        text: !plugins.available ? (app.demo ? "" : qsTr("このプログラムではプラグインを使えません。"))
              : root.picking && plugins.moduleNames.length === 0 ? qsTr("VST3プラグインが見つかりません（置き場所：C:\\Program Files\\Common Files\\VST3）")
              : root.full ? qsTr("1か所に入れられるのは") + plugins.maxPerRack + qsTr("個までです。")
              : ""
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
    }
    Text {
        visible: plugins.problem.length > 0
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: "■ " + plugins.problem
        color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
    }
}
