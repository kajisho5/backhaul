import QtQuick
import QtQuick.Layouts
import Backhaul

// Project: the whole set-up of one event as a file. The file now in use first, then what
// goes into a file and what never does, then the show log.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: Math.min(width, 920)
    readonly property int textWidth: Math.min(width, 720)
    readonly property var inside: [qsTr("役割"), qsTr("枠（名前、音量、遅延、出力先）"), qsTr("映像出力"), qsTr("音声の機器と音質"),
                                   qsTr("返し"), qsTr("プラグインとその中の設定"), qsTr("会議ID"), qsTr("表示名")]
    readonly property var outside: [qsTr("Zoomの鍵（Client ID と Secret）"), qsTr("パスコード")]
    // Two columns for what goes in, side by side with what stays out; one under the other
    // where the page is narrow.
    readonly property bool wide: pageWidth >= 760

    Text { text: qsTr("プロジェクト"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 6 }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        wrapMode: Text.WordWrap
        text: qsTr("今の設定をまるごと1つのファイルに保存し、あとで開けます。案件ごと、会場ごとに作っておけます。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // ---- the file in use ----
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 26; Layout.preferredHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 18
        Layout.bottomMargin: 18
        spacing: 16
        Canvas {
            Layout.preferredWidth: 30
            Layout.preferredHeight: 36
            Layout.alignment: Qt.AlignVCenter
            readonly property color ink: project.fileName.length > 0 ? Theme.ink : Theme.mute
            onInkChanged: requestPaint()
            onPaint: {
                const c = getContext("2d")
                c.reset()
                c.strokeStyle = ink
                c.lineWidth = 1.5
                c.beginPath()
                c.moveTo(2, 1); c.lineTo(20, 1); c.lineTo(28, 9); c.lineTo(28, 35); c.lineTo(2, 35); c.closePath()
                c.moveTo(20, 1); c.lineTo(20, 9); c.lineTo(28, 9)
                c.stroke()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text { text: qsTr("今のファイル"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                text: project.fileName.length > 0 ? project.fileName : qsTr("まだファイルに保存していません")
                color: project.fileName.length > 0 ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(project.fileName.length > 0 ? 20 : 15); font.bold: project.fileName.length > 0
            }
            Text {
                visible: text.length > 0
                Layout.fillWidth: true
                Layout.topMargin: 2
                wrapMode: Text.WordWrap
                text: project.message.length > 0 ? (project.failed ? "■ " : "") + project.message
                      : !project.canPick ? (app.demo ? qsTr("デモ表示では保存と読み込みはできません。") : qsTr("このPCではファイルを選ぶ窓を出せません。"))
                      : meeting.busy ? qsTr("会議に入っている間は、開くことはできません（保存はできます）。")
                      : ""
                color: project.message.length > 0 ? (project.failed ? Theme.stop : Theme.ink) : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
        PlainButton {
            text: qsTr("ファイルに保存")
            strong: true
            textSize: 13
            implicitHeight: 40
            enabled: project.canPick
            onClicked: project.save()
        }
        PlainButton {
            text: qsTr("ファイルから開く")
            textSize: 13
            implicitHeight: 40
            // Opening replaces the role and the devices, which are fixed while in a meeting.
            enabled: project.canPick && !meeting.busy
            onClicked: project.open()
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.preferredHeight: 1; color: Theme.line }

    // ---- what goes in, what stays out ----
    GridLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 28
        columns: root.wide ? 2 : 1
        columnSpacing: 48
        rowSpacing: 28

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 14
            Layout.alignment: Qt.AlignTop
            spacing: 0
            Text { Layout.bottomMargin: 10; text: qsTr("ファイルに入るもの"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 32
                rowSpacing: 0
                flow: GridLayout.TopToBottom
                rows: Math.ceil(root.inside.length / 2)
                Repeater {
                    model: root.inside
                    delegate: ColumnLayout {
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 0
                        Text {
                            Layout.fillWidth: true
                            Layout.topMargin: 9; Layout.bottomMargin: 9
                            wrapMode: Text.WordWrap
                            text: modelData
                            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                        }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 10
            Layout.alignment: Qt.AlignTop
            spacing: 0
            Text { Layout.bottomMargin: 10; text: qsTr("入らないもの"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
            Repeater {
                model: root.outside
                delegate: ColumnLayout {
                    required property string modelData
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        Layout.topMargin: 9; Layout.bottomMargin: 9
                        wrapMode: Text.WordWrap
                        text: modelData
                        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14)
                    }
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.topMargin: 10
                wrapMode: Text.WordWrap
                text: qsTr("これらはファイルにも設定にも書きません。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 22
        spacing: 16
        Text {
            Layout.preferredWidth: Math.max(150, implicitWidth)
            Layout.alignment: Qt.AlignTop
            text: qsTr("別のPCで開くとき")
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("機器やプラグインは名前と場所で探します。そのPCに無いものは、行に「見つかりません」と出て、設定は消さずに残します。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }

    // ---- the show log: what happened since the program was started, as a file ----
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 40; Layout.preferredHeight: 1; color: Theme.line }
    Text {
        Layout.topMargin: 24; Layout.bottomMargin: 6
        text: qsTr("本番ログ")
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        wrapMode: Text.WordWrap
        text: qsTr("会議に入った時刻と出た時刻、参加者の出入り、音声の機器が止まった時刻を記録しています。表計算ソフトで開けるCSVファイルに書き出せます。記録はこのPCの中だけにあり、backhaul を閉じると消えます。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
    RowLayout {
        Layout.topMargin: 16
        spacing: 16
        Row {
            Layout.alignment: Qt.AlignVCenter
            spacing: 4
            Text {
                id: countText
                text: showLog.count
                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true
            }
            Text {
                anchors.baseline: countText.baseline
                text: qsTr("件")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
        PlainButton {
            text: qsTr("CSVで書き出す")
            textSize: 13
            implicitHeight: 40
            enabled: showLog.canSave && showLog.count > 0
            onClicked: showLog.save()
        }
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.topMargin: 10
        wrapMode: Text.WordWrap
        text: showLog.message.length > 0 ? (showLog.failed ? "■ " : "") + showLog.message
              : !showLog.canSave ? (app.demo ? qsTr("デモ表示では書き出せません。") : qsTr("このPCではファイルを選ぶ窓を出せません。"))
              : ""
        color: showLog.message.length > 0 ? (showLog.failed ? Theme.stop : Theme.ink) : Theme.mute
        font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }
}
