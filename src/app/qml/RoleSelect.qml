import QtQuick
import QtQuick.Layouts
import Backhaul

// "What is this PC for?" Shown on the first start and from the top bar.
// The whole system is drawn once, a row per role: which stretch of the road from Zoom to the
// venue (or back) this PC carries. The all-in-one role at the bottom gathers every road above.
Rectangle {
    id: root
    signal closed()
    color: Theme.bg

    readonly property var roles: [
        { key: "camera", title: qsTr("カメラ（1人）"), text: qsTr("1人の映像を、つないだモニターへ全画面で出す"), left: qsTr("参加者1人の映像"), exit: "HDMI", exitNote: qsTr("モニター"), a: qsTr("受け取り　1人　最大1080p"), b: qsTr("音声　扱わない") },
        { key: "twoshot", title: qsTr("2ショット"), text: qsTr("2人を左右に並べて、1枚の映像で出す"), left: qsTr("参加者2人の映像"), exit: "HDMI", exitNote: qsTr("モニター"), a: qsTr("受け取り　2人　各720p"), b: qsTr("音声　扱わない") },
        { key: "slide", title: qsTr("スライド"), text: qsTr("共有されている画面を全画面で出す"), left: qsTr("共有画面"), exit: "HDMI", exitNote: qsTr("モニター"), a: qsTr("受け取り　共有画面"), b: qsTr("音声　扱わない") },
        { key: "audio", title: qsTr("音声"), text: qsTr("Zoomの声を卓へ出し、卓のマイナスワンをZoomへ送る"), left: qsTr("参加者の声") + "\n" + qsTr("Zoomへ"), exit: qsTr("卓 ch"), exitNote: qsTr("卓のマイナスワン"), a: qsTr("映像　扱わない"), b: qsTr("音声　受けはこのPCだけ") },
        { key: "return", title: qsTr("返し（映像と音声）"), text: qsTr("スイッチャーの出力をZoomへ送る。カメラとしても、画面共有としても送れる"), left: qsTr("Zoomへ"), exit: qsTr("スイッチャー"), exitNote: qsTr("音も送れます（選べる）"), a: qsTr("送り　カメラ／画面共有"), b: qsTr("音声　送りだけ（選べる）") },
        { key: "all", title: qsTr("1台でぜんぶ"), text: qsTr("枠を並べて、映像も音もこの1台で扱う"), left: "", exit: "", exitNote: "", a: qsTr("受け取り　人数に合わせて自動"), b: qsTr("音声　扱う") }
    ]
    // The widths of the columns, shared by the heading and the rows.
    readonly property int titleW: Math.round(330 * Math.min(Theme.textScale, 1.15))
    readonly property int leftW: Math.round(120 * Theme.textScale)
    readonly property int exitW: Math.round(160 * Theme.textScale)
    readonly property int specW: Math.round(200 * Theme.textScale)
    readonly property int gap: 40

    Rectangle {
        id: head
        width: parent.width
        height: 48
        color: Theme.bg
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            x: 16
            text: "backhaul"; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
        }
        PlainButton {
            visible: app.role.length > 0
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: 16
            text: qsTr("変えずに戻る")
            textSize: 13
            implicitHeight: 32
            onClicked: root.closed()
        }
    }

    Flickable {
        id: view
        anchors.top: head.bottom
        anchors.bottom: parent.bottom
        width: parent.width
        contentHeight: page.implicitHeight + 100
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        ColumnLayout {
            id: page
            x: 56; y: 44
            width: view.width - 112
            spacing: 0

            Text { text: qsTr("このPCの役割"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(26); font.bold: true }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 8
                wrapMode: Text.WordWrap
                text: qsTr("PCごとに1つ選びます。会議に入っていない間は、上のバーからいつでも変えられます。Zoomの声を会場へ出すPCは、会議の中で1台だけにしてください。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
            }

            // ---- the heading of the columns ----
            Item {
                Layout.fillWidth: true
                Layout.topMargin: 30
                Layout.preferredHeight: headRow.implicitHeight + 10
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                RowLayout {
                    id: headRow
                    x: 24
                    width: parent.width - 48
                    spacing: root.gap
                    Text { Layout.preferredWidth: root.titleW; text: qsTr("役割"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        Text { Layout.preferredWidth: root.leftW; elide: Text.ElideRight; text: qsTr("Zoom側"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                        Text { Layout.fillWidth: true; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: qsTr("このPC"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                        Text { Layout.preferredWidth: root.exitW; leftPadding: 14; elide: Text.ElideRight; text: qsTr("会場側"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                    }
                    Text { Layout.preferredWidth: root.specW; elide: Text.ElideRight; text: qsTr("受け取りと音声"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                    Item { Layout.preferredWidth: 24 }
                }
            }

            Repeater {
                model: root.roles
                delegate: Rectangle {
                    id: card
                    required property int index
                    required property var modelData
                    readonly property bool current: app.role === modelData.key
                    readonly property bool gathers: modelData.key === "all"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(108, row.implicitHeight + 36)
                    color: current || area.pressed ? Theme.panel : "transparent"
                    activeFocusOnTab: true

                    function choose() {
                        app.role = modelData.key
                        root.closed()
                    }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.title + "。" + modelData.text + (current ? qsTr("。今の役割") : "")
                    Accessible.onPressAction: choose()
                    Keys.onReturnPressed: choose()
                    Keys.onSpacePressed: choose()

                    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                    // The current role, and the keyboard's place: a frame around the row.
                    Rectangle {
                        visible: card.current || card.activeFocus
                        anchors.fill: parent
                        color: "transparent"
                        border.width: 2
                        border.color: Theme.ink
                        z: 2
                    }

                    RowLayout {
                        id: row
                        x: 24
                        width: parent.width - 48
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: root.gap

                        ColumnLayout {
                            Layout.preferredWidth: root.titleW
                            Layout.maximumWidth: root.titleW
                            spacing: 6
                            Flow {
                                Layout.fillWidth: true
                                spacing: 14
                                Text { text: card.modelData.title; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true }
                                Text {
                                    visible: card.current
                                    height: Math.max(implicitHeight, Theme.px(20) * 1.25)
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("今の役割")
                                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                lineHeight: 1.2
                                text: card.modelData.text
                                color: Theme.ink; opacity: 0.85
                                font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                            }
                        }

                        // The stretch of the road this role carries.
                        Text {
                            visible: card.gathers
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("上の5本の道を、ぜんぶこの1台で受け持ちます")
                            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                        }
                        RowLayout {
                            visible: !card.gathers
                            Layout.fillWidth: true
                            spacing: 0
                            Text {
                                Layout.preferredWidth: root.leftW
                                Layout.maximumWidth: root.leftW
                                wrapMode: Text.WordWrap
                                lineHeight: card.modelData.key === "audio" ? 1.8 : 1.0
                                text: card.modelData.left
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                            }
                            Canvas {
                                id: road
                                Layout.fillWidth: true
                                Layout.preferredHeight: 76
                                property string kind: card.modelData.key
                                property color ink: Theme.ink
                                property color ground: card.color === Theme.panel ? Theme.panel : Theme.bg
                                property string family: app.sansFamily
                                property real scale: Theme.textScale
                                onInkChanged: requestPaint()
                                onGroundChanged: requestPaint()
                                onWidthChanged: requestPaint()
                                onScaleChanged: requestPaint()
                                function ring(g, x, y, r, t) {
                                    g.beginPath(); g.arc(x, y, r, 0, Math.PI * 2)
                                    g.fillStyle = ground; g.fill()
                                    g.lineWidth = 2; g.strokeStyle = ink; g.stroke()
                                    g.fillStyle = ink
                                    g.font = "bold " + Math.round(Math.min(r, 13 * scale)) + "px '" + family + "'"
                                    g.textAlign = "center"; g.textBaseline = "middle"
                                    g.fillText(t, x, y + 1)
                                }
                                function line(g, x1, x2, y) {
                                    g.beginPath(); g.moveTo(x1, y); g.lineTo(x2, y)
                                    g.lineWidth = 2; g.strokeStyle = ink; g.stroke()
                                }
                                function arrow(g, x, y) {  // a head pointing left, towards Zoom
                                    g.beginPath(); g.moveTo(x, y); g.lineTo(x + 10, y - 5); g.lineTo(x + 10, y + 5); g.closePath()
                                    g.fillStyle = ink; g.fill()
                                }
                                onPaint: {
                                    const g = getContext("2d")
                                    g.reset()
                                    const w = width, mid = height / 2, cx = w / 2
                                    if (kind === "twoshot") {
                                        const a = mid - 19, b = mid + 19, jx = cx + 40
                                        line(g, 0, jx, a); line(g, 0, jx, b)
                                        g.beginPath(); g.moveTo(jx, a); g.lineTo(jx, b); g.lineWidth = 2; g.strokeStyle = ink; g.stroke()
                                        line(g, jx, w, mid)
                                        ring(g, cx, a, 13, "1"); ring(g, cx, b, 13, "2")
                                    } else if (kind === "audio") {
                                        line(g, 0, w, mid - 8)
                                        line(g, 10, w, mid + 8); arrow(g, 0, mid + 8)
                                        ring(g, cx, mid, 17, qsTr("音"))
                                    } else if (kind === "return") {
                                        line(g, 10, w, mid); arrow(g, 0, mid)
                                        ring(g, cx, mid, 17, qsTr("返"))
                                    } else {
                                        line(g, 0, w, mid)
                                        ring(g, cx, mid, 17, kind === "slide" ? "S" : "1")
                                    }
                                }
                            }
                            ColumnLayout {
                                Layout.preferredWidth: root.exitW
                                Layout.maximumWidth: root.exitW
                                spacing: 3
                                Text { Layout.fillWidth: true; Layout.leftMargin: 14; elide: Text.ElideRight; text: card.modelData.exit; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
                                Text { Layout.fillWidth: true; Layout.leftMargin: 14; wrapMode: Text.WordWrap; text: card.modelData.exitNote; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                            }
                        }

                        ColumnLayout {
                            Layout.preferredWidth: root.specW
                            Layout.maximumWidth: root.specW
                            spacing: 6
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: card.modelData.a; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: card.modelData.b; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                        }
                        Item { Layout.preferredWidth: 24 }
                    }

                    // On the right, every road above runs down into the all-in-one row.
                    Item {
                        x: row.x + row.width - 24
                        width: 24
                        height: parent.height
                        Rectangle {  // the stub from this row
                            visible: !card.gathers
                            y: parent.height / 2 - 1
                            width: 24; height: 2
                            color: Theme.line
                        }
                        Rectangle {  // the line down the side
                            x: 22
                            width: 2
                            height: card.gathers ? parent.height / 2 + 1 : parent.height
                            color: card.gathers ? Theme.ink : Theme.line
                        }
                        Rectangle {  // into the all-in-one row
                            visible: card.gathers
                            y: parent.height / 2 - 1
                            width: 24; height: 2
                            color: Theme.ink
                        }
                        Canvas {
                            visible: card.gathers
                            x: -2; y: parent.height / 2 - 6
                            width: 10; height: 12
                            property color fill: Theme.ink
                            onFillChanged: requestPaint()
                            onPaint: {
                                const g = getContext("2d")
                                g.reset()
                                g.fillStyle = fill
                                g.beginPath(); g.moveTo(0, 6); g.lineTo(9, 0); g.lineTo(9, 12); g.closePath(); g.fill()
                            }
                        }
                    }
                    MouseArea { id: area; anchors.fill: parent; onClicked: card.choose() }
                }
            }
        }
    }
}
