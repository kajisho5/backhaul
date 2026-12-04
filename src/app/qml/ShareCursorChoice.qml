import QtQuick
import Backhaul

// Whether an arrow is drawn where the sharer's pointer is (#61). The same in the slide role and
// in the detail of the slide slot. Cannot be changed while locked.
// A Column, not a layout: the wrapped texts then take the width they are given and the next
// line starts below their real height (a layout would ask for their full unwrapped length).
Column {
    id: root
    property int textSize: 12
    spacing: 6

    Text { width: root.width; wrapMode: Text.WordWrap; text: qsTr("マウスカーソル（共有する人のもの）"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(root.textSize) }
    RailChoices {
        width: root.width
        name: qsTr("マウスカーソル（共有する人のもの）") + (app.locked ? qsTr("。ロック中は変えられません") : "")
        enabled: !app.locked
        options: [qsTr("出さない"), qsTr("矢印を重ねる")]
        current: app.shareCursor ? 1 : 0
        onPicked: (index) => app.shareCursor = index === 1
    }
    // Shown once the arrow is asked for, so that a position that never comes is seen at once.
    Row {
        visible: app.shareCursor
        width: root.width
        topPadding: 2
        spacing: 8
        Text { id: pointerLabel; text: qsTr("カーソルの位置"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text {
            width: Math.max(0, root.width - pointerLabel.width - 8)
            wrapMode: Text.WordWrap
            text: meeting.shareCursorSeen ? qsTr("受信中") : "▲ " + qsTr("まだ届いていません")
            color: meeting.shareCursorSeen ? Theme.ink : Theme.warn
            font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
        }
    }
    Text {
        width: root.width
        topPadding: 2
        wrapMode: Text.WordWrap
        lineHeight: 1.2
        text: qsTr("共有する人のカーソルの位置に、白い矢印を重ねます。形（指や文字入力の形など）はZoomから届かないため、いつも矢印です。3秒動かないと消えます。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
    Text {
        width: root.width
        wrapMode: Text.WordWrap
        lineHeight: 1.2
        text: qsTr("ブラウザで動くZoomから共有された画面は、カーソルが映像に入って届くことがあります。その場合は「出さない」でも消せません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
}
