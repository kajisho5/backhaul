import QtQuick
import Backhaul

// The open menu of the top bar, drawn over the whole window. It catches the press outside
// the list (which closes it) and the keys: up and down move, Return presses, Esc closes,
// left and right go to the next menu or in and out of the language list.
Item {
    id: layer
    // "file", "settings", "help" or "" for none.
    property string openMenu: ""
    // Where the list starts: its left edge, and the top (the bottom of the top bar).
    property real menuX: 0
    property real menuTop: 0
    signal triggered(string id)
    signal closeRequested()
    // The next (+1) or previous (-1) menu.
    signal neighbourRequested(int step)

    readonly property var fileItems: [
        { id: "template", text: qsTr("ひな形から新規作成"), sub: [
            { id: "file.newlecture", text: qsTr("講演会") },
            { id: "file.newcongress", text: qsTr("学会") },
            { id: "file.newstream", text: qsTr("配信") } ] },
        { sep: true },
        { id: "file.open", text: qsTr("プロジェクトを開く…") },
        { id: "file.save", text: qsTr("プロジェクトを保存…") },
        { sep: true },
        { id: "file.log", text: qsTr("本番ログを保存…") },
        { id: "file.report", text: qsTr("本番後のレポートを保存…") },
        { id: "file.diagnostics", text: qsTr("診断ファイルを作る…") },
        { sep: true },
        { id: "file.quit", text: qsTr("終了") }
    ]
    readonly property var settingsItems: [
        { id: "settings.role", text: qsTr("役割を変える…") },
        { sep: true },
        { id: "settings.check", text: qsTr("本番前チェック") },
        { id: "settings.zoom", text: qsTr("Zoom接続") },
        { id: "settings.slots", text: qsTr("枠") },
        { id: "settings.video", text: qsTr("映像出力") },
        { id: "settings.audio", text: qsTr("音声出力") },
        { id: "settings.return", text: qsTr("返し") },
        { id: "settings.project", text: qsTr("プロジェクト") },
        { id: "settings.osc", text: qsTr("外部操作（OSC）") },
        { id: "settings.look", text: qsTr("表示") },
        { id: "settings.software", text: qsTr("ソフトウェア") },
        { sep: true },
        { id: "language", text: qsTr("言語"), sub: [
            { id: "language.en", text: "English", check: app.language === "en" },
            { id: "language.ja", text: "日本語", check: app.language === "ja" } ] }
    ]
    readonly property var helpItems: [
        { id: "help.update", text: qsTr("更新を確かめる…") },
        { id: "help.licence", text: qsTr("ライセンス…") },
        { sep: true },
        { id: "help.about", text: qsTr("バージョン情報…") }
    ]
    readonly property var items: openMenu === "file" ? fileItems : openMenu === "settings" ? settingsItems : openMenu === "help" ? helpItems : []

    property int cur: -1      // the entry in the list, -1 for none
    property int subCur: -1   // the entry in the language list while it is open, else -1
    readonly property bool subOpen: subCur >= 0 || subHover
    property bool subHover: false

    visible: openMenu.length > 0
    focus: visible
    onOpenMenuChanged: { cur = -1; subCur = -1; subHover = false }

    function isLive(item) {
        if (item.sep === true) return false
        return menuState.enabled[item.sub ? item.sub[0].id : item.id] === true
    }
    // The next entry that can be pressed from `from` going `dir` (1 or -1); `from` when there is none.
    function stepTo(list, from, dir) {
        var i = (from < 0 && dir < 0) ? list.length : from
        for (var n = 0; n < list.length; ++n) {
            i = (i + dir + list.length) % list.length
            if (isLive(list[i])) return i
        }
        return from
    }
    function press(index) {
        const item = items[index]
        if (!item || !isLive(item)) return
        if (item.sub) { cur = index; subCur = stepTo(item.sub, -1, 1); return }
        layer.triggered(item.id)
    }
    function pressSub(index) {
        const sub = items[cur].sub[index]
        if (isLive(sub)) layer.triggered(sub.id)
    }

    // A press anywhere under the top bar but outside the lists closes the menu.
    MouseArea {
        x: 0; y: layer.menuTop
        width: layer.width; height: layer.height - layer.menuTop
        onPressed: layer.closeRequested()
    }

    MenuPanel {
        id: main
        x: Math.max(0, Math.min(layer.menuX, layer.width - width - 4))
        y: layer.menuTop
        items: layer.items
        current: layer.cur
        onHovered: (i) => {
            layer.cur = i
            const it = layer.items[i]
            layer.subHover = !!(it && it.sub && layer.isLive(it))
            layer.subCur = layer.subHover ? layer.subCur : -1
        }
        onChosen: (i) => layer.press(i)
    }
    MenuPanel {
        id: sub
        visible: layer.subOpen && layer.cur >= 0 && !!layer.items[layer.cur] && !!layer.items[layer.cur].sub
        x: main.x + main.width - 2
        y: main.y + main.rowY(Math.max(0, layer.cur))
        items: visible ? layer.items[layer.cur].sub : []
        current: layer.subCur
        onHovered: (i) => { layer.subHover = true; layer.subCur = i }
        onChosen: (i) => layer.pressSub(i)
    }

    Keys.onPressed: (event) => {
        event.accepted = true
        switch (event.key) {
        case Qt.Key_Escape:
            if (subCur >= 0) { subCur = -1; subHover = false } else layer.closeRequested()
            break
        case Qt.Key_Down:
            if (subCur >= 0) subCur = stepTo(items[cur].sub, subCur, 1)
            else cur = stepTo(items, cur, 1)
            break
        case Qt.Key_Up:
            if (subCur >= 0) subCur = stepTo(items[cur].sub, subCur, -1)
            else cur = stepTo(items, cur, -1)
            break
        case Qt.Key_Right:
            if (subCur < 0 && cur >= 0 && items[cur].sub && isLive(items[cur])) subCur = stepTo(items[cur].sub, -1, 1)
            else if (subCur < 0) layer.neighbourRequested(1)
            break
        case Qt.Key_Left:
            if (subCur >= 0) { subCur = -1; subHover = false } else layer.neighbourRequested(-1)
            break
        case Qt.Key_Return:
        case Qt.Key_Enter:
        case Qt.Key_Space:
            if (subCur >= 0) pressSub(subCur)
            else if (cur >= 0) press(cur)
            break
        default:
            event.accepted = false
        }
    }
}
