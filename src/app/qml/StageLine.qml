import QtQuick
import Backhaul

// A straight stretch of line on the settings pages: across or down. "solid" is the usual
// line, "stop" a red dash (stopped), "warn" a yellow dot (unsteady), "idle" the dim line.
// `head` puts an arrow head at the far end (right, or bottom).
Canvas {
    id: root
    property bool down: false
    property string look: "solid"
    property bool head: false
    property real thickness: 2
    readonly property color stroke: look === "stop" ? Theme.stop : look === "warn" ? Theme.warn
                                    : look === "idle" ? Theme.line : Theme.ink
    implicitWidth: down ? Math.max(thickness, head ? 12 : thickness) : 40
    implicitHeight: down ? 40 : Math.max(thickness, head ? 12 : thickness)
    onStrokeChanged: requestPaint()
    onLookChanged: requestPaint()
    onHeadChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const g = getContext("2d")
        g.reset()
        g.strokeStyle = stroke
        g.fillStyle = stroke
        g.lineWidth = thickness
        if (look === "stop") g.setLineDash([3, 2])
        else if (look === "warn") g.setLineDash([1, 1.5])
        else g.setLineDash([])
        const headLength = head ? 10 : 0
        g.beginPath()
        if (down) {
            g.moveTo(width / 2, 0)
            g.lineTo(width / 2, height - headLength)
        } else {
            g.moveTo(0, height / 2)
            g.lineTo(width - headLength, height / 2)
        }
        g.stroke()
        if (head) {
            g.setLineDash([])
            g.beginPath()
            if (down) {
                g.moveTo(width / 2 - 6, height - headLength)
                g.lineTo(width / 2 + 6, height - headLength)
                g.lineTo(width / 2, height)
            } else {
                g.moveTo(width - headLength, height / 2 - 6)
                g.lineTo(width - headLength, height / 2 + 6)
                g.lineTo(width, height / 2)
            }
            g.closePath()
            g.fill()
        }
    }
}
