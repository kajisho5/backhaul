import QtQuick
import QtQuick.Layouts
import Backhaul

// "The licence ends soon": a strip under the top bar, for a licence that really ends (a
// trial, a cancelled subscription, one whose payment failed) within a week. Never shown
// during a meeting.
Rectangle {
    id: root
    color: Theme.panel
    implicitHeight: 44
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title.text

    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        spacing: 12

        Rectangle { implicitWidth: 8; implicitHeight: 8; color: Theme.muted }
        Text {
            id: title
            text: licence.endsInDays === 0 ? qsTr("ライセンスは今日で終わります") : qsTr("ライセンスはあと%1日で終わります").arg(licence.endsInDays)
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
        }
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: qsTr("%1。続けて使うには、プランを選んでください。").arg(licence.expiresText)
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        PlainButton { text: qsTr("あとで"); textSize: 13; onClicked: licence.hideEndNotice() }
        PlainButton { text: qsTr("料金とプラン"); strong: true; textSize: 13; onClicked: licence.openPlans(app.language) }
    }
}
