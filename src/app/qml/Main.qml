import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import QtQml
import Backhaul

Window {
    id: win
    // The all-in-one role: whether the return tile (not a slot) is the selected one.
    property bool returnPicked: false
    // What the return is doing: "off" | "paused" | "sending" | "noinput" | "idle".
    readonly property bool returnSending: app.demo ? app.returnVideoOk : (meeting.sendingVideo || meeting.sendingAudio)
    readonly property string returnState: !app.sendsVideo ? "off"
        : returning.paused ? "paused"
        : returnSending ? "sending"
        : (!app.demo && returning.deviceIndex === 0 && audio.micIndex === 0) ? "noinput" : "idle"
    width: 1440
    height: 900
    minimumWidth: 1024
    minimumHeight: 640
    visible: true
    title: "backhaul"
    color: Theme.bg

    // The display settings reach every screen through Theme.
    Binding { target: Theme; property: "textScale"; value: app.textScale }
    Binding { target: Theme; property: "highContrast"; value: app.highContrast }
    Binding { target: Theme; property: "touch"; value: app.touchMode }
    // The keys of the menu bar's entries (Ctrl+O, ... and F2, which puts each output's number
    // and name on it for a few seconds: AppState::flashTags). They are shut when the entry is
    // shut (the show lock, a meeting). F2 works from any of the program's windows, the outputs
    // included; the others only while the operator screen is the one in front.
    Instantiator {
        model: Object.keys(menuState.keys)
        delegate: Shortcut {
            required property string modelData
            sequence: menuState.keys[modelData]
            context: Qt.ApplicationShortcut
            enabled: menuState.enabled[modelData] === true && (modelData === "strip.numbers" || operatorShown)
            onActivated: win.runMenu(modelData)
        }
    }

    // Set from the command line for pictures of the settings pages.
    property bool settingsOpen: false
    property string settingsTab: "slots"
    // Set from the command line for pictures of the "coming back" strip.
    property bool recoverSample: false
    // Set from the command line for pictures of the "someone came in" strip.
    property bool arrivalSample: false
    onArrivalSampleChanged: if (arrivalSample) result.show(qsTr("%1 が入りました").arg("Kakuu Ichiro"), false)
    // Every way into the settings and the role question goes through here: not while locked.
    function openSettings(page) {
        if (app.locked) return
        if (page.length > 0) settingsTab = page
        settingsOpen = true
    }
    // The role question: always while no role is chosen, otherwise when asked for.
    property bool roleOpen: false
    readonly property bool roleAsked: !settingsOpen && (roleOpen || app.role.length === 0)
    // The operator screen (with the menu bar) is the one in front.
    readonly property bool operatorShown: !settingsOpen && !roleAsked

    // The open menu of the top bar ("file", "settings", "help"; "" for none) and where it starts.
    property string openMenu: ""
    property real menuX: 0
    onOperatorShownChanged: openMenu = ""
    readonly property bool locked: app.locked
    onLockedChanged: if (locked && openMenu === "settings") openMenu = ""

    // What the entries of the menu bar do. Each is looked at again here: the key and the
    // menu both come through, and neither may do what the entry has shut.
    property string watching: ""
    function runMenu(id) {
        openMenu = ""
        if (menuState.enabled[id] !== true) return
        switch (id) {
        case "file.newlecture":
        case "file.newcongress":
        case "file.newstream": watching = "project"; project.newFromTemplate(id.substring(8)); watching = ""; break
        case "file.open": watching = "project"; project.open(); watching = ""; break
        case "file.save": watching = "project"; project.save(); watching = ""; break
        case "file.log": {
            const before = showLog.message
            showLog.save()
            if (showLog.message !== before) result.show(showLog.message, showLog.failed)
            break
        }
        case "file.report": {
            const before = showLog.message
            showLog.saveReport()
            if (showLog.message !== before) result.show(showLog.message, showLog.failed)
            break
        }
        case "file.diagnostics": {
            const before = diagnostics.message
            diagnostics.save()
            if (diagnostics.message !== before) result.show(diagnostics.message, diagnostics.failed)
            break
        }
        case "file.quit": win.close(); break
        case "settings.role": roleOpen = true; break
        case "language.en": app.language = "en"; break
        case "language.ja": app.language = "ja"; break
        // There is no window of its own for the version or the licence: they are on these pages.
        case "help.update":
        case "help.about": openSettings("software"); break
        case "help.licence": openSettings("zoom"); break
        case "strip.colorbars": app.testPicture = !app.testPicture; break
        case "strip.numbers": app.flashTags(); break
        default:
            if (id.indexOf("settings.") === 0) openSettings(id.substring(9))
        }
    }
    // For pictures (--menu): opens a menu once the top bar is laid out.
    property string pictureMenu: ""
    function showMenuForPicture(key) { pictureMenu = key; pictureMenuTimer.start() }
    Timer {
        id: pictureMenuTimer
        interval: 300
        onTriggered: topBar.openAt(["file", "settings", "help"].indexOf(win.pictureMenu))
    }
    // Someone has come into a slot (only when switched on in the Zoom settings): told in
    // the same strip, which goes away by itself.
    Connections {
        target: showLog
        function onArrivalNotice(text) { result.show(text, false) }
    }
    Connections {
        target: project
        enabled: win.watching === "project"
        function onChanged() { result.show(project.message, project.failed) }
    }

    RoleSelect {
        anchors.fill: parent
        visible: roleAsked
        onClosed: roleOpen = false
    }

    SettingsScreen {
        id: settings
        anchors.fill: parent
        visible: settingsOpen
        tab: settingsTab
        onTabChanged: settingsTab = tab
        onClosed: settingsOpen = false
        onIdentifyRequested: identifyTimer.restart()
    }

    // Full-screen output: one window on every monitor that has a slot.
    Instantiator {
        model: app.demo ? null : app.displays
        delegate: Window {
            required property int index
            required property int slot
            required property bool isOperator
            screen: Qt.application.screens[index]
            x: screen ? screen.virtualX : 0
            y: screen ? screen.virtualY : 0
            flags: Qt.Window | Qt.FramelessWindowHint
            color: "black"
            title: qsTr("backhaul 出力")
            visibility: slot >= 0 && !isOperator ? Window.FullScreen : Window.Hidden
            OutputView { anchors.fill: parent; visible: app.role !== "twoshot"; slotRow: slot }
            TwoShotView { anchors.fill: parent; visible: app.role === "twoshot" }
        }
    }

    // "Which monitor is which": a big number on every monitor for a few seconds.
    Timer { id: identifyTimer; interval: 4000 }
    Instantiator {
        model: Qt.application.screens
        delegate: Window {
            required property int index
            required property var modelData
            screen: modelData
            x: modelData.virtualX + 40
            y: modelData.virtualY + 40
            width: 300
            height: 220
            flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
            color: Theme.ink
            visible: identifyTimer.running
            Text {
                anchors.centerIn: parent
                text: index + 1
                color: Theme.bg
                font.family: app.monoFamily
                font.pixelSize: 150
                font.bold: true
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        visible: operatorShown

        TopBar {
            id: topBar
            Layout.fillWidth: true
            openMenu: win.openMenu
            onMenuRequested: (name, x) => { win.menuX = x; win.openMenu = name }
        }
        ToolStrip {
            Layout.fillWidth: true
            onRoleRequested: win.runMenu("settings.role")
            onColorBarsRequested: win.runMenu("strip.colorbars")
            onNumbersRequested: win.runMenu("strip.numbers")
        }

        // What the last save from the File menu did.
        ResultStrip {
            id: result
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? implicitHeight : 0
        }

        // Something dropped out and is being brought back (the meeting, a device).
        RecoverStrip {
            sample: recoverSample
            visible: shown
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? implicitHeight : 0
            onDeviceRequested: (page) => openSettings(page)
        }

        // The licence ends within a week (never shown during a meeting).
        LicenceStrip {
            visible: !app.demo && licence.endNoticeVisible && !meeting.busy
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? implicitHeight : 0
        }

        // A newer version is available (never shown during a meeting).
        UpdateStrip {
            visible: updates.noticeVisible
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? implicitHeight : 0
            onNotesRequested: openSettings("software")
        }

        // A test signal is sounding: said on every screen, with the way to stop it.
        Rectangle {
            visible: audio.testing
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 36 : 0
            color: Theme.warn
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: qsTr("テスト音を出しています　出力 ") + audio.testChannelsText
                    color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
                PlainButton {
                    text: qsTr("止める")
                    tint: Theme.bg
                    implicitHeight: 26
                    Accessible.name: qsTr("テスト音を止める")
                    onClicked: audio.stopTest()
                }
            }
        }

        // Colour bars instead of the pictures: said on every screen, with the way to stop it.
        Rectangle {
            visible: app.testPicture
            Layout.fillWidth: true
            Layout.preferredHeight: visible ? 36 : 0
            color: Theme.warn
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: qsTr("すべての映像出力にカラーバーを出しています（映像の代わり）")
                    color: Theme.bg; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                }
                PlainButton {
                    text: qsTr("止める")
                    tint: Theme.bg
                    implicitHeight: 26
                    Accessible.name: qsTr("カラーバーを止める")
                    onClicked: app.testPicture = false
                }
            }
        }

        RoleScreen {
            visible: app.role === "camera" || app.role === "twoshot" || app.role === "slide"
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        RoleReturn {
            visible: app.role === "return"
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        RowLayout {
            visible: app.role === "all" || app.role === "audio"
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            RoleAudio {
                visible: app.role === "audio"
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            Item {
                visible: app.role === "all"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Flickable {
                id: routeView
                anchors.fill: parent
                contentWidth: Math.max(width, routes.minimumWidth)
                contentHeight: routes.implicitHeight + 24
                clip: true

                RouteList {
                    id: routes
                    room: routeView.width
                    width: Math.max(routeView.width, minimumWidth)
                    returnPicked: win.returnPicked
                    returnState: win.returnState
                    onSlotPicked: win.returnPicked = false
                    onReturnChosen: win.returnPicked = true
                }
            }
                // When the lines are wider than the view (a narrow window, big letters), a bar along
                // the bottom shows that the view goes on to the side; drag it to move.
                Rectangle {
                    visible: routeView.contentWidth > routeView.width + 1
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 3
                    x: routeView.visibleArea.xPosition * routeView.width
                    width: Math.max(40, routeView.visibleArea.widthRatio * routeView.width)
                    height: 8
                    radius: 4
                    color: Theme.mute
                    opacity: barDrag.pressed ? 0.9 : 0.6
                    MouseArea {
                        id: barDrag
                        anchors.fill: parent
                        anchors.margins: -6
                        property real startX: 0
                        property real startContent: 0
                        onPressed: (mouse) => { startX = mapToItem(routeView, mouse.x, 0).x; startContent = routeView.contentX }
                        onPositionChanged: (mouse) => {
                            const dx = mapToItem(routeView, mouse.x, 0).x - startX
                            const room = routeView.contentWidth - routeView.width
                            routeView.contentX = Math.max(0, Math.min(room, startContent + dx / routeView.width * routeView.contentWidth))
                        }
                    }
                }
            }

            Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.line }

            // The slot's controls are taller than a short window: they scroll instead of pushing the
            // whole screen (and the lines beside them) past the bottom of the window.
            Flickable {
                id: sideView
                Layout.fillWidth: false
                Layout.minimumWidth: 332
                Layout.preferredWidth: 332
                Layout.maximumWidth: 332
                Layout.fillHeight: true
                contentHeight: side.height + 32
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                ColumnLayout {
                    id: side
                    x: 16; y: 16
                    width: 300
                    height: Math.max(sideView.height - 32, implicitHeight)
                    spacing: 18
                    DetailPanel { Layout.fillWidth: true; visible: !win.returnPicked }
                    ReturnDetail {
                        Layout.fillWidth: true
                        visible: win.returnPicked
                        state: win.returnState
                        onSettingsRequested: openSettings("return")
                    }
                    ParticipantList { Layout.fillWidth: true; Layout.fillHeight: true; slotOnShow: !win.returnPicked }
                }
            }
        }
    }

    // The open menu, over everything else.
    MenuLayer {
        anchors.fill: parent
        z: 1000
        openMenu: win.openMenu
        menuX: win.menuX
        menuTop: topBar.height
        onTriggered: (id) => win.runMenu(id)
        onCloseRequested: win.openMenu = ""
        onNeighbourRequested: (step) => {
            const order = ["file", "settings", "help"]
            topBar.openAt((order.indexOf(win.openMenu) + step + order.length) % order.length)
        }
    }
}
