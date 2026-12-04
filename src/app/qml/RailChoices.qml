import QtQuick
import QtQuick.Layouts
import Backhaul

// One choice out of a few, as long as the column is wide: side by side in equal parts, or
// (`stacked`) one under the other for long words, which then never have to share a line.
// A word too long for its part wraps; the row grows instead of running over its neighbour.
Item {
    id: root
    property var options: []
    property int current: 0
    property bool stacked: false
    property string name: ""          // what a screen reader calls this
    signal picked(int index)

    Layout.fillWidth: true
    implicitWidth: 200
    implicitHeight: cells.height
    opacity: enabled ? 1.0 : Theme.dimOpacity

    // The tallest word decides the height of every part (side by side), or each its own (stacked).
    readonly property real cellWidth: stacked ? width : (options.length > 0 ? width / options.length : width)
    property real tallest: 0
    function measure() {
        let h = 0
        for (let i = 0; i < repeater.count; ++i) {
            const c = repeater.itemAt(i)
            if (c) h = Math.max(h, c.wordsHeight)
        }
        tallest = h
    }

    Grid {
        id: cells
        width: root.width
        columns: root.stacked ? 1 : Math.max(1, root.options.length)
        columnSpacing: -1
        rowSpacing: -1
        Repeater {
            id: repeater
            model: root.options
            onItemAdded: root.measure()
            delegate: Rectangle {
                id: cell
                required property int index
                required property string modelData
                readonly property bool chosen: index === root.current
                readonly property real wordsHeight: words.implicitHeight
                onWordsHeightChanged: root.measure()
                // Neighbours share one border line (the grid steps back by one pixel).
                width: root.stacked ? root.width : Math.round((index + 1) * root.cellWidth) - Math.round(index * root.cellWidth) + (index < root.options.length - 1 ? 1 : 0)
                height: Theme.press(root.stacked ? Math.max(36, words.implicitHeight + 14) : Math.max(32, root.tallest + 12))
                color: chosen ? Theme.ink : (area.pressed ? Theme.control : "transparent")
                border.width: 1
                border.color: Theme.line
                activeFocusOnTab: root.enabled
                Accessible.role: Accessible.Button
                Accessible.name: (root.name.length > 0 ? root.name + " " : "") + modelData
                Accessible.description: chosen ? qsTr("選択中") : ""
                Accessible.onPressAction: root.picked(index)
                Keys.onReturnPressed: root.picked(index)
                Keys.onSpacePressed: root.picked(index)
                Rectangle {  // keyboard focus
                    visible: cell.activeFocus
                    anchors.fill: parent
                    anchors.margins: 2
                    color: "transparent"
                    border.width: 1
                    border.color: cell.chosen ? Theme.bg : Theme.ink
                }
                Text {
                    id: words
                    anchors.verticalCenter: parent.verticalCenter
                    x: 12
                    width: parent.width - 24
                    horizontalAlignment: root.stacked ? Text.AlignLeft : Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: cell.modelData
                    color: cell.chosen ? Theme.bg : Theme.ink
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: cell.chosen
                }
                MouseArea { id: area; anchors.fill: parent; onClicked: root.picked(cell.index) }
            }
        }
    }
}
