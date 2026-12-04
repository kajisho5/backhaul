import QtQuick
import QtQuick.Layouts
import Backhaul

// The top line of the operator screen: the name, the three menus, what is going on
// (meeting, line, sound) and the big show lock. The menus open in MenuLayer (Main.qml).
Rectangle {
    id: bar
    // A menu title was pressed or hovered. `x` is where its list should start, in the window.
    signal menuRequested(string name, real x)
    // The menu that is open, "" for none (set by Main.qml).
    property string openMenu: ""
    readonly property var menus: [
        { key: "file", title: qsTr("ファイル(F)"), seq: "Alt+F" },
        { key: "settings", title: qsTr("設定(S)"), seq: "Alt+S" },
        { key: "help", title: qsTr("ヘルプ(H)"), seq: "Alt+H" }
    ]
    // Opens the menu at `index` (the Alt keys come here).
    function openAt(index) {
        const t = titles.itemAt(index)
        if (t && !t.shut) t.open()
    }
    // A narrow window (or big letters): what can be left out is left out, so that the state
    // and the lock always stay on the screen.
    readonly property bool tight: width < Math.round(1180 * Theme.textScale)
    // The demo picture shows a good line.
    readonly property string lineState: app.demo ? "good" : meeting.line
    // The counts of stopped and unsteady slots, in every role that shows slots. A single-output
    // role counts only the slots it puts out; the all-in-one and the sound role count them all.
    readonly property bool slotCounts: app.role.length > 0 && app.role !== "return"
    readonly property var countedRows: app.role === "camera" || app.role === "slide" ? [app.roleRow]
                                       : app.role === "twoshot" ? [app.twoShotLeft, app.twoShotRight] : null
    // The totals are read first so that a change of any slot's state asks again.
    readonly property int stopped: {
        const all = app.slotList.stoppedCount + app.slotList.unsteadyCount
        return countedRows === null ? app.slotList.stoppedCount : (all >= 0 ? app.slotList.stoppedAmong(countedRows) : 0)
    }
    readonly property int unsteady: {
        const all = app.slotList.stoppedCount + app.slotList.unsteadyCount
        return countedRows === null ? app.slotList.unsteadyCount : (all >= 0 ? app.slotList.unsteadyAmong(countedRows) : 0)
    }
    // The return role: a device of the return has stopped or cannot be used (its screen says which).
    readonly property bool returnStopped: app.role === "return"
        && (returning.problem.length > 0 || audio.micProblem.length > 0 || (app.audioAsio && audio.problem.length > 0))
    // Short of room for the counts in words: the shape and the number only.
    readonly property bool shortCounts: width < Math.round(1380 * Theme.textScale)
    color: Theme.bg
    implicitHeight: Math.max(52, row.implicitHeight + 12)

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 6

        Text {
            visible: !bar.tight
            Layout.rightMargin: 14
            text: "backhaul"; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
        }

        Row {
            Accessible.role: Accessible.MenuBar
            Accessible.name: qsTr("メニュー")
            Repeater {
                id: titles
                model: bar.menus
                delegate: Rectangle {
                    id: title
                    required property var modelData
                    readonly property bool on: bar.openMenu === modelData.key
                    // A menu whose every entry is shut (the lock) is dimmed; the file menu keeps the log.
                    readonly property bool shut: modelData.key === "settings" && app.locked
                    width: label.implicitWidth + (bar.tight ? 20 : 28)
                    height: Theme.press(36)
                    color: on ? Theme.control : (area.containsMouse && !shut ? Theme.panel : "transparent")
                    activeFocusOnTab: true
                    opacity: shut ? Theme.dimOpacity : 1.0
                    border.width: activeFocus ? 1 : 0
                    border.color: Theme.ink
                    Accessible.role: Accessible.MenuItem
                    Accessible.name: modelData.title + (shut ? qsTr("。ロック中は開けません") : "")
                                     + (modelData.key === "help" && updateDot.visible ? qsTr("（新しいバージョンがあります）") : "")
                    function open() { bar.menuRequested(modelData.key, mapToItem(null, 0, 0).x) }
                    Keys.onReturnPressed: open()
                    Keys.onSpacePressed: open()
                    Keys.onDownPressed: open()
                    Text {
                        id: label
                        anchors.centerIn: parent
                        text: bar.tight ? title.modelData.title.replace(/\(.\)/, "") : title.modelData.title
                        color: Theme.ink
                        font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                    }
                    // A newer version is waiting: said on the Help menu, whose "check for updates" is there.
                    Rectangle {
                        id: updateDot
                        visible: title.modelData.key === "help" && updates.status === "available" && !meeting.busy
                        anchors.right: parent.right; anchors.top: parent.top
                        anchors.rightMargin: 5; anchors.topMargin: 6
                        width: 8; height: 8
                        color: Theme.ink
                    }
                    MouseArea {
                        id: area
                        anchors.fill: parent
                        hoverEnabled: true
                        // With a menu already open, moving over another title opens that one.
                        onEntered: if (bar.openMenu.length > 0 && !title.shut) title.open()
                        onClicked: if (!title.shut) { if (title.on) bar.menuRequested("", 0); else title.open() }
                    }
                }
            }
        }
        // Alt+letter opens a menu (the letter in the title).
        Repeater {
            model: bar.menus
            delegate: Item {
                required property int index
                required property var modelData
                Shortcut {
                    sequence: modelData.seq
                    context: Qt.ApplicationShortcut
                    enabled: bar.visible
                    onActivated: bar.openAt(index)
                }
            }
        }

        // What is going on. This part gives way when the window is narrow; the controls to
        // its right always stay on the screen.
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0  // without this the texts inside would push the controls off the screen
            Layout.preferredWidth: 0
            Layout.leftMargin: 12
            spacing: 14
            clip: true
            Text {
                visible: app.locked && !bar.tight
                text: qsTr("[ロック中]")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                Layout.fillWidth: app.notice.length === 0
                Layout.maximumWidth: implicitWidth
                elide: Text.ElideRight
                text: app.meetingName
                visible: text.length > 0
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            // The slots that need a hand, by shape, words and colour; nothing coloured while all is well.
            Text {
                visible: bar.slotCounts && bar.stopped > 0
                // Where the bar is short, the shape and the number only (the words stay for screen readers).
                text: "■ " + (bar.shortCounts ? "" : qsTr("止まっている枠") + " ") + bar.stopped
                Accessible.name: qsTr("止まっている枠") + " " + bar.stopped
                color: Theme.stop
                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
            Text {
                visible: bar.slotCounts && bar.unsteady > 0
                text: "▲ " + (bar.shortCounts ? "" : qsTr("不安定な枠") + " ") + bar.unsteady
                Accessible.name: qsTr("不安定な枠") + " " + bar.unsteady
                color: Theme.warn
                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
            Text {
                visible: bar.slotCounts && app.connected && bar.stopped === 0 && bar.unsteady === 0 && !bar.tight
                text: qsTr("止まっている枠はありません")
                color: Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                visible: bar.returnStopped
                text: "■ " + (bar.shortCounts ? qsTr("返し") : qsTr("返しが止まっています"))
                Accessible.name: qsTr("返しが止まっています")
                color: Theme.stop
                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: app.notice
                color: Theme.stop
                font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
            }
        }

        // The state: always at the right end, large enough to read from a seat away.
        RowLayout {
            spacing: 6
            Text {
                text: app.connected ? qsTr("接続中") : meeting.rejoining ? "■ " + qsTr("切断") : qsTr("未接続")
                color: app.connected ? Theme.ink : meeting.rejoining ? Theme.stop : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
            }
            Text { text: app.elapsed; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(15); visible: app.connected }
        }
        // This PC's own line, while in the meeting.
        Rectangle { visible: stateLine.visible; Layout.leftMargin: 8; Layout.rightMargin: 8; Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line }
        RowLayout {
            id: stateLine
            spacing: 6
            visible: bar.lineState.length > 0
            Text { text: qsTr("回線"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
            Text {
                text: bar.lineState === "good" ? qsTr("良好") : bar.lineState === "fair" ? "▲ " + qsTr("注意") : "■ " + qsTr("不良")
                color: bar.lineState === "good" ? Theme.ink : bar.lineState === "fair" ? Theme.warn : Theme.stop
                font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
            }
        }
        Rectangle { visible: stateAudio.visible; Layout.leftMargin: 8; Layout.rightMargin: 8; Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line }
        RowLayout {
            id: stateAudio
            spacing: 6
            visible: app.audioDevice.length > 0 && (app.role === "all" || app.role === "audio")
            Text { text: qsTr("音声"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
            Text {
                visible: !bar.tight
                Layout.maximumWidth: Math.round(150 * Theme.textScale)
                elide: Text.ElideRight
                text: app.audioDevice; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
            Text {
                text: audio.onSpare ? "▲ " + qsTr("予備") : app.audioOk ? qsTr("正常") : "■ " + qsTr("停止")
                color: audio.onSpare ? Theme.warn : app.audioOk ? Theme.ink : Theme.stop
                font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
            }
        }

        // The show lock. One press locks; unlocking takes a press held for a second, so that
        // a slip of the hand does not undo it. A short press while locked says how, for two seconds.
        PlainButton {
            id: lockButton
            Layout.leftMargin: 10
            Layout.preferredWidth: Math.max(implicitWidth, bar.tight ? 0 : Math.round(150 * Theme.textScale))
            text: !app.locked ? qsTr("本番ロック") : hint.running ? qsTr("長押しで解除") : qsTr("ロック中")
            strong: app.locked
            textSize: 15
            implicitHeight: 40
            property int held: 0  // key repeats counted while Return or Space stays down
            Timer { id: hint; interval: 2000 }
            Accessible.name: app.locked ? qsTr("ロック中。1秒長押しで解除") : qsTr("本番ロックをかける")
            Accessible.onPressAction: app.locked = !app.locked  // asked for on purpose by a screen reader
            onClicked: if (!app.locked) app.locked = true
            Keys.onPressed: (event) => {
                if (!app.locked || (event.key !== Qt.Key_Return && event.key !== Qt.Key_Space)) return
                if (!event.isAutoRepeat) hint.restart()
                held = event.isAutoRepeat ? held + 1 : 0
                if (held >= 20) { held = 0; app.locked = false }
                event.accepted = true
            }
            MouseArea {
                anchors.fill: parent
                enabled: app.locked
                pressAndHoldInterval: 1000
                onClicked: hint.restart()
                onPressAndHold: { hint.stop(); app.locked = false }
            }
        }
    }
}
