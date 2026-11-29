import QtQuick
import QtQuick.Layouts
import Backhaul

// The thin line of controls under the menus: what the operator reaches for during the show
// (role, one output each or 2×2, colour bars, the numbers over the outputs). While the show
// lock is on they are shut, as they were in the top bar.
Rectangle {
    id: strip
    signal roleRequested()
    signal colorBarsRequested()
    signal numbersRequested()
    readonly property var roleNames: ({ all: qsTr("1台でぜんぶ"), camera: qsTr("カメラ（1人）"), twoshot: qsTr("2ショット"), slide: qsTr("スライド"), audio: qsTr("音声"), return: qsTr("返し（映像・音声）") })
    // Which strip entries can be pressed now (MenuState).
    readonly property var on: menuState.enabled
    color: Theme.bg
    implicitHeight: Math.max(44, row.implicitHeight + 12)

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 10

        PlainButton {
            visible: app.role.length > 0
            text: qsTr("役割　") + (strip.roleNames[app.role] || "") + "　▼"
            textSize: 13
            implicitHeight: 32
            // The role decides how this PC joins (with or without sound), so it is fixed during a meeting.
            enabled: strip.on["settings.role"] === true
            Accessible.name: qsTr("役割を変える。今は") + (strip.roleNames[app.role] || "") + (enabled ? "" : app.locked ? qsTr("。ロック中は変えられません") : qsTr("。会議中は変えられません"))
            onClicked: strip.roleRequested()
        }
        Segmented {
            visible: app.role === "all"
            enabled: strip.on["strip.grid"] === true
            opacity: enabled ? 1.0 : Theme.dimOpacity
            firstText: qsTr("1人1出力")
            secondText: qsTr("2×2まとめ")
            first: !app.gridMode
            onChosen: (first) => app.gridMode = !first
        }
        Rectangle { visible: app.receivesVideo; Layout.preferredWidth: 1; Layout.preferredHeight: 22; color: Theme.line }
        PlainButton {
            visible: app.receivesVideo
            text: (app.testPicture ? qsTr("カラーバーを止める") : qsTr("カラーバーを出す")) + "　" + menuState.shown["strip.colorbars"]
            strong: app.testPicture
            textSize: 13
            implicitHeight: 32
            enabled: strip.on["strip.colorbars"] === true
            Accessible.name: app.testPicture ? qsTr("カラーバーを止める") : qsTr("カラーバーを出す")
            onClicked: strip.colorBarsRequested()
        }
        PlainButton {
            visible: app.receivesVideo
            text: qsTr("番号を出す") + "　" + menuState.shown["strip.numbers"]
            textSize: 13
            implicitHeight: 32
            enabled: strip.on["strip.numbers"] === true
            Accessible.name: qsTr("各モニターに番号を出す")
            onClicked: strip.numbersRequested()
        }
        Item { Layout.fillWidth: true }
        Rectangle {
            visible: app.demo
            color: "transparent"; border.width: 1; border.color: Theme.muted; radius: 2
            implicitWidth: demoText.implicitWidth + 16; implicitHeight: 24
            Text { id: demoText; anchors.centerIn: parent; text: qsTr("デモ表示（Zoom未接続）"); color: Theme.muted; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true }
        }
    }
}
