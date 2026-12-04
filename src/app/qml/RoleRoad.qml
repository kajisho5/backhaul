import QtQuick
import QtQuick.Layouts
import Backhaul
import Backhaul.Video

// The road of a single-output role (one person, two people, the slide), drawn as on the
// all-in-one screen: who comes from Zoom on the left, this PC's slot in the middle, the monitor
// it goes out to on the right. Two people are two lanes that join into the one output.
// A stopped or unsteady stretch is drawn red or yellow, with the reason on it; nothing else
// has a colour. Under the road, a line says that this PC does not handle the sound.
ColumnLayout {
    id: root
    readonly property bool twoShot: app.role === "twoshot"
    readonly property bool slide: app.role === "slide"
    readonly property string outName: app.roleOutputChoice > 0 ? app.roleOutputChoices[app.roleOutputChoice] || "" : ""
    readonly property string intake: root.slide ? qsTr("受け取り　共有画面")
                                     : root.twoShot ? qsTr("受け取り　2人　各720pまで")
                                     : app.qualityAuto ? qsTr("受け取り　1人　1080pまで") : qsTr("受け取り　1人　720pまで")
    // Wide enough for the intake beside the output; otherwise it goes under the output's name.
    readonly property bool roomy: width >= Math.round(1000 * Theme.textScale)
    readonly property int nameW: Math.round(170 * Math.min(Theme.textScale, 1.2))
    readonly property int exitW: Math.round((root.twoShot ? 250 : 150) * Math.min(Theme.textScale, 1.2))
    readonly property int infoW: Math.round(170 * Theme.textScale)
    // About how long the line from Zoom is, worked out from the widths (not read from the line
    // itself, which would make the row lay itself out again and again).
    readonly property real arriveRoom: twoShot
        ? width - 40 - 32 - 60 - exitW - (Math.round(14 * Theme.textScale) + 16) - 112 - nameW - 34 - 44 - 64
        : (width - 40 - 112 - nameW - 34 - exitW - (roomy ? infoW + 16 : 0) - 80) / 2
    spacing: 0

    // ---- the heading of the columns ----
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(40, headLeft.implicitHeight + 16)
        Text {
            id: headLeft
            anchors.verticalCenter: parent.verticalCenter
            x: 20
            text: root.slide ? qsTr("Zoomの共有画面") : qsTr("Zoomの参加者")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            // Over the ring: halfway along the lines (one person), or just before the join (two).
            x: (root.twoShot ? exitAnchor.x - 16 - 60 - 16 - 44 - 16 - 17
                             : (20 + 112 + 16 + root.nameW + 16 + exitAnchor.x - 16) / 2) - width / 2
            visible: x > headLeft.x + headLeft.width + 16 && x + width < exitAnchor.x - 8
            text: qsTr("このPCの枠")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Text {
            id: exitHead
            anchors.verticalCenter: parent.verticalCenter
            x: exitAnchor.x
            text: qsTr("会場への出口")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
    }

    // ---- the road ----
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: road.implicitHeight + (root.twoShot ? 20 : 24)
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

        RowLayout {
            id: road
            anchors.fill: parent
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            spacing: 16

            // The lanes: one, or two (left and right) for the two-shot.
            GridLayout {
                id: lanes
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                columns: 1
                rowSpacing: 4
                Repeater {
                    model: app.slotList
                    delegate: RowLayout {
                        id: lane
                        required property int index
                        required property string number
                        required property string label
                        required property string zoomName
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
                        readonly property bool used: root.twoShot ? (index === app.twoShotLeft || index === app.twoShotRight) : index === app.roleRow
                        readonly property bool lost: state === "lost"
                        readonly property bool unsteady: state === "unstable"
                        readonly property bool nobody: zoomName.length === 0
                        readonly property string arriveWords: {
                            let words = []
                            if (lost) words.push(Theme.stateMark(state) + (isShare ? qsTr("共有停止") : qsTr("回線切れ")))
                            else if (unsteady) words.push(Theme.stateMark(state) + stateText)
                            else if (state === "camoff" || state === "mute") words.push(stateText)
                            if (alsoMuted && state !== "mute") words.push(qsTr("ミュート"))
                            return words.join("　")
                        }
                        readonly property string outWords: nobody ? ""
                            : videoOut === "freeze" ? qsTr("最後の画面で静止しています")
                            : videoOut === "card" ? qsTr("名前カードを出しています")
                            : videoOut === "image" ? qsTr("差し替え画像を出しています")
                            : videoOut === "black" ? qsTr("黒を出しています") : ""
                        readonly property bool wordsOnWire: !root.visible || root.arriveRoom >= Theme.px(12) * 8
                        visible: used
                        Layout.row: root.twoShot && index === app.twoShotRight ? 1 : 0
                        Layout.fillWidth: true
                        spacing: 16

                        Text {
                            visible: root.twoShot
                            Layout.preferredWidth: Math.round(14 * Theme.textScale)
                            text: lane.index === app.twoShotLeft ? qsTr("左") : qsTr("右")
                            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                        // The picture as it arrives, or what stands in for it.
                        Rectangle {
                            Layout.preferredWidth: 112
                            Layout.preferredHeight: 63
                            Layout.alignment: Qt.AlignVCenter
                            color: lane.videoOut === "card" ? Theme.panel : Theme.picture
                            clip: true
                            readonly property bool moving: lane.videoOut === "live" || lane.videoOut === "freeze"
                            Text {
                                visible: parent.moving && lane.isShare
                                anchors.centerIn: parent
                                text: qsTr("スライド")
                                color: Theme.dim; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
                            }
                            Canvas {  // a person's outline, until a picture arrives
                                visible: parent.moving && !lane.isShare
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
                                slot: lane.index
                                crop: lane.crop
                                rotation: lane.rotation
                            }
                            Image {
                                visible: lane.videoOut === "image"
                                anchors.fill: parent
                                source: lane.lossImageUrl
                                fillMode: Image.PreserveAspectFit
                                asynchronous: true
                                sourceSize.width: 224
                                sourceSize.height: 126
                            }
                            Text {
                                visible: lane.videoOut === "card"
                                anchors.centerIn: parent
                                width: parent.width - 12
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: lane.label
                                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                            }
                            Rectangle {  // gone: the last picture, darkened
                                visible: lane.lost
                                anchors.fill: parent
                                color: "#000000"
                                opacity: 0.5
                            }
                        }
                        ColumnLayout {
                            Layout.preferredWidth: root.nameW
                            Layout.maximumWidth: root.nameW
                            Layout.alignment: Qt.AlignVCenter
                            spacing: 4
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: !lane.nobody ? lane.zoomName : lane.isShare ? qsTr("共有なし") : qsTr("未選択")
                                color: !lane.nobody ? Theme.ink : Theme.mute
                                font.family: app.sansFamily; font.pixelSize: Theme.px(17); font.bold: true
                            }
                            Text {
                                visible: text.length > 0
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: lane.sizeText + (lane.detailText.length > 0 ? "　" + lane.detailText : "")
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                            }
                            // With a short line (a narrow window, big letters) the reason goes here
                            // instead of under the line, where it would break every two letters.
                            Text {
                                visible: !lane.wordsOnWire && lane.arriveWords.length > 0
                                Layout.fillWidth: true
                                wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
                                text: lane.arriveWords
                                color: Theme.stateInk(lane.state)
                                font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: lane.lost || lane.unsteady
                            }
                        }
                        RouteWire {
                            id: arriveWire
                            Layout.fillWidth: true
                            Layout.minimumWidth: 40
                            Layout.alignment: Qt.AlignVCenter
                            look: lane.lost ? "stop" : lane.unsteady ? "warn" : lane.nobody ? "idle" : "solid"
                            reason: lane.wordsOnWire ? lane.arriveWords : ""
                            reasonColor: Theme.stateInk(lane.state)
                            reasonStrong: lane.lost || lane.unsteady
                        }
                        Rectangle {
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                            Layout.alignment: Qt.AlignVCenter
                            radius: width / 2
                            color: "transparent"
                            border.width: 2
                            border.color: lane.nobody ? Theme.line : Theme.ink
                            Text {
                                anchors.centerIn: parent
                                text: lane.number
                                color: lane.nobody ? Theme.mute : Theme.ink
                                font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                            }
                        }
                        // One person: the line goes on to the output, with what goes out instead of the
                        // live picture. Two people: a short stub to where the two lanes join.
                        RouteWire {
                            Layout.fillWidth: !root.twoShot
                            Layout.preferredWidth: root.twoShot ? 44 : -1
                            Layout.minimumWidth: root.twoShot ? 44 : 40
                            Layout.alignment: Qt.AlignVCenter
                            look: lane.nobody ? "idle" : "solid"
                            reason: root.twoShot || !lane.wordsOnWire ? "" : lane.outWords
                        }
                    }
                }
            }

            // Two lanes join: a bar between them, then one line on to the output.
            Item {
                visible: root.twoShot
                Layout.preferredWidth: 60
                Layout.fillHeight: true
                Rectangle {
                    x: -16
                    y: lanes.y + lanes.height / 4
                    width: 2
                    height: lanes.height / 2
                    color: Theme.ink
                }
                Rectangle {
                    x: -16
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width + 16
                    height: 2
                    color: Theme.ink
                }
            }

            // Where it goes out.
            ColumnLayout {
                id: exitCol
                Layout.preferredWidth: root.exitW
                Layout.maximumWidth: root.exitW
                Layout.alignment: Qt.AlignVCenter
                spacing: 4
                Text {
                    Layout.fillWidth: true
                    wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
                    text: root.outName.length > 0 ? root.outName : qsTr("出力先を選んでいません")
                    color: root.outName.length > 0 ? Theme.ink : Theme.warn
                    font.family: app.sansFamily; font.pixelSize: Theme.px(root.outName.length > 0 ? 16 : 13); font.bold: true
                }
                Text {
                    visible: text.length > 0
                    Layout.fillWidth: true
                    wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
                    text: root.outName.length > 0 ? qsTr("出力中") + (root.twoShot ? qsTr("　左右に並べて1枚") : "")
                                                  : (root.twoShot ? qsTr("左右に並べて1枚") : "")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
                Text {
                    visible: !root.roomy || root.twoShot
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
                    text: root.intake
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            Text {
                visible: root.roomy && !root.twoShot
                Layout.preferredWidth: root.infoW
                Layout.alignment: Qt.AlignVCenter
                wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
                text: root.intake
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
        // Where the heading of the output column goes.
        Item { id: exitAnchor; x: road.x + exitCol.x; width: 1; height: 1 }
    }

    // ---- the sound ----
    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(44, noSound.implicitHeight + 20)
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            x: 20
            width: 112
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("音声")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        Text {
            id: noSound
            anchors.verticalCenter: parent.verticalCenter
            x: 148
            width: parent.width - x - 20
            wrapMode: root.visible ? Text.WordWrap : Text.NoWrap
            text: qsTr("このPCでは扱いません")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }
}
