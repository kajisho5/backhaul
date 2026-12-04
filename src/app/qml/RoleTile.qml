import QtQuick
import QtQuick.Layouts
import Backhaul

// The picture of a single-output role as it goes out, as large as the space allows, with a
// line above it that says which output it is. Who is in it and how they are doing is on the
// road above (RoleRoad).
Item {
    id: root
    readonly property bool twoShot: app.role === "twoshot"
    readonly property bool slide: app.role === "slide"
    readonly property string outName: app.roleOutputChoice > 0 ? app.roleOutputChoices[app.roleOutputChoice] || "" : ""
    // The largest 16:9 picture that fits under the caption.
    readonly property real pictureWidth: Math.max(160, Math.min(width - 2, (height - caption.height - 8 - 2) * 16 / 9))

    Text {
        id: caption
        width: parent.width
        elide: Text.ElideRight
        text: root.outName.length > 0 ? qsTr("%1 に出ている映像").arg(root.outName) : qsTr("出す映像（出力先を選んでいません）")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
    Rectangle {
        y: caption.height + 8
        width: root.pictureWidth + 2
        height: root.pictureWidth * 9 / 16 + 2
        color: "black"
        border.width: 1
        border.color: Theme.line
        Item {
            x: 1; y: 1
            width: parent.width - 2
            height: parent.height - 2
            OutputView { anchors.fill: parent; visible: !root.twoShot; slotRow: app.roleRow; hideCursor: false; placeholder: root.slide ? qsTr("共有画面") : qsTr("映像") }
            TwoShotView { anchors.fill: parent; visible: root.twoShot; hideCursor: false; placeholder: qsTr("映像") }
        }
    }
}
