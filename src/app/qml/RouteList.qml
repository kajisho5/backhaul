import QtQuick
import QtQuick.Layouts
import Backhaul
import Backhaul.Video

// The all-in-one role's wiring: every slot as a line from the Zoom participant through its
// number to the venue's outputs, and the return (venue -> Zoom) as a line the other way.
// See DESIGN.md. The settings of the selected line stay in the right column (Main.qml).
ColumnLayout {
    id: list
    // Whether the return line is the selected one, and what the return is doing (Main.qml).
    property bool returnPicked: false
    property string returnState: "off"
    signal slotPicked()
    signal returnChosen()
    spacing: 0

    // The width the lines have on the screen (the view's), to choose between the two sets of widths.
    property real room: width
    // The widths every line shares, so that the columns stand under each other. Where the
    // full widths would leave the lines short (a narrow window, big letters), the closer set is used.
    readonly property bool close: room < Math.round(1090 * Theme.textScale)
    readonly property QtObject cols: QtObject {
        readonly property int side: list.close ? 16 : 20
        readonly property int gap: list.close ? 12 : 16
        readonly property int thumbW: list.close ? 80 : 112
        readonly property int thumbH: list.close ? 45 : 63
        readonly property int ring: Math.round(34 * Theme.textScale)
        readonly property int wireMin: 48
        readonly property int nameW: Math.round((list.close ? 136 : 164) * Theme.textScale)
        readonly property int outW: Math.round((list.close ? 92 : 116) * Theme.textScale)
        readonly property int meterW: Math.round((list.close ? 100 : 140) * Theme.textScale)
        readonly property int numberW: Math.round(52 * Theme.textScale)
        // One button: the hold. The person is changed by picking the row, then "この枠へ" on the right.
        // Wide enough for the longer label on the return line, so its button is never cut.
        readonly property int buttonsW: Math.max(Math.round((list.close ? 84 : 92) * Theme.textScale),
                                                 Math.ceil(Math.max(stopLabel.advanceWidth, resumeLabel.advanceWidth)) + 24)
    }
    TextMetrics { id: stopLabel; font.family: app.sansFamily; font.pixelSize: Theme.px(13); text: qsTr("送信を止める") }
    TextMetrics { id: resumeLabel; font.family: app.sansFamily; font.pixelSize: Theme.px(13); text: qsTr("送信を再開する") }
    // The narrowest the lines can be before the view scrolls sideways.
    readonly property int minimumWidth: cols.side * 2 + cols.gap * 7 + cols.thumbW + cols.nameW + cols.wireMin * 2
                                        + cols.ring + cols.outW + cols.meterW + cols.buttonsW

    // Headings over the three parts of the line.
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: list.cols.side
        Layout.rightMargin: list.cols.side
        Layout.topMargin: 14
        Layout.bottomMargin: 8
        spacing: list.cols.gap
        Text {
            Layout.preferredWidth: list.cols.thumbW + list.cols.gap + list.cols.nameW
            text: qsTr("Zoomの参加者")
            elide: Text.ElideRight
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Item { Layout.fillWidth: true; Layout.minimumWidth: list.cols.wireMin }
        Text {
            Layout.preferredWidth: list.cols.ring
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("枠")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
        Item { Layout.fillWidth: true; Layout.minimumWidth: list.cols.wireMin }
        Text {
            Layout.preferredWidth: list.cols.outW + list.cols.gap * 2 + list.cols.meterW + list.cols.buttonsW
            text: qsTr("会場への出口")
            elide: Text.ElideRight
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }

    Repeater {
        model: app.slotList
        delegate: RouteRow {
            Layout.fillWidth: true
            cols: list.cols
            quiet: list.returnPicked
            onPicked: list.slotPicked()
        }
    }

    // The return: the venue's picture and sound going back to Zoom, drawn the other way.
    Item {
        id: back
        readonly property bool on: list.returnState !== "off"
        readonly property bool waitingInMeeting: list.returnState === "idle" && app.connected
        readonly property string words: list.returnState === "off" ? ""
            : list.returnState === "paused" ? qsTr("送信を止めています")
            : list.returnState === "noinput" ? "■ " + qsTr("入力なし")
            : list.returnState === "idle" ? (app.connected ? "▲ " + qsTr("まだ送れていません") : qsTr("会議に入っていません"))
            : ""
        readonly property string inputName: app.demo ? qsTr("サンプルUSBキャプチャー")
            : (returning.deviceNames[returning.deviceIndex] || qsTr("映像の入力を選んでいません"))
        readonly property string soundName: app.demo ? qsTr("サンプル音声機器") : (audio.micNames[audio.micIndex] || qsTr("使わない"))
        function choose() { list.returnChosen() }

        Layout.fillWidth: true
        implicitHeight: Math.max(list.cols.thumbH, backName.implicitHeight, backOut.implicitHeight) + 24
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Zoomへの返し ") + (back.on ? back.words : qsTr("返しは送らない設定です"))
        Accessible.onPressAction: back.choose()
        Keys.onReturnPressed: back.choose()
        Keys.onSpacePressed: back.choose()

        Rectangle { anchors.fill: parent; color: list.returnPicked ? Theme.panel : "transparent" }
        Rectangle { visible: back.activeFocus; anchors.fill: parent; color: "transparent"; border.width: 1; border.color: Theme.ink }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
        MouseArea { anchors.fill: parent; onClicked: { back.choose(); back.forceActiveFocus() } }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: list.cols.side
            anchors.rightMargin: list.cols.side
            spacing: list.cols.gap

            Rectangle {
                Layout.preferredWidth: list.cols.thumbW
                Layout.preferredHeight: list.cols.thumbH
                Layout.alignment: Qt.AlignVCenter
                color: back.on ? Theme.picture : "transparent"
                clip: true
                Text {
                    anchors.centerIn: parent
                    text: qsTr("Zoomへ")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
                FrameItem { anchors.fill: parent; slot: 1000; visible: back.on }
            }
            ColumnLayout {
                id: backName
                Layout.preferredWidth: list.cols.nameW
                Layout.maximumWidth: list.cols.nameW
                Layout.alignment: Qt.AlignVCenter
                spacing: 4
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Zoomへの返し")
                    elide: Text.ElideRight
                    color: back.on ? Theme.ink : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
                }
                Text {
                    Layout.fillWidth: true
                    text: !back.on ? qsTr("送らない設定")
                          : (app.returnAsShare ? qsTr("画面共有として") : qsTr("カメラとして"))
                            + (returning.inputText.length > 0 ? "　" + returning.inputText : "")
                    elide: Text.ElideRight
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            RouteWire {
                Layout.fillWidth: true
                Layout.minimumWidth: list.cols.wireMin
                Layout.alignment: Qt.AlignVCenter
                arrow: true
                look: !back.on ? "idle" : list.returnState === "noinput" ? "stop" : back.waitingInMeeting ? "warn"
                      : list.returnState === "sending" ? "solid" : "idle"
                reason: back.words
                reasonColor: list.returnState === "noinput" ? Theme.stop : back.waitingInMeeting ? Theme.warn : Theme.mute
                reasonStrong: list.returnState === "noinput" || back.waitingInMeeting
            }
            Rectangle {
                Layout.preferredWidth: list.cols.ring
                Layout.preferredHeight: list.cols.ring
                Layout.alignment: Qt.AlignVCenter
                radius: width / 2
                color: "transparent"
                border.width: 2
                border.color: back.on ? Theme.ink : Theme.line
                Text {
                    anchors.centerIn: parent
                    text: qsTr("返")
                    color: back.on ? Theme.ink : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
            }
            RouteWire {
                Layout.fillWidth: true
                Layout.minimumWidth: list.cols.wireMin
                Layout.alignment: Qt.AlignVCenter
                look: back.on ? "solid" : "idle"
            }
            ColumnLayout {
                id: backOut
                Layout.preferredWidth: list.cols.outW
                Layout.maximumWidth: list.cols.outW
                Layout.alignment: Qt.AlignVCenter
                spacing: 4
                Text {
                    Layout.fillWidth: true
                    text: back.inputName
                    elide: Text.ElideRight
                    color: back.on ? Theme.ink : Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: back.on
                }
                Text {
                    Layout.fillWidth: true
                    text: back.soundName
                    elide: Text.ElideRight
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            RowLayout {
                Layout.preferredWidth: list.cols.meterW
                Layout.maximumWidth: list.cols.meterW
                Layout.alignment: Qt.AlignVCenter
                spacing: 8
                readonly property real level: Math.max(audio.micLevels[0], audio.micLevels[1])
                opacity: back.on ? 1 : 0
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 6
                    color: Theme.groove
                    Accessible.role: Accessible.Indicator
                    Accessible.name: qsTr("送る音のメーター")
                    Rectangle { height: parent.height; width: parent.width * Math.max(0, Math.min(1, parent.parent.level)); color: Theme.ink }
                }
                Text {
                    Layout.preferredWidth: list.cols.numberW
                    horizontalAlignment: Text.AlignRight
                    text: parent.level <= 0.001 ? "—" : (parent.level >= 1 ? "0" : "−" + Math.round(60 - parent.level * 60))
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                }
            }
            RowLayout {
                Layout.preferredWidth: list.cols.buttonsW
                Layout.maximumWidth: list.cols.buttonsW
                Layout.alignment: Qt.AlignVCenter
                Item { Layout.fillWidth: true }
                PlainButton {
                    visible: back.on
                    text: returning.paused ? qsTr("送信を再開する") : qsTr("送信を止める")
                    textSize: 13
                    implicitHeight: 32
                    onClicked: returning.paused = !returning.paused
                }
            }
        }
    }
}
