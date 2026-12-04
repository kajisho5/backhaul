import QtQuick
import QtQuick.Layouts
import Backhaul

// Remote control by OSC: off unless switched on here, and only with a list of allowed
// PCs or a password. What may be controlled is listed at the bottom.
ColumnLayout {
    id: root
    spacing: 0
    readonly property int textWidth: Math.min(width, 720)
    property string portText: String(osc.port)
    readonly property bool portOk: /^[0-9]{4,5}$/.test(portText) && Number(portText) >= 1024 && Number(portText) <= 65535

    Text { text: qsTr("外部操作（OSC）"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 22; font.bold: true; Layout.bottomMargin: 20 }

    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 18
        wrapMode: Text.WordWrap
        text: qsTr("コントローラーや他のソフトから、枠の音量・音止め・選択だけを操作できます。会議に入る・出る、設定を変えるなどはできません。標準では切で、起動のたびに切に戻ります。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13
    }

    RowLayout {
        Layout.bottomMargin: 10
        spacing: 14
        Text { Layout.preferredWidth: 160; text: qsTr("OSCの受け付け"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 15; font.bold: true }
        Segmented {
            implicitHeight: 36
            Accessible.name: qsTr("OSCの受け付け")
            firstText: qsTr("入")
            secondText: qsTr("切")
            first: osc.enabled
            enabled: osc.enabled || (osc.canEnable && root.portOk)
            onChosen: (first) => osc.setEnabled(first)
        }
    }
    Text {
        visible: text.length > 0
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 18
        wrapMode: Text.WordWrap
        text: osc.message.length > 0 ? osc.message
              : !osc.canEnable ? qsTr("入にするには、許可するPCかパスワードのどちらかを決めてください。")
              : ""
        color: osc.failed ? Theme.stop : (osc.message.length > 0 ? Theme.ink : Theme.mute)
        font.family: app.sansFamily; font.pixelSize: 13
    }

    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.textWidth; Layout.preferredHeight: 1; color: Theme.line }

    // Who may send. At least one of the two below is needed.
    Text { Layout.topMargin: 22; Layout.bottomMargin: 6; text: qsTr("誰が操作できるか"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 16; font.bold: true }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 14
        wrapMode: Text.WordWrap
        text: qsTr("次の2つのうち、少なくとも1つを決めると入にできます。両方決めたときは、両方に合ったものだけを受け付けます。入のあいだは変えられません。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13
    }
    LabeledInput {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 6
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
        Layout.bottomMargin: 6
        wrapMode: Text.WordWrap
        text: osc.allowError
        color: Theme.stop; font.family: app.sansFamily; font.pixelSize: 13
    }
    RowLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.topMargin: 10
        spacing: 10
        LabeledInput {
            Layout.fillWidth: true
            id: passwordInput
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
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13
    }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.topMargin: 8
        wrapMode: Text.WordWrap
        text: qsTr("パスワードは暗号化されずにネットワークを流れます。会場の回線に他の人がいるときは、IPアドレスも決めてください。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13
    }

    Text { Layout.topMargin: 26; Layout.bottomMargin: 8; text: qsTr("ポート"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 16; font.bold: true }
    RowLayout {
        spacing: 14
        LabeledInput {
            Layout.preferredWidth: 140
            Layout.maximumWidth: 140
            label: qsTr("UDPのポート番号")
            value: String(osc.port)
            maxLength: 5
            readOnly: osc.enabled
            onEdited: (text) => { root.portText = text; if (root.portOk) osc.setPort(Number(text)) }
        }
        Text {
            Layout.alignment: Qt.AlignBottom
            Layout.bottomMargin: 10
            text: root.portOk ? "" : qsTr("1024〜65535の数字にしてください")
            color: Theme.stop; font.family: app.sansFamily; font.pixelSize: 13
        }
    }

    // What came in since it was switched on.
    Text { visible: osc.enabled; Layout.topMargin: 26; Layout.bottomMargin: 8; text: qsTr("受け付けた状況"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 16; font.bold: true }
    Text {
        visible: osc.enabled
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        wrapMode: Text.WordWrap
        text: qsTr("操作した数：%1　　断った数：%2").arg(osc.handled).arg(osc.refused)
              + (osc.lastRefusal.length > 0 ? "\n" + qsTr("最後に断った理由：%1").arg(osc.lastRefusal) : "")
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 13
    }

    Text { Layout.topMargin: 30; Layout.bottomMargin: 8; text: qsTr("できる操作"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: 16; font.bold: true }
    Text {
        Layout.fillWidth: true
        Layout.maximumWidth: root.textWidth
        Layout.bottomMargin: 10
        wrapMode: Text.WordWrap
        text: qsTr("枠の番号は画面の番号です（スライドは s）。パスワードを決めたときは、どの操作も、最初の値として文字列でパスワードを付けてください。")
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13
    }
    Repeater {
        model: [
            { address: "/backhaul/slot/1/gain", value: "-6.0", what: qsTr("音量をdBで指定（-60〜+12）") },
            { address: "/backhaul/slot/1/hold", value: "1 / 0", what: qsTr("音止めにする／戻す") },
            { address: "/backhaul/slot/1/select", value: "", what: qsTr("操作画面でその枠を選ぶ") }
        ]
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
                spacing: 14
                Text { Layout.preferredWidth: 250; text: op.modelData.address + (op.modelData.value.length > 0 ? "  " + op.modelData.value : ""); color: Theme.ink; font.family: app.monoFamily; font.pixelSize: 13 }
                Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: op.modelData.what; color: Theme.mute; font.family: app.sansFamily; font.pixelSize: 13 }
            }
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.textWidth; Layout.preferredHeight: 1; color: Theme.line }
}
