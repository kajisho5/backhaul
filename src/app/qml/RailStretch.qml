import QtQuick
import QtQuick.Layouts
import Backhaul

// One stretch of a signal path running down a side column (the right column of the operator
// screen and of the role screens): a line on the left, a mark where the stretch starts, and
// what belongs to that stretch beside it. The stretches are stacked in the order the signal
// goes: where it comes in ("start"), what this PC does to it ("circle" with the slot's number,
// or "tick"), and where it goes out ("branch", an arrow off the line).
// The line is red dashes where the signal has stopped, yellow dots where it is unsteady.
Item {
    id: root
    property string look: "solid"     // "solid" | "stop" | "warn"
    property string node: ""          // "" | "start" | "circle" | "tick" | "branch"
    property string nodeText: ""      // the words in the circle
    property bool last: false         // the path ends with this stretch's branch
    property real topGap: 0
    property real bottomGap: 18
    default property alias content: body.data
    readonly property int gutter: 32
    readonly property int railX: 9
    readonly property color stroke: look === "stop" ? Theme.stop : look === "warn" ? Theme.warn : Theme.ink

    Layout.fillWidth: true
    implicitHeight: topGap + body.implicitHeight + bottomGap

    Canvas {
        id: rail
        x: root.railX - 1
        y: root.node === "start" ? 16 : 0
        width: 4
        height: root.last ? Math.max(0, root.topGap + 12 - y) : Math.max(0, root.height - y)
        property color stroke: root.stroke
        property string look: root.look
        onStrokeChanged: requestPaint()
        onLookChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const g = getContext("2d")
            g.reset()
            g.strokeStyle = stroke
            g.lineWidth = 2
            if (look === "stop") g.setLineDash([4, 3])
            else if (look === "warn") g.setLineDash([1.5, 2.5])
            else g.setLineDash([])
            g.beginPath()
            g.moveTo(2, 0)
            g.lineTo(2, height)
            g.stroke()
        }
    }

    // Where the signal comes in: a small open box.
    Rectangle {
        visible: root.node === "start"
        x: root.railX - 7
        y: root.topGap + 4
        width: 16; height: 10
        color: "transparent"
        border.width: 2
        border.color: Theme.ink
    }
    // What this PC does to it: a ring with the slot's number.
    Rectangle {
        visible: root.node === "circle"
        x: root.railX + 1 - width / 2
        y: root.topGap - 1
        width: Math.max(24, circleText.implicitWidth + 14)
        height: Math.max(24, circleText.implicitHeight + 6)
        radius: height / 2
        color: Theme.bg
        border.width: 2
        border.color: Theme.ink
        Text {
            id: circleText
            anchors.centerIn: parent
            text: root.nodeText
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
        }
    }
    // A step along the way.
    Rectangle {
        visible: root.node === "tick"
        x: root.railX; y: root.topGap + 10
        width: 10; height: 2
        color: Theme.ink
    }
    // Where it goes out: an arrow off the line.
    Item {
        visible: root.node === "branch"
        x: root.railX; y: root.topGap + 11
        width: 22; height: 2
        Rectangle { width: 16; height: 2; color: Theme.ink }
        Canvas {
            x: 14; y: -4
            width: 8; height: 10
            property color fill: Theme.ink
            onFillChanged: requestPaint()
            onPaint: {
                const g = getContext("2d")
                g.reset()
                g.fillStyle = fill
                g.beginPath()
                g.moveTo(0, 0)
                g.lineTo(7, 5)
                g.lineTo(0, 10)
                g.closePath()
                g.fill()
            }
        }
    }

    ColumnLayout {
        id: body
        x: root.gutter
        y: root.topGap
        width: root.width - root.gutter
        spacing: 0
    }
}
