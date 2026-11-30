import QtQuick
import Backhaul
import Backhaul.Video

// What one monitor shows full screen: the live picture, the last picture, the name card, or black.
Rectangle {
    id: root
    property int slotRow: -1
    // Fill the area and cut what does not fit (two-shot halves); slides keep their own setting.
    property bool fill: false
    // Output windows hide the mouse pointer; previews on the operator screen do not.
    property bool hideCursor: true
    // Shown where the picture will be while none has arrived (previews only).
    property string placeholder: ""
    color: "black"

    Repeater {
        model: app.slotList
        delegate: Item {
            id: one
            required property int index
            required property string number
            required property string label
            required property string videoOut
            required property string lossImageUrl
            required property bool crop
            required property int rotation
            required property bool isShare
            required property string state
            anchors.fill: parent
            visible: index === root.slotRow

            Text {
                visible: root.placeholder.length > 0 && (one.videoOut === "live" || one.videoOut === "freeze")
                anchors.centerIn: parent
                text: one.videoOut === "freeze" ? qsTr("静止") : root.placeholder
                color: Theme.dim
                font.family: app.sansFamily; font.pixelSize: 13; font.letterSpacing: 1.5
            }
            FrameItem {
                anchors.fill: parent
                visible: one.videoOut === "live" || one.videoOut === "freeze"
                slot: one.index
                crop: one.crop || root.fill
                rotation: one.rotation
            }
            // The sharer's pointer, as a white arrow with a black edge over the slide (#61).
            // Over the picture only: the picture, and so a snapshot, stays as it arrived.
            CursorItem {
                id: pointer
                anchors.fill: parent
                slot: one.index
                crop: one.crop || root.fill
                rotation: one.rotation
                active: one.isShare && app.shareCursor && one.videoOut === "live"
                clip: true
                Canvas {
                    id: arrow
                    readonly property real edge: Math.max(1, pointer.arrowSize * 0.06)
                    visible: pointer.shown && pointer.arrowSize > 0
                    x: pointer.tipX - edge
                    y: pointer.tipY - edge
                    width: Math.ceil(pointer.arrowSize * 0.6 + edge * 2)
                    height: Math.ceil(pointer.arrowSize + edge * 2)
                    onWidthChanged: requestPaint()
                    onHeightChanged: requestPaint()
                    onPaint: {
                        const g = getContext("2d")
                        g.reset()
                        const s = pointer.arrowSize
                        if (s <= 0) return
                        // The usual pointer, its tip at the top left; one shape always (the shape does not come).
                        const p = [[0, 0], [0, 0.78], [0.2, 0.62], [0.33, 0.92], [0.45, 0.87], [0.32, 0.58], [0.56, 0.58]]
                        g.beginPath()
                        for (let i = 0; i < p.length; ++i) {
                            const px = edge + p[i][0] * s, py = edge + p[i][1] * s
                            if (i === 0) g.moveTo(px, py); else g.lineTo(px, py)
                        }
                        g.closePath()
                        g.lineJoin = "round"
                        g.lineWidth = edge
                        g.strokeStyle = "#000000"
                        g.fillStyle = "#ffffff"
                        g.fill()
                        g.stroke()
                    }
                }
            }
            // Before there is anything to show (nobody has shared yet, or the person is not in
            // the meeting yet): a thin frame that shows the picture's edges, the output's name,
            // and that it is waiting. Lets the switcher see which input this is.
            Item {
                id: standby
                // The slide output has a word of its own; a person's output shows that person's name.
                readonly property string word: one.isShare ? app.standbyText : one.label
                readonly property int wordSize: Math.max(10, Math.round(one.height * 0.065))
                readonly property int noteSize: Math.max(8, Math.round(one.height * 0.032))
                readonly property int edge: Math.round(one.height * 0.075)
                anchors.fill: parent
                visible: one.state === "unassigned" && word.length > 0
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: Math.round(one.height * 0.035)
                    color: "transparent"
                    border.width: Math.max(1, Math.round(one.height / 540))
                    border.color: "#3a3e44"
                }
                Text {
                    x: standby.edge
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Math.round(one.height * 0.065)
                    width: Math.max(0, one.width - standby.edge * 2 - waiting.width - one.height * 0.04)
                    elide: Text.ElideRight
                    text: standby.word
                    color: Theme.ink
                    font.family: one.isShare ? app.monoFamily : app.sansFamily
                    font.pixelSize: standby.wordSize
                    font.bold: true
                    font.letterSpacing: one.isShare ? standby.wordSize * 0.16 : 0
                }
                Text {
                    id: waiting
                    anchors.right: parent.right
                    anchors.rightMargin: standby.edge
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: standby.edge
                    text: one.isShare ? "WAITING FOR SHARE" : "WAITING"
                    color: Theme.mute
                    font.family: app.monoFamily
                    font.pixelSize: standby.noteSize
                    font.letterSpacing: standby.noteSize * 0.08
                }
            }
            Image {
                anchors.fill: parent
                visible: one.videoOut === "image"
                source: one.lossImageUrl
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: 1920
                sourceSize.height: 1080
            }
            Rectangle {
                anchors.fill: parent
                visible: one.videoOut === "card"
                color: "#1c1f23"
                Column {
                    anchors.centerIn: parent
                    spacing: root.height * 0.045
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: root.width * 0.22
                        height: width
                        radius: width / 2
                        color: "#34383e"
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.min(implicitWidth, root.width * 0.9)
                        elide: Text.ElideRight
                        text: one.label
                        color: Theme.ink
                        font.family: app.sansFamily
                        font.pixelSize: Math.max(12, root.height * 0.1)
                        font.bold: true
                    }
                }
            }

            // Colour bars at 75 % with the slot's number and name below, over everything else.
            Item {
                id: bars
                anchors.fill: parent
                visible: app.testPicture
                readonly property var colours: ["#bfbfbf", "#bfbf00", "#00bfbf", "#00bf00", "#bf00bf", "#bf0000", "#0000bf"]
                Row {
                    width: parent.width
                    height: Math.round(parent.height * 0.67)
                    Repeater {
                        model: bars.colours
                        Rectangle {
                            required property int index
                            required property string modelData
                            // The last bar takes what rounding leaves, so the row ends at the edge.
                            width: index < bars.colours.length - 1 ? Math.floor(bars.width / bars.colours.length)
                                   : bars.width - Math.floor(bars.width / bars.colours.length) * (bars.colours.length - 1)
                            height: parent.height
                            color: modelData
                        }
                    }
                }
                Rectangle {
                    y: Math.round(parent.height * 0.67)
                    width: parent.width
                    height: parent.height - y
                    color: "black"
                    Rectangle {  // full white, for checking the top of the range
                        width: Math.floor(bars.width / bars.colours.length)
                        height: parent.height
                        color: "white"
                    }
                    Column {
                        x: Math.floor(bars.width / bars.colours.length) + Math.round(bars.height * 0.05)
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: Math.round(bars.height * 0.015)
                        Text {
                            width: bars.width - parent.x - Math.round(bars.height * 0.05)
                            elide: Text.ElideRight
                            text: (one.isShare ? qsTr("スライド") : qsTr("枠 ") + one.number) + "　" + one.label
                            color: "white"
                            font.family: app.sansFamily; font.pixelSize: Math.max(12, Math.round(bars.height * 0.085)); font.bold: true
                        }
                        Text {
                            text: qsTr("backhaul　テスト映像")
                            color: "#9a9fa6"
                            font.family: app.sansFamily; font.pixelSize: Math.max(9, Math.round(bars.height * 0.035))
                        }
                    }
                }
            }

            // The slot's number and name, for a few seconds after the operator asked (F2).
            // Drawn in the window only: nothing here reaches the Zoom return or a recording,
            // and it is not there unless asked for. The colour bars say the same already.
            Rectangle {
                id: tag
                readonly property int unit: Math.max(8, Math.round(one.height * 0.034))
                visible: app.tagsVisible && !app.testPicture
                x: Math.round(one.height * 0.04)
                y: x
                width: Math.min(tagRow.implicitWidth + unit * 1.6, one.width - x * 2)
                height: tagRow.implicitHeight + unit
                color: "#d9000000"
                border.width: Math.max(1, Math.round(one.height / 540))
                border.color: "#ffffff"
                Row {
                    id: tagRow
                    anchors.verticalCenter: parent.verticalCenter
                    x: tag.unit * 0.8
                    spacing: tag.unit * 0.7
                    Rectangle {
                        width: Math.max(numberText.implicitWidth + tag.unit, numberText.implicitHeight)
                        height: numberText.implicitHeight
                        color: "#ffffff"
                        Text {
                            id: numberText
                            anchors.centerIn: parent
                            text: one.number
                            color: "#000000"
                            font.family: app.monoFamily; font.pixelSize: tag.unit * 2.4; font.bold: true
                        }
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, Math.max(0, one.width - tag.x * 2 - tag.unit * 3 - numberText.implicitWidth * 1.5))
                        elide: Text.ElideRight
                        text: one.label
                        color: "#ffffff"
                        font.family: app.sansFamily; font.pixelSize: tag.unit * 2; font.bold: true
                    }
                }
            }
        }
    }
    MouseArea { anchors.fill: parent; visible: root.hideCursor; cursorShape: Qt.BlankCursor; acceptedButtons: Qt.NoButton }
}
