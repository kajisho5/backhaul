import QtQuick
import QtQuick.Layouts
import Backhaul

// Remote control by OSC: off unless switched on here, and only with a list of allowed
// PCs or a password. Drawn as the way in, from the outside device to the slots: who may
// send, on which port, what came in, and what may be controlled.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int pageWidth: Math.min(width, 880)
    readonly property int textWidth: Math.min(width - 48, 720)
    property string portText: String(osc.port)
    readonly property bool portOk: /^[0-9]{4,5}$/.test(portText) && Number(portText) >= 1024 && Number(portText) <= 65535
    readonly property var operations: [
        { address: "/backhaul/slot/1/gain", value: "−6.0", what: qsTr("音量をdBで指定（−60〜＋12）") },
        { address: "/backhaul/slot/1/hold", value: qsTr("1 または 0"), what: qsTr("音止めにする、戻す") },
        { address: "/backhaul/slot/1/select", value: "", what: qsTr("操作画面でその枠を選ぶ") }
    ]

    // One stop on the way in: a dot on the line, a heading, and what belongs there.
    component Station: Item {
        id: station
        property string title: ""
        property string note: ""
        property bool first: false
        property bool last: false
        default property alias body: content.data
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        implicitHeight: content.implicitHeight + head.implicitHeight + 8 + (last ? 0 : 30)

        Rectangle {
            x: 15
            y: station.first ? 10 : 0
            width: 2
            height: station.last ? 10 : station.height - y
            color: Theme.ink
        }
        Rectangle {
            x: 8; y: 3
            width: 16; height: 16
            radius: 8
            color: station.first || station.last ? Theme.ink : Theme.bg
            border.width: 2
            border.color: Theme.ink
        }
        Flow {
            id: head
            x: 48
            width: parent.width - 48
            spacing: 12
            Text { text: station.title; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true }
            Text {
                visible: station.note.length > 0
                height: parent.children[0].height
                verticalAlignment: Text.AlignVCenter
                text: station.note
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
            }
        }
        ColumnLayout {
            id: content
            x: 48
            y: head.height + 8
            width: parent.width - 48
            spacing: 0
        }
    }

    TextMetrics { id: addressMetrics; font.family: app.sansFamily; font.pixelSize: Theme.px(14); text: "/backhaul/slot/1/select" }
    TextMetrics { id: valueMetrics; font.family: app.sansFamily; font.pixelSize: Theme.px(14); text: qsTr("1 または 0") }

    Text { text: qsTr("外部操作（OSC）"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true; Layout.bottomMargin: 6 }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        wrapMode: Text.WordWrap
        text: qsTr("標準では切で、起動のたびに切に戻ります。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
    }

    // ---- on or off ----
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 22; Layout.preferredHeight: 1; color: Theme.line }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 16
        Layout.bottomMargin: 16
        spacing: 20
        Text { Layout.preferredWidth: Math.max(150, implicitWidth); text: qsTr("OSCの受け付け"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true }
        Segmented {
            implicitHeight: 36
            Accessible.name: qsTr("OSCの受け付け")
            firstText: qsTr("入")
            secondText: qsTr("切")
            first: osc.enabled
            enabled: osc.enabled || (osc.canEnable && root.portOk)
            onChosen: (first) => osc.setEnabled(first)
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: osc.message.length > 0 ? (osc.failed ? "■ " : "") + osc.message
                  : !osc.canEnable ? qsTr("入にするには、許可するPCかパスワードのどちらかを決めてください。")
                  : ""
            color: osc.failed ? Theme.stop : (osc.message.length > 0 ? Theme.ink : Theme.mute)
            font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.preferredHeight: 1; color: Theme.line }

    // ---- the way in ----
    Item { Layout.preferredHeight: 28 }

    Station {
        first: true
        title: qsTr("外の機器")
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            wrapMode: Text.WordWrap
            text: qsTr("コントローラーや他のソフト。枠の音量、音止め、選択だけを操作できます。会議に入る、出る、設定を変えるなどはできません。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }

    Station {
        title: qsTr("誰が操作できるか")
        note: qsTr("入のあいだは変えられません")
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            wrapMode: Text.WordWrap
            text: qsTr("次の2つのうち、少なくとも1つを決めると入にできます。両方決めたときは、両方に合ったものだけを受け付けます。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        LabeledInput {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 14
            label: qsTr("許可するPCのIPアドレス（カンマか改行で区切る。192.168.10.0/24 のように範囲も書けます）")
            value: osc.allowText
            placeholder: "192.168.10.5, 192.168.10.0/24"
            maxLength: 400
            readOnly: osc.enabled
            onEdited: (text) => osc.setAllowText(text)
        }
        Text {
            visible: osc.allowError.length > 0
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 6
            wrapMode: Text.WordWrap
            text: "■ " + osc.allowError
            color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 14
            spacing: 10
            LabeledInput {
                id: passwordInput
                Layout.fillWidth: true
                label: qsTr("パスワード（8〜64文字）")
                secret: true
                maxLength: 64
                readOnly: osc.enabled
                placeholder: osc.hasPassword ? qsTr("決めてあります（入れ直すと変わります）") : ""
            }
            PlainButton {
                Layout.alignment: Qt.AlignBottom
                text: qsTr("決める")
                strong: true
                textSize: 13
                implicitHeight: 40
                enabled: !osc.enabled && passwordInput.text.length > 0
                onClicked: { osc.setPassword(passwordInput.text); if (!osc.failed) passwordInput.text = "" }
            }
            PlainButton {
                Layout.alignment: Qt.AlignBottom
                text: qsTr("消す")
                textSize: 13
                implicitHeight: 40
                enabled: !osc.enabled && osc.hasPassword
                onClicked: osc.clearPassword()
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 8
            wrapMode: Text.WordWrap
            text: (osc.hasPassword ? qsTr("パスワード：決めてあります") : qsTr("パスワード：なし"))
                  + (osc.hasPassword && !osc.passwordKept ? qsTr("（このPCには保存されません。起動のたびに決め直します）") : "")
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 2
            wrapMode: Text.WordWrap
            text: qsTr("パスワードは暗号化されずにネットワークを流れます。会場の回線に他の人がいるときは、IPアドレスも決めてください。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }

    Station {
        title: qsTr("ポート")
        note: qsTr("入のあいだは変えられません")
        RowLayout {
            spacing: 14
            LabeledInput {
                Layout.preferredWidth: 160
                Layout.maximumWidth: 160
                label: qsTr("UDPのポート番号")
                value: String(osc.port)
                maxLength: 5
                readOnly: osc.enabled
                onEdited: (text) => { root.portText = text; if (root.portOk) osc.setPort(Number(text)) }
            }
            Text {
                visible: !root.portOk
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 10
                text: "■ " + qsTr("1024〜65535の数字にしてください")
                color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
    }

    // What came in since it was switched on.
    Station {
        visible: osc.enabled
        title: qsTr("backhaul が受け付けた状況")
        RowLayout {
            spacing: 40
            ColumnLayout {
                spacing: 0
                Text { text: qsTr("操作した数"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
                Text { text: osc.handled; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true }
            }
            // Something was turned away: someone may be sending to the wrong place.
            ColumnLayout {
                spacing: 0
                Text {
                    text: (osc.refused > 0 ? "▲ " : "") + qsTr("断った数")
                    color: osc.refused > 0 ? Theme.warn : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: osc.refused > 0
                }
                Text { text: osc.refused; color: osc.refused > 0 ? Theme.warn : Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(20); font.bold: true }
            }
        }
        Text {
            visible: osc.lastRefusal.length > 0
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 6
            wrapMode: Text.WordWrap
            text: qsTr("最後に断った理由：%1").arg(osc.lastRefusal)
            color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
    }

    Station {
        last: true
        title: qsTr("枠への操作")
        Text {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            wrapMode: Text.WordWrap
            text: qsTr("枠の番号は画面の番号です（スライドは s）。パスワードを決めたときは、どの操作も、最初の値として文字列でパスワードを付けてください。")
            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: root.textWidth
            Layout.topMargin: 10
            Layout.bottomMargin: 6
            spacing: 16
            Text { Layout.preferredWidth: addressMetrics.advanceWidth; text: qsTr("送る先"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text { Layout.preferredWidth: valueMetrics.advanceWidth + 8; text: qsTr("値"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            Text { Layout.fillWidth: true; text: qsTr("できること"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        }
        Repeater {
            model: root.operations
            delegate: ColumnLayout {
                id: op
                required property var modelData
                Layout.fillWidth: true
                Layout.maximumWidth: root.textWidth
                spacing: 0
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 10; Layout.bottomMargin: 10
                    spacing: 16
                    Text { Layout.preferredWidth: addressMetrics.advanceWidth; text: op.modelData.address; color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
                    Text { Layout.preferredWidth: valueMetrics.advanceWidth + 8; text: op.modelData.value; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(14) }
                    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.modelData.what; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                }
            }
        }
        Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.textWidth; Layout.preferredHeight: 1; color: Theme.line }
    }
}
