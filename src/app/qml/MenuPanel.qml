import QtQuick
import QtQuick.Layouts
import Backhaul

// One list of a menu. `items`: { id, text } for an entry, { sep: true } for a line,
// { id, text, sub: [...] } for an entry that opens a second list. The list only shows;
// MenuLayer decides what a press or a key does.
Rectangle {
    id: panel
    property var items: []
    // The entry under the mouse or the key (an index into `items`), -1 for none.
    property int current: -1
    // For an entry with a second list: whether that list is open.
    property bool subOpen: false
    signal hovered(int index)
    signal chosen(int index)

    readonly property int pad: 4
    color: Theme.panel
    border.width: 1
    border.color: Theme.line
    width: col.implicitWidth + 2 * pad + 2
    height: col.implicitHeight + 2 * pad + 2
    Accessible.role: Accessible.PopupMenu

    // The height of the list above entry `index`, for placing a second list beside it.
    function rowY(index) {
        const r = rows.itemAt(index)
        return r ? r.y + col.y : 0
    }

    ColumnLayout {
        id: col
        x: panel.pad + 1
        y: panel.pad + 1
        width: panel.width - 2 * panel.pad - 2
        spacing: 0

        Repeater {
            id: rows
            model: panel.items
            delegate: Item {
                id: row
                required property int index
                required property var modelData
                readonly property bool isSep: modelData.sep === true
                readonly property bool live: !isSep && menuState.enabled[modelData.sub ? modelData.sub[0].id : modelData.id] === true
                readonly property bool on: panel.current === index
                Layout.fillWidth: true
                implicitWidth: isSep ? 0 : label.implicitWidth + keyText.implicitWidth + 34 + 40
                implicitHeight: isSep ? 9 : Theme.press(Math.max(28, Math.round(Theme.px(14) * 2)))

                Rectangle { visible: row.isSep; anchors.centerIn: parent; width: parent.width - 16; height: 1; color: Theme.line }
                Rectangle {
                    visible: !row.isSep
                    anchors.fill: parent
                    color: row.on && row.live ? Theme.control : "transparent"
                }
                Text {
                    visible: !row.isSep && row.modelData.check === true
                    x: 12; anchors.verticalCenter: parent.verticalCenter
                    text: "✓"; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                Text {
                    id: label
                    visible: !row.isSep
                    x: 34; anchors.verticalCenter: parent.verticalCenter
                    text: row.isSep ? "" : row.modelData.text
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                    opacity: row.live ? 1.0 : Theme.dimOpacity
                }
                Text {
                    id: keyText
                    visible: !row.isSep
                    anchors.right: parent.right; anchors.rightMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.isSep ? "" : (row.modelData.sub ? "›" : (menuState.shown[row.modelData.id] || ""))
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(row.modelData.sub ? 16 : 12)
                    opacity: row.live ? 1.0 : Theme.dimOpacity
                }
                Accessible.role: row.isSep ? Accessible.Separator : Accessible.MenuItem
                Accessible.name: row.isSep ? "" : row.modelData.text + (row.live ? "" : qsTr("。今は押せません"))
                MouseArea {
                    anchors.fill: parent
                    enabled: !row.isSep
                    hoverEnabled: true
                    onEntered: panel.hovered(row.index)
                    onClicked: panel.chosen(row.index)
                }
            }
        }
    }
}
