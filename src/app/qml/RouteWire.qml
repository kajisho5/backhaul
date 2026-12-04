import QtQuick
import Backhaul

// One stretch of the line in a route row, with the reason written under it when there is one.
// "solid" is the usual line; "stop" a red dash (stopped), "warn" a yellow dot (unsteady),
// "idle" a dim dash (nothing goes along it). `arrow` puts a head at the left end (the return).
Item {
    id: root
    property string look: "solid"
    property bool arrow: false
    property string reason: ""
    property color reasonColor: Theme.mute
    property bool reasonStrong: false
    readonly property color stroke: look === "stop" ? Theme.stop : look === "warn" ? Theme.warn
                                    : look === "idle" ? Theme.line : Theme.ink
    // Room above the line as much as below, so the line stays at the middle of the row
    // when the reason takes two lines.
    implicitHeight: reasonText.visible ? Math.max(63, 2 * (reasonText.implicitHeight + 8)) : 63

    Canvas {
        id: wire
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 12
        // The colours are read when painting, so a change of them paints again.
        property color stroke: root.stroke
        property string look: root.look
        property bool arrow: root.arrow
        onStrokeChanged: requestPaint()
        onLookChanged: requestPaint()
        onArrowChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const g = getContext("2d")
            g.reset()
            const mid = height / 2
            const start = arrow ? 9 : 0
            g.strokeStyle = stroke
            g.fillStyle = stroke
            g.lineWidth = 2
            if (look === "stop") g.setLineDash([4, 3])
            else if (look === "warn") g.setLineDash([1.5, 2.5])
            else if (look === "idle") g.setLineDash([4, 4])
            else g.setLineDash([])
            g.beginPath()
            g.moveTo(start, mid)
            g.lineTo(width, mid)
            g.stroke()
            if (arrow) {
                g.setLineDash([])
                g.beginPath()
                g.moveTo(0, mid)
                g.lineTo(10, mid - 5)
                g.lineTo(10, mid + 5)
                g.closePath()
                g.fill()
            }
        }
    }
    Text {
        id: reasonText
        visible: root.reason.length > 0
        anchors.top: wire.bottom
        anchors.topMargin: 2
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
        text: root.reason
        color: root.reasonColor
        font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: root.reasonStrong
    }
}
