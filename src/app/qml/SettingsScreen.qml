import QtQuick
import QtQuick.Layouts
import Backhaul

// Settings. Only the pages that are built are selectable.
Rectangle {
    id: root
    property string tab: "slots"
    signal closed()
    signal identifyRequested()
    color: Theme.bg

    readonly property var pages: [
        { key: "check", title: qsTr("本番前チェック"), ready: true },
        { key: "zoom", title: qsTr("Zoom接続"), ready: true },
        { key: "slots", title: qsTr("枠"), ready: true },
        { key: "video", title: qsTr("映像出力"), ready: true },
        { key: "audio", title: qsTr("音声出力"), ready: true },
        { key: "return", title: qsTr("返し"), ready: true },
        { key: "project", title: qsTr("プロジェクト"), ready: true },
        { key: "osc", title: qsTr("外部操作（OSC）"), ready: true },
        { key: "look", title: qsTr("表示"), ready: true },
        { key: "software", title: qsTr("ソフトウェア"), ready: true }
    ]

    // The first six are done in order before a show; the line through their numbers says so.
    readonly property var steps: pages.slice(0, 6)
    readonly property var others: pages.slice(6)
    // Wide enough for the longest title at the chosen text size (and never narrower than 212).
    readonly property int navWidth: Math.max(212, Math.ceil(titleWidths.implicitWidth) + Math.max(54, 20 + Math.round(22 * Math.max(1, Theme.textScale * 0.9)) + 12) + 52)
    Column {
        id: titleWidths
        visible: false
        Repeater {
            model: root.pages
            Text { required property var modelData; text: modelData.title; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Item {
            Layout.fillWidth: true
            implicitHeight: Math.max(52, bandRow.implicitHeight + 12)
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
            RowLayout {
                id: bandRow
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 20
                Text { text: "backhaul"; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
                Text { text: qsTr("設定"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: app.notice.length > 0 ? app.notice
                        : app.savesSettings ? qsTr("変更はすぐ反映され、自動で保存されます")
                        : qsTr("デモ表示のため、変更は保存されません")
                    color: app.notice.length > 0 ? Theme.stop : (app.savesSettings ? Theme.mute : Theme.warn)
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                Segmented {
                    implicitHeight: 32
                    Accessible.name: "Language"
                    firstText: "English"
                    secondText: "日本語"
                    first: app.language === "en"
                    onChosen: (first) => app.language = first ? "en" : "ja"
                }
                PlainButton { text: qsTr("操作画面へ戻る"); strong: true; textSize: 13; implicitHeight: 32; onClicked: root.closed() }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // The index: the steps before a show, joined by a line, then what is needed now and then.
            Flickable {
                id: nav
                Layout.preferredWidth: root.navWidth
                Layout.minimumWidth: root.navWidth
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: navColumn.implicitHeight + 40
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.PageTabList
                Accessible.name: qsTr("設定の目次")

                Column {
                    id: navColumn
                    y: 20
                    width: nav.width
                    Text {
                        x: 20
                        width: parent.width - 40
                        bottomPadding: 10
                        wrapMode: Text.WordWrap
                        text: qsTr("本番前に、上から順に")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    Repeater {
                        model: root.steps
                        delegate: Item {
                            id: step
                            required property var modelData
                            required property int index
                            readonly property bool on: root.tab === modelData.key
                            readonly property bool flagged: modelData.key === "check" && check.badCount > 0
                            width: navColumn.width
                            height: Theme.press(Math.max(44, stepTitle.implicitHeight + 16))
                            activeFocusOnTab: modelData.ready
                            Accessible.role: Accessible.PageTab
                            Accessible.name: (index + 1) + " " + modelData.title
                                             + (flagged ? qsTr("、要対応 %1").arg(check.badCount) : "")
                                             + (modelData.ready ? "" : qsTr("（準備中）"))
                            Accessible.selected: on
                            Keys.onReturnPressed: if (modelData.ready) root.tab = modelData.key
                            Keys.onSpacePressed: if (modelData.ready) root.tab = modelData.key
                            opacity: modelData.ready ? 1.0 : Theme.dimOpacity
                            Rectangle {
                                anchors.fill: parent
                                color: step.on ? Theme.panel : "transparent"
                                border.width: step.activeFocus ? 1 : 0
                                border.color: Theme.ink
                            }
                            // The line that joins the steps, behind the rings.
                            Rectangle {
                                x: 30
                                y: step.index === 0 ? step.height / 2 : 0
                                width: 1
                                height: step.index === 0 || step.index === root.steps.length - 1 ? step.height / 2 : step.height
                                color: Theme.line
                            }
                            Rectangle {
                                id: ring
                                x: 20
                                anchors.verticalCenter: parent.verticalCenter
                                width: Math.round(22 * Math.max(1, Theme.textScale * 0.9))
                                height: width
                                radius: width / 2
                                color: step.on ? Theme.panel : Theme.bg
                                border.width: step.on ? 2 : 1
                                border.color: step.on ? Theme.ink : Theme.ring
                                Text {
                                    anchors.centerIn: parent
                                    text: step.index + 1
                                    color: step.on ? Theme.ink : Theme.mute
                                    font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: step.on
                                }
                            }
                            Text {
                                id: stepTitle
                                x: Math.max(54, ring.x + ring.width + 12)
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - x - 12 - (flag.visible ? flag.width + 8 : 0)
                                elide: Text.ElideRight
                                text: step.modelData.title
                                color: Theme.ink
                                font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: step.on
                            }
                            // The last check found something that will stop the show: ■ and how many.
                            Row {
                                id: flag
                                visible: step.flagged
                                anchors.right: parent.right
                                anchors.rightMargin: 12
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 6
                                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: Math.round(9 * Theme.textScale); height: width; color: Theme.stop }
                                Text { text: check.badCount; color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true }
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: step.modelData.ready
                                onClicked: root.tab = step.modelData.key
                            }
                        }
                    }
                    Item { width: 1; height: 20 }
                    Rectangle { x: 20; width: parent.width - 40; height: 1; color: Theme.line }
                    Text {
                        x: 20
                        width: parent.width - 40
                        topPadding: 16
                        bottomPadding: 8
                        wrapMode: Text.WordWrap
                        text: qsTr("必要なときに")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    Repeater {
                        model: root.others
                        delegate: Item {
                            id: other
                            required property var modelData
                            readonly property bool on: root.tab === modelData.key
                            // A newer version is waiting on the "Software" page.
                            readonly property bool waiting: modelData.key === "software" && updates.status === "available"
                            width: navColumn.width
                            height: Theme.press(Math.max(40, otherTitle.implicitHeight + 14))
                            activeFocusOnTab: modelData.ready
                            opacity: modelData.ready ? 1.0 : Theme.dimOpacity
                            Accessible.role: Accessible.PageTab
                            Accessible.name: modelData.title + (waiting ? qsTr("、新しいバージョンがあります") : "")
                                             + (modelData.ready ? "" : qsTr("（準備中）"))
                            Accessible.selected: on
                            Keys.onReturnPressed: if (modelData.ready) root.tab = modelData.key
                            Keys.onSpacePressed: if (modelData.ready) root.tab = modelData.key
                            Rectangle {
                                anchors.fill: parent
                                color: other.on ? Theme.panel : "transparent"
                                border.width: other.activeFocus ? 1 : 0
                                border.color: Theme.ink
                            }
                            Text {
                                id: otherTitle
                                x: 54
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - x - 12 - (dot.visible ? dot.width + 8 : 0)
                                elide: Text.ElideRight
                                text: other.modelData.title
                                color: other.on ? Theme.ink : Theme.mute
                                font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: other.on
                            }
                            Rectangle {
                                id: dot
                                visible: other.waiting
                                anchors.right: parent.right
                                anchors.rightMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                width: 8; height: 8
                                color: Theme.ink
                            }
                            MouseArea {
                                anchors.fill: parent
                                enabled: other.modelData.ready
                                onClicked: root.tab = other.modelData.key
                            }
                        }
                    }
                }
            }

            Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.line }

            Flickable {
                id: scroller
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                readonly property real pageWidth: Math.max(width, 760)
                // The page's own margins: 40 at the sides, 28 above and 48 below.
                readonly property real pageInner: pageWidth - 80
                contentWidth: pageWidth
                contentHeight: (root.tab === "audio" ? audioPage.implicitHeight : root.tab === "video" ? videoPage.implicitHeight : root.tab === "zoom" ? zoomPage.implicitHeight : root.tab === "project" ? projectPage.implicitHeight : root.tab === "return" ? returnPage.implicitHeight : root.tab === "software" ? softwarePage.implicitHeight : root.tab === "osc" ? oscPage.implicitHeight : root.tab === "look" ? lookPage.implicitHeight : root.tab === "check" ? checkPage.implicitHeight : slotsPage.implicitHeight) + 76
                boundsBehavior: Flickable.StopAtBounds

                SettingsCheck {
                    id: checkPage
                    visible: root.tab === "check"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsAudio {
                    id: audioPage
                    visible: root.tab === "audio"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsZoom {
                    id: zoomPage
                    visible: root.tab === "zoom"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsVideo {
                    id: videoPage
                    visible: root.tab === "video"
                    x: 40; y: 28
                    width: scroller.pageInner
                    onIdentifyRequested: root.identifyRequested()
                }
                SettingsReturn {
                    id: returnPage
                    visible: root.tab === "return"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsProject {
                    id: projectPage
                    visible: root.tab === "project"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsOsc {
                    id: oscPage
                    visible: root.tab === "osc"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsSoftware {
                    id: softwarePage
                    visible: root.tab === "software"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsLook {
                    id: lookPage
                    visible: root.tab === "look"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
                SettingsSlots {
                    id: slotsPage
                    visible: root.tab === "slots"
                    x: 40; y: 28
                    width: scroller.pageInner
                }
            }
        }
    }
}
