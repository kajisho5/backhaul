import QtQuick
import QtQuick.Layouts
import Backhaul

// Software: which version this PC has, and updating it. When a newer version was found,
// a line runs from this PC's version to the new one.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: Math.min(width, 880)
    readonly property int textWidth: Math.min(width, 640)
    readonly property bool found: updates.status === "available"

    Text { text: qsTr("ソフトウェア"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 20 }

    // ---- this PC's version, and the new one ----
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.preferredHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 22
        Layout.bottomMargin: 22
        spacing: 20
        Accessible.name: qsTr("バージョン")

        ColumnLayout {
            Layout.alignment: Qt.AlignTop
            spacing: 0
            Text { text: qsTr("このPC"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text { id: currentText; text: updates.currentVersion; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(24); font.bold: true }
        }

        // The line from this PC's version to the new one.
        Canvas {
            id: arrow
            visible: root.found
            Layout.fillWidth: true
            Layout.minimumWidth: 60
            Layout.preferredHeight: 12
            Layout.alignment: Qt.AlignTop
            // Level with the middle of the version numbers.
            Layout.topMargin: Math.round(currentText.y + currentText.height / 2 - 6)
            readonly property color ink: Theme.ink
            onInkChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.fillStyle = ink
                c.fillRect(0, 5, width - 10, 2)
                c.beginPath()
                c.moveTo(width - 10, 0); c.lineTo(width, 6); c.lineTo(width - 10, 12); c.closePath()
                c.fill()
            }
        }
        Item { visible: !root.found; Layout.fillWidth: true }

        ColumnLayout {
            visible: root.found
            Layout.alignment: Qt.AlignTop
            Layout.maximumWidth: 320
            spacing: 0
            Text { text: qsTr("新しいバージョン"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("%1 があります").arg(updates.latestVersion)
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(24); font.bold: true
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 4
                wrapMode: Text.WordWrap
                text: !updates.selfUpdating ? qsTr("このビルドは自分では更新できません。新しいバージョンは、販売ページから入れ直してください。")
                      : meeting.busy ? qsTr("会議に入っている間は更新できません。")
                      : qsTr("更新すると backhaul が再起動します（1分ほど）。設定とライセンスはそのまま残ります。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
        PlainButton {
            visible: root.found && updates.selfUpdating
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: Math.round(currentText.y + currentText.height / 2 - height / 2)
            text: qsTr("今すぐ更新"); strong: true; textSize: 13; implicitHeight: 40
            enabled: updates.canInstall
            onClicked: updates.install()
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.preferredHeight: 1; color: Theme.line }

    // ---- checking ----
    Repeater {
        model: 2
        delegate: ColumnLayout {
            id: line
            required property int index
            Layout.fillWidth: true
            Layout.maximumWidth: root.pageWidth
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: 56
                Layout.topMargin: 8; Layout.bottomMargin: 8
                spacing: 16
                Text {
                    id: rowLabel
                    Layout.preferredWidth: Math.max(220, implicitWidth)
                    text: [qsTr("最後に確かめた時刻"), qsTr("起動したときに確かめる")][line.index]
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                }
                Text {
                    visible: line.index === 0
                    Layout.maximumWidth: root.pageWidth - Math.max(220, rowLabel.implicitWidth) - 16 * 3 - checkButton.width
                    wrapMode: Text.WordWrap
                    text: updates.status === "checking" ? qsTr("確かめています…")
                          : updates.status === "failed" ? "■ " + qsTr("%1　確かめられませんでした。ネットを確かめてください").arg(updates.checkedAt)
                          : updates.status === "current" ? qsTr("%1　最新です").arg(updates.checkedAt)
                          : updates.status === "available" ? updates.checkedAt
                          : qsTr("まだ確かめていません")
                    color: updates.status === "failed" ? Theme.stop : Theme.ink
                    font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                }
                PlainButton {
                    id: checkButton
                    visible: line.index === 0
                    text: qsTr("今すぐ確かめる"); textSize: 13
                    enabled: updates.canCheck
                    onClicked: updates.checkNow()
                }
                Segmented {
                    visible: line.index === 1
                    implicitHeight: 32
                    Accessible.name: qsTr("起動したときに確かめる")
                    firstText: qsTr("入")
                    secondText: qsTr("切")
                    first: app.checksUpdates
                    onChosen: (first) => app.checksUpdates = first
                }
                Item { Layout.fillWidth: true }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
        }
    }

    // ---- what is new in the version found ----
    Text {
        visible: root.found
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 28; Layout.bottomMargin: 8
        wrapMode: Text.WordWrap
        text: qsTr("バージョン %1 の変更点").arg(updates.latestVersion)
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
    }
    Text {
        visible: root.found
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        lineHeight: 1.15
        text: updates.notes
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
    }

    Text {
        Layout.topMargin: root.found ? 24 : 28
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        wrapMode: Text.WordWrap
        text: qsTr("backhaul が自分で更新を始めることはありません。会議に入っている間は、確かめることも更新することもしません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // ---- when something goes wrong: one file to send along with a question ----
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 36; Layout.preferredHeight: 1; color: Theme.line }
    Text {
        Layout.topMargin: 24; Layout.bottomMargin: 8
        text: qsTr("困ったとき")
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 14
        wrapMode: Text.WordWrap
        text: qsTr("診断ファイルには、バージョン、Windowsとモニター、音声の機器、会議とライセンスの状態、設定、本番ログの時刻が入ります。人の名前、会議ID、ライセンスキー、パスコードは入りません。お問い合わせのときにメールに添えてください。backhaul から自動で送ることはありません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 14
        PlainButton {
            text: qsTr("診断ファイルを作る")
            textSize: 13
            implicitHeight: 40
            enabled: diagnostics.canSave
            onClicked: diagnostics.save()
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: diagnostics.message.length > 0 ? (diagnostics.failed ? "■ " : "") + diagnostics.message
                  : !diagnostics.canSave ? (app.demo ? qsTr("デモ表示では書き出せません。") : qsTr("このPCではファイルを選ぶ窓を出せません。")) : ""
            color: diagnostics.message.length > 0 ? (diagnostics.failed ? Theme.stop : Theme.ink) : Theme.mute
            font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }
}
