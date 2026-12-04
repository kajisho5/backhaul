import QtQuick
import QtQuick.Layouts
import Backhaul
import Backhaul.Video

// One slot of the all-in-one role as a line: the Zoom participant on the left, the slot's
// number in the middle and the venue's outputs (monitor, desk channel) on the right. What
// works has no colour; a stopped or unsteady stretch of the line is drawn red or yellow, with
// the reason on it. Pressing the row selects the slot (its settings are in the right column).
Item {
    id: root
    required property int index
    required property string number
    required property string label
    required property string state
    required property string stateText
    required property bool alsoMuted
    required property string videoOut
    required property string lossImageUrl
    required property bool isShare
    required property bool crop
    required property int rotation
    required property string sizeText
    required property string detailText
    required property double level
    required property double gainDb
    required property int delayMs
    required property bool held
    required property bool onAir
    required property string display
    required property string channelText

    // The column widths, shared with the heading and the return row (RouteList).
    property var cols
    property bool quiet: false
    signal picked()
    readonly property bool selected: !quiet && app.selected === index

    readonly property bool lost: state === "lost"
    readonly property bool unsteady: state === "unstable"
    readonly property bool nobody: state === "unassigned"
    // Whether anything of this slot reaches the venue at all.
    readonly property bool goesOut: display.length > 0 || channelText.length > 0
    readonly property bool recording: audio.recordOn[index] === true

    // The participant's stretch: what is wrong with what arrives.
    readonly property string arriveText: {
        let words = []
        if (lost) words.push(qsTr("回線切れ"))
        else if (unsteady) words.push(qsTr("回線不安定"))
        else if (nobody) words.push(qsTr("参加者を割り当てていません"))
        else if (state === "camoff" || state === "mute") words.push(stateText)
        if (alsoMuted && state !== "mute") words.push(qsTr("ミュート"))
        return words.join("　")
    }
    // The output's stretch: what goes out instead of the live picture.
    readonly property string outText: !goesOut ? qsTr("出口を選んでいません")
        : videoOut === "freeze" ? qsTr("最後の画面で静止")
        : videoOut === "card" ? qsTr("名前カードを出力")
        : videoOut === "image" ? qsTr("差し替え画像を出力")
        : videoOut === "black" && !nobody ? qsTr("黒を出力") : ""

    function choose() { app.selected = index; root.picked() }
    // With short lines (a narrow window, big letters) the reasons go under the name and the
    // output instead of under the lines, where they would break every two letters.
    readonly property bool wordsOnWire: arriveWire.width >= Theme.px(12) * 8
    readonly property string arriveWords: (lost || unsteady ? Theme.stateMark(state) : "") + arriveText

    implicitHeight: Math.max(cols.thumbH, nameCol.implicitHeight, outCol.implicitHeight, arriveWire.implicitHeight, outWire.implicitHeight) + 24
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("枠") + number + " " + label + " " + stateText + (onAir ? " " + qsTr("オンエア") : "")
    Accessible.onPressAction: choose()
    Keys.onReturnPressed: choose()
    Keys.onSpacePressed: choose()

    // The selected row takes the face colour; nothing else marks it.
    Rectangle { anchors.fill: parent; color: root.selected ? Theme.panel : "transparent" }
    Rectangle {  // keyboard focus
        visible: root.activeFocus
        anchors.fill: parent
        color: "transparent"
        border.width: 1
        border.color: Theme.ink
    }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

    MouseArea { anchors.fill: parent; onClicked: { root.choose(); root.forceActiveFocus() } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: cols.side
        anchors.rightMargin: cols.side
        spacing: cols.gap

        // The picture as it arrives, or what stands in for it.
        Rectangle {
            Layout.preferredWidth: cols.thumbW
            Layout.preferredHeight: cols.thumbH
            Layout.alignment: Qt.AlignVCenter
            color: root.videoOut === "card" ? Theme.panel : Theme.picture
            clip: true
            readonly property bool moving: root.videoOut === "live" || root.videoOut === "freeze"
            Text {
                visible: parent.moving && root.isShare
                anchors.centerIn: parent
                text: qsTr("スライド")
                color: Theme.dim; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
            }
            Canvas {  // a person's outline, until a picture arrives
                visible: parent.moving && !root.isShare
                anchors.centerIn: parent
                width: 30; height: 30
                property color stroke: Theme.dim
                onStrokeChanged: requestPaint()
                onPaint: {
                    const g = getContext("2d")
                    g.reset()
                    g.strokeStyle = stroke
                    g.lineWidth = 1.5
                    g.beginPath(); g.arc(15, 10, 6, 0, Math.PI * 2); g.stroke()
                    g.beginPath(); g.arc(15, 30, 11, Math.PI, Math.PI * 2); g.stroke()
                }
            }
            FrameItem {
                anchors.fill: parent
                visible: parent.moving
                slot: root.index
                crop: root.crop
                rotation: root.rotation
            }
            Image {
                visible: root.videoOut === "image"
                anchors.fill: parent
                source: root.lossImageUrl
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: 224
                sourceSize.height: 126
            }
            Text {
                visible: root.videoOut === "card"
                anchors.centerIn: parent
                width: parent.width - 12
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                text: root.label
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
            }
        }

        ColumnLayout {
            id: nameCol
            Layout.preferredWidth: cols.nameW
            Layout.maximumWidth: cols.nameW
            Layout.alignment: Qt.AlignVCenter
            spacing: 4
            Text {
                Layout.fillWidth: true
                text: root.label
                elide: Text.ElideRight
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
            }
            Text {
                Layout.fillWidth: true
                text: root.sizeText + (root.detailText.length > 0 ? "　" + root.detailText : "")
                elide: Text.ElideRight
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {
                visible: !root.wordsOnWire && root.arriveText.length > 0
                Layout.fillWidth: true
                text: root.arriveWords
                elide: Text.ElideRight
                color: Theme.stateInk(root.state)
                font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: root.lost || root.unsteady
            }
        }

        RouteWire {
            id: arriveWire
            Layout.fillWidth: true
            Layout.minimumWidth: cols.wireMin
            Layout.alignment: Qt.AlignVCenter
            look: root.lost ? "stop" : root.unsteady ? "warn" : root.nobody ? "idle" : "solid"
            reason: root.wordsOnWire ? root.arriveWords : ""
            reasonColor: Theme.stateInk(root.state)
            reasonStrong: root.lost || root.unsteady
        }

        // The slot's number.
        Rectangle {
            Layout.preferredWidth: cols.ring
            Layout.preferredHeight: cols.ring
            Layout.alignment: Qt.AlignVCenter
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: root.nobody ? Theme.line : Theme.ink
            Text {
                anchors.centerIn: parent
                text: root.number
                color: root.nobody ? Theme.mute : Theme.ink
                font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
            }
        }

        RouteWire {
            id: outWire
            Layout.fillWidth: true
            Layout.minimumWidth: cols.wireMin
            Layout.alignment: Qt.AlignVCenter
            look: root.goesOut && !root.nobody ? "solid" : "idle"
            reason: root.wordsOnWire ? root.outText : ""
        }

        // Where it goes out: the monitor and the desk channel.
        ColumnLayout {
            id: outCol
            Layout.preferredWidth: cols.outW
            Layout.maximumWidth: cols.outW
            Layout.alignment: Qt.AlignVCenter
            spacing: 4
            Text {
                Layout.fillWidth: true
                text: root.display.length > 0 ? root.display.replace(/・/g, "、") : qsTr("映像は出さない")
                elide: Text.ElideRight
                color: root.display.length > 0 ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(root.display.length > 0 ? 16 : 13); font.bold: root.display.length > 0
            }
            Text {
                Layout.fillWidth: true
                text: root.channelText.length > 0 ? qsTr("卓 ") + root.channelText.replace(/・/g, ", ") : qsTr("卓へ出さない")
                elide: Text.ElideRight
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {
                visible: !root.wordsOnWire && root.outText.length > 0
                Layout.fillWidth: true
                text: root.outText
                elide: Text.ElideRight
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {  // this slot's sound is also being written to a file
                visible: root.recording
                Layout.fillWidth: true
                text: qsTr("録音中")
                elide: Text.ElideRight
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }

        // The sound: a plain bar, its loudest point in dB, and the slot's gain and delay.
        ColumnLayout {
            Layout.preferredWidth: cols.meterW
            Layout.maximumWidth: cols.meterW
            Layout.alignment: Qt.AlignVCenter
            spacing: 6
            Text {
                visible: root.lost
                Layout.fillWidth: true
                text: qsTr("音が届いていません")
                elide: Text.ElideRight
                color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
            }
            RowLayout {
                visible: !root.lost
                Layout.fillWidth: true
                spacing: 8
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 6
                    color: Theme.groove
                    Accessible.role: Accessible.Indicator
                    Accessible.name: qsTr("音量メーター")
                    // Held: the meter still shows what arrives, greyed, since none of it goes out.
                    Rectangle {
                        height: parent.height
                        width: parent.width * Math.max(0, Math.min(1, root.level))
                        color: root.held ? Theme.mute : Theme.ink
                    }
                }
                Text {
                    Layout.preferredWidth: cols.numberW
                    horizontalAlignment: Text.AlignRight
                    // 0 on the scale is -60 dB or quieter: a dash rather than a made-up number.
                    text: root.held ? qsTr("音止め中") : root.level <= 0.001 ? "—"
                          : (root.level >= 1 ? "0" : "−" + Math.round(60 - root.level * 60))
                    elide: Text.ElideRight
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            Text {
                Layout.fillWidth: true
                text: (root.gainDb > 0 ? "+" : "") + root.gainDb.toFixed(1) + " dB　" + qsTr("遅延 ") + root.delayMs + " ms"
                elide: Text.ElideRight
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
            }
        }

        RowLayout {
            Layout.preferredWidth: cols.buttonsW
            Layout.maximumWidth: cols.buttonsW
            Layout.alignment: Qt.AlignVCenter
            spacing: 8
            Item { Layout.fillWidth: true }
            PlainButton {
                visible: app.playsAudio
                text: root.held ? qsTr("音止め中") : qsTr("音止め")
                strong: root.held
                textSize: 13
                implicitHeight: 32
                Accessible.name: root.held ? qsTr("枠") + root.number + qsTr("の音を戻す") : qsTr("枠") + root.number + qsTr("の音を止める")
                onClicked: app.setHeld(root.index, !root.held)
            }
            // The person is changed from the participant list on the right ("この枠へ"):
            // this selects the slot for it.
            PlainButton {
                text: qsTr("入れ替え")
                textSize: 13
                implicitHeight: 32
                enabled: !app.locked
                Accessible.name: qsTr("枠") + root.number + qsTr("に出す人を入れ替える（右の参加者一覧から選びます）")
                onClicked: root.choose()
            }
        }
    }
}
