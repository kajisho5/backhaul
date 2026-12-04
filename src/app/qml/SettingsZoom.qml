import QtQuick
import QtQuick.Layouts
import Backhaul

// Zoom: the way to a meeting drawn as a route, from the licence to the pictures arriving.
// Each stop of the route holds what is set there; what it means is written beside it.
// How the program behaves in a meeting comes below the route.
ColumnLayout {
    id: root
    spacing: 0
    property bool editingKeys: false
    property bool editingLicence: false
    // The fold-outs start open when what is inside them is in use.
    property bool ownKeysOpen: meeting.credentialsSaved
    property bool manualZakOpen: meeting.zak.length > 0
    // The demo picture shows a PC that is set up (nothing is asked from any server).
    readonly property bool sample: app.demo
    readonly property bool lActive: sample || licence.active
    readonly property bool zSignedIn: sample || licence.zoomSignedIn
    // The explanations stand in their own column when there is room, otherwise under each stop.
    readonly property int notesWidth: Math.round(330 * Math.min(Theme.textScale, 1.25))
    readonly property bool wide: width >= 560 + notesWidth + 40
    readonly property int pageWidth: 1120
    // Where the meeting stands, as one word for the route: "done", "now" (waiting on someone
    // else), "stop" (it failed) or "todo".
    readonly property bool waitingForPermission: meeting.step === 2

    // The licence and its Zoom sign-in are shared with other PCs: look again whenever this page is opened.
    onVisibleChanged: if (visible && !sample) licence.refresh()
    Component.onCompleted: if (visible && !sample) licence.refresh()

    // A heading inside a stop of the route.
    component Heading: Text {
        color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
    }
    // A quiet explanation.
    component Note: Text {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        lineHeight: 1.2
        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
    }
    // A fold-out opened and closed by its words.
    component Fold: Text {
        id: fold
        property bool open: false
        property string what: ""
        signal toggled()
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: foldArea.containsMouse || activeFocus ? Theme.ink : Theme.mute
        font.family: app.sansFamily; font.pixelSize: Theme.px(13)
        activeFocusOnTab: true
        topPadding: 6
        bottomPadding: 6
        Accessible.role: Accessible.Button
        Accessible.name: what + (open ? qsTr("閉じる") : qsTr("開く"))
        Accessible.onPressAction: fold.toggled()
        Keys.onReturnPressed: fold.toggled()
        Keys.onSpacePressed: fold.toggled()
        MouseArea { id: foldArea; anchors.fill: parent; hoverEnabled: true; onClicked: fold.toggled() }
    }
    // One stop of the route: its ring and the line on to the next stop, what is set there,
    // and the explanation beside it.
    component RouteStop: RowLayout {
        id: stop
        property string look: "todo"       // "done" | "now" | "stop" | "todo"
        property bool last: false
        property string label: ""
        // Inline components do not see the page's ids, so the page hands these in.
        property bool wide: true
        property int notesWidth: 330
        default property alias body: bodyColumn.data
        property alias notes: notesColumn.data
        Layout.fillWidth: true
        spacing: 18
        Accessible.role: Accessible.Grouping
        Accessible.name: label + "　" + (look === "done" ? qsTr("済み") : look === "now" ? qsTr("ここで止まっています")
                                         : look === "stop" ? qsTr("つながりませんでした") : qsTr("まだ"))
        Item {
            Layout.preferredWidth: 26
            Layout.fillHeight: true
            StageLine {
                visible: !stop.last
                down: true
                width: 4
                x: 13 - width / 2
                y: 30
                height: parent.height - y + 4
                look: stop.look === "done" ? "solid" : stop.look === "now" ? "warn" : stop.look === "stop" ? "stop" : "idle"
            }
            Rectangle {
                width: 26; height: 26; radius: 13
                color: stop.look === "done" ? Theme.ink : Theme.bg
                border.width: stop.look === "done" ? 0 : 2
                border.color: stop.look === "now" ? Theme.warn : stop.look === "stop" ? Theme.stop : Theme.ring
                Text {
                    anchors.centerIn: parent
                    visible: stop.look !== "todo"
                    text: stop.look === "done" ? "✓" : stop.look === "now" ? "▲" : "■"
                    color: stop.look === "done" ? Theme.bg : stop.look === "now" ? Theme.warn : Theme.stop
                    font.family: app.sansFamily; font.pixelSize: stop.look === "done" ? 14 : 10; font.bold: true
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            Layout.bottomMargin: stop.last ? 0 : 28
            columns: stop.wide ? 2 : 1
            columnSpacing: 40
            rowSpacing: 10
            ColumnLayout {
                id: bodyColumn
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 2
                spacing: 12
            }
            ColumnLayout {
                id: notesColumn
                Layout.preferredWidth: stop.wide ? stop.notesWidth : -1
                Layout.fillWidth: !stop.wide
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: stop.wide ? 4 : 0
                visible: children.length > 0
                spacing: 8
            }
        }
    }
    // A setting of the meeting's behaviour: its name and choice, and the explanation beside it.
    component Behaviour: Item {
        id: behaviour
        property string title: ""
        property string note: ""
        property bool wide: true
        property int notesWidth: 330
        property int pageWidth: 1120
        default property alias control: controlSlot.data
        Layout.fillWidth: true
        Layout.maximumWidth: behaviour.pageWidth
        implicitHeight: behaviourGrid.implicitHeight + 32
        GridLayout {
            id: behaviourGrid
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            columns: behaviour.wide ? 2 : 1
            columnSpacing: 40
            rowSpacing: 8
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 44
                spacing: 20
                Text {
                    Layout.preferredWidth: Math.round(200 * Math.min(Theme.textScale, 1.25))
                    wrapMode: Text.WordWrap
                    text: behaviour.title
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
                Item { id: controlSlot; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
                Item { Layout.fillWidth: true }
            }
            Note {
                Layout.preferredWidth: behaviour.wide ? behaviour.notesWidth : -1
                Layout.fillWidth: !behaviour.wide
                Layout.leftMargin: behaviour.wide ? 0 : 44
                text: behaviour.note
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
    }

    // The title, and where the route stands when it needs a hand.
    Flow {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 20
        Text { id: pageTitle; text: qsTr("Zoom接続"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(22); font.bold: true }
        Text {
            visible: root.waitingForPermission || meeting.failed
            height: pageTitle.height
            verticalAlignment: Text.AlignVCenter
            text: meeting.failed ? "■ " + meeting.statusText : "▲ " + qsTr("許可待ちで止まっています")
            color: meeting.failed ? Theme.stop : Theme.warn
            font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
        }
    }
    Text {
        visible: !meeting.available
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 10
        wrapMode: Text.WordWrap
        text: "▲ " + (app.demo ? qsTr("デモ表示では会議に参加しません。")
                              : qsTr("このプログラムには、Zoomにつなぐ部品が入っていません（Zoom Meeting SDKなしで作られたものです）。"))
        color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
    }

    // The column heads.
    Item {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        Layout.topMargin: 22
        Layout.bottomMargin: 14
        implicitHeight: routeHead.implicitHeight
        Text { id: routeHead; x: 44; text: qsTr("つながるまでの順路"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
        Text { visible: root.wide; x: parent.width - root.notesWidth; text: qsTr("説明"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.maximumWidth: root.pageWidth
        spacing: 0

        // 1. The licence: the usual way into meetings without Zoom keys on this PC.
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("ライセンス")
            look: root.lActive || meeting.credentialsSaved ? "done" : "todo"
            RowLayout {
                spacing: 14
                Heading { text: qsTr("ライセンス") }
                Text {
                    visible: root.lActive
                    text: licence.messageBad ? "▲ " + qsTr("要確認") : qsTr("有効")
                    color: licence.messageBad ? Theme.warn : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: licence.messageBad
                }
            }
            RowLayout {
                visible: root.lActive && !root.editingLicence
                Layout.fillWidth: true
                spacing: 10
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: "BH-····-····-····-·" + (root.sample ? "7Q2M" : licence.keyTail)
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.letterSpacing: 0.3
                }
                PlainButton { text: qsTr("入れ直す"); textSize: 13; implicitHeight: 32; Accessible.name: qsTr("ライセンスキーを入れ直す"); enabled: !meeting.busy && !licence.busy; onClicked: root.editingLicence = true }
                PlainButton { text: qsTr("このPCを外す"); textSize: 13; implicitHeight: 32; enabled: !meeting.busy && !licence.busy; onClicked: licence.deactivate() }
            }
            Text {
                visible: root.lActive && !root.editingLicence
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.sample ? qsTr("PC %1 / %2台　%3　このPC：%4").arg(2).arg(5).arg("2027-11-30" + qsTr(" まで")).arg("SAMPLE-PC-02")
                                  : qsTr("PC %1 / %2台　%3　このPC：%4").arg(licence.used).arg(licence.seats).arg(licence.expiresText).arg(licence.deviceName)
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            RowLayout {
                visible: licence.available && (!root.lActive || root.editingLicence)
                Layout.fillWidth: true
                spacing: 8
                LabeledInput { id: keyInput; Layout.fillWidth: true; label: qsTr("ライセンスキー"); placeholder: "BH-XXXXX-XXXXX-XXXXX-XXXXX"; maxLength: 64; readOnly: licence.busy }
                PlainButton {
                    Layout.alignment: Qt.AlignBottom
                    text: licence.busy ? qsTr("確かめています…") : qsTr("確かめて保存")
                    strong: true
                    textSize: 13
                    implicitHeight: 40
                    enabled: !licence.busy && keyInput.text.trim().length > 0
                    onClicked: licence.activate(keyInput.text)
                }
                PlainButton {
                    Layout.alignment: Qt.AlignBottom
                    visible: root.editingLicence
                    text: qsTr("やめる")
                    textSize: 13
                    implicitHeight: 40
                    onClicked: { keyInput.text = ""; root.editingLicence = false }
                }
            }
            Connections {
                target: licence
                // A key that was taken closes the field; a refused one stays for correcting.
                function onChanged() {
                    if (licence.active && !licence.busy && !licence.messageBad && keyInput.text.length > 0) {
                        keyInput.text = ""
                        root.editingLicence = false
                    }
                }
            }
            Text {
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.sample ? "" : !licence.available ? qsTr("このPCではライセンスを保管できないため、使えません（Windowsで使ってください）。") : licence.message
                color: licence.messageBad ? Theme.stop : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            // Buying, or more PCs: the sales site. Changing an existing plan is done on the
            // subscriber page linked in the e-mail that brought the key.
            Flow {
                Layout.fillWidth: true
                spacing: 12
                PlainButton { text: qsTr("料金とプラン"); textSize: 13; implicitHeight: 32; onClicked: licence.openPlans(app.language) }
                Fold {
                    width: Math.min(implicitWidth, parent.width)
                    open: root.ownKeysOpen
                    what: qsTr("自分で作ったZoomアプリの鍵を使う欄を")
                    text: qsTr("自分で作ったZoomアプリの鍵（Client ID と Secret）を使う") + (root.ownKeysOpen ? " ▾" : " ▸")
                    onToggled: root.ownKeysOpen = !root.ownKeysOpen
                }
            }
            Text {
                visible: root.ownKeysOpen
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: meeting.credentialsSupported
                    ? qsTr("Zoomの開発者ページで自分で作ったアプリの鍵です。入っている間は、ライセンスよりこちらを使います。このPCの資格情報の保管場所に入れ、設定ファイルには書きません。")
                    : qsTr("このOSでは鍵を安全に保管できないため、保存できません（Windowsで使ってください）。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            RowLayout {
                visible: root.ownKeysOpen && meeting.credentialsSaved && !root.editingKeys
                Layout.fillWidth: true
                spacing: 12
                Text { text: qsTr("保存済み"); color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: "ID：" + meeting.credentialHint
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                PlainButton { text: qsTr("入れ直す"); textSize: 13; implicitHeight: 32; enabled: !meeting.busy; onClicked: root.editingKeys = true }
                PlainButton { text: qsTr("消す"); textSize: 13; implicitHeight: 32; enabled: !meeting.busy; onClicked: meeting.clearCredentials() }
            }
            ColumnLayout {
                visible: root.ownKeysOpen && meeting.credentialsSupported && (!meeting.credentialsSaved || root.editingKeys)
                Layout.fillWidth: true
                spacing: 12
                LabeledInput { id: idInput; Layout.fillWidth: true; label: "Client ID"; maxLength: 100 }
                LabeledInput { id: secretInput; Layout.fillWidth: true; label: "Client Secret"; secret: true; maxLength: 200 }
                RowLayout {
                    spacing: 8
                    PlainButton {
                        text: qsTr("保存する")
                        strong: true
                        textSize: 13
                        implicitHeight: 36
                        enabled: idInput.text.trim().length > 0 && secretInput.text.trim().length > 0
                        onClicked: {
                            if (meeting.saveCredentials(idInput.text, secretInput.text)) {
                                idInput.text = ""
                                secretInput.text = ""
                                root.editingKeys = false
                                saveError.visible = false
                            } else {
                                saveError.visible = true
                            }
                        }
                    }
                    PlainButton {
                        visible: meeting.credentialsSaved
                        text: qsTr("やめる")
                        textSize: 13
                        implicitHeight: 36
                        onClicked: {
                            idInput.text = ""
                            secretInput.text = ""
                            root.editingKeys = false
                        }
                    }
                    Text { id: saveError; visible: false; text: "■ " + qsTr("保存できませんでした"); color: Theme.stop; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true }
                }
            }

            notes: [
                Note { text: qsTr("購入時に届いたライセンスキーを入れると、会議に入るための鍵をこのアプリが自動で受け取ります。キーはこのPCの資格情報の保管場所に入れ、設定ファイルやプロジェクトには書きません。") },
                Note { text: qsTr("料金とプラン：新しく買うときは、販売ページを開きます。台数やプランの変更と解約は、キーのメールにある「ご契約者ページ」からです。") }
            ]
        }

        // 2. The operator's Zoom account: what meetings of other accounts ask for.
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("Zoomアカウント")
            look: root.zSignedIn ? "done" : "todo"
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Heading { text: qsTr("Zoomアカウント") }
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: root.zSignedIn ? qsTr("サインイン済み") : qsTr("サインインしていません")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
                PlainButton { visible: root.zSignedIn; text: qsTr("サインアウト"); textSize: 13; implicitHeight: 32; enabled: !meeting.busy; onClicked: licence.signOut() }
            }
            Text {
                visible: root.zSignedIn
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("このライセンスのPCすべてで有効です。サインアウトも全PCに効きます")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            PlainButton {
                visible: licence.available && !root.zSignedIn
                text: licence.zoomWaiting ? qsTr("やめる") : qsTr("Zoomにサインイン")
                strong: !licence.zoomWaiting
                textSize: 13
                implicitHeight: 40
                enabled: root.lActive && !meeting.busy
                onClicked: licence.zoomWaiting ? licence.cancelSignIn() : licence.signIn()
            }
            Text {
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.sample ? ""
                      : licence.zoomMessage.length > 0 ? licence.zoomMessage
                      : !licence.available || root.zSignedIn ? ""
                      : !root.lActive ? qsTr("サインインは、ライセンスキーを入れてからできます。")
                      : qsTr("ブラウザが開きます。サインインして「許可」を押すと、この画面に戻ります。")
                color: licence.zoomMessageBad ? Theme.stop : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Fold {
                open: root.manualZakOpen
                what: qsTr("許可コードを手で貼る欄を")
                text: qsTr("サインインできないときは、許可コード（ZAK）を手で貼る") + (root.manualZakOpen ? " ▾" : " ▸")
                onToggled: root.manualZakOpen = !root.manualZakOpen
            }
            Text {
                visible: root.manualZakOpen
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("その日かぎりで使い、保存しません。サインイン済みのときは、自動で取ったものを優先します。")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            LabeledInput {
                visible: root.manualZakOpen
                Layout.fillWidth: true
                label: qsTr("許可コード（ZAK）")
                value: meeting.zak
                secret: true
                maxLength: 2000
                readOnly: meeting.busy
                onEdited: (text) => meeting.zak = text
            }

            notes: [
                Note { text: qsTr("どれか1台でサインインすれば、同じライセンスのPCすべてに効きます。ほかのアカウントが開いた会議に入るための許可（ZAK）を、入るたびにアプリが自動で取ります。自分のアカウントの会議だけなら、サインインは要りません。") }
            ]
        }

        // 3. The meeting.
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("会議")
            look: meeting.failed ? "stop" : meeting.busy ? "done" : "todo"
            RowLayout {
                Layout.fillWidth: true
                spacing: 14
                Heading { text: qsTr("会議") }
                Text {
                    visible: meeting.busy
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: qsTr("参加中なので変えられません")
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 16
                LabeledInput {
                    width: 220
                    label: qsTr("会議ID")
                    value: app.meetingId
                    placeholder: "123 4567 8901"
                    maxLength: 20
                    readOnly: meeting.busy
                    onEdited: (text) => app.meetingId = text
                }
                LabeledInput {
                    width: 160
                    label: qsTr("パスコード")
                    value: meeting.passcode
                    secret: true
                    maxLength: 64
                    readOnly: meeting.busy
                    onEdited: (text) => meeting.passcode = text
                }
                LabeledInput {
                    width: Math.min(240, parent.width)
                    label: qsTr("参加するときの名前")
                    value: app.joinName
                    maxLength: 40
                    readOnly: meeting.busy
                    onEdited: (text) => app.joinName = text
                }
            }
            Flow {
                Layout.fillWidth: true
                spacing: 14
                PlainButton {
                    id: joinButton
                    visible: !meeting.busy
                    text: qsTr("会議に入る")
                    strong: true
                    textSize: 14
                    implicitHeight: 40
                    enabled: meeting.canJoin
                    onClicked: meeting.join()
                }
                PlainButton {
                    id: leaveButton
                    visible: meeting.busy
                    text: qsTr("会議から出る")
                    tint: Theme.stop
                    textSize: 14
                    implicitHeight: 40
                    onClicked: meeting.leave()
                }
                Text {
                    height: meeting.busy ? leaveButton.height : joinButton.height
                    verticalAlignment: Text.AlignVCenter
                    text: (meeting.failed ? "■ " : root.waitingForPermission ? "▲ " : "") + meeting.statusText
                    color: meeting.failed ? Theme.stop : root.waitingForPermission ? Theme.warn : (meeting.step >= 2 ? Theme.ink : Theme.mute)
                    font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: meeting.failed || root.waitingForPermission
                }
                Text {
                    visible: meeting.busy && app.connected
                    height: leaveButton.height
                    verticalAlignment: Text.AlignVCenter
                    text: app.elapsed
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                wrapMode: Text.WordWrap
                text: meeting.detail
                color: meeting.failed ? Theme.stop : Theme.warn
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
            Text {
                Layout.fillWidth: true
                visible: text.length > 0 && meeting.busy
                wrapMode: Text.WordWrap
                text: meeting.joinNotice
                color: Theme.warn
                font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }

        // 4. to 7. What happens after "join", by itself.
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("Zoomの鍵が通った")
            look: meeting.step >= 1 ? "done" : "todo"
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Zoomの鍵が通った")
                color: meeting.step >= 1 ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
            }
            notes: [
                Note { text: qsTr("ライセンス（または自分の鍵）で作った入場券をZoomが確認すると進みます") }
            ]
        }
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("会議に入った")
            look: meeting.step >= 2 ? "done" : "todo"
            Flow {
                Layout.fillWidth: true
                spacing: 14
                Text {
                    id: inTitle
                    text: qsTr("会議に入った")
                    color: meeting.step >= 2 ? Theme.ink : Theme.mute
                    font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
                }
                Text {
                    visible: meeting.step >= 2 && app.meetingName.length > 0
                    width: Math.min(implicitWidth, parent.width)
                    height: inTitle.height
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: app.meetingName
                    color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                }
            }
        }
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("映像と音を受け取る許可")
            look: meeting.step >= 3 ? "done" : root.waitingForPermission ? "now" : "todo"
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: meeting.step === 2 ? qsTr("映像と音を受け取る許可を待っています")
                      : meeting.step >= 3 ? qsTr("映像と音を受け取る許可が出た") : qsTr("映像と音を受け取る許可")
                color: root.waitingForPermission ? Theme.warn : meeting.step >= 3 ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
            }
            Text {
                visible: meeting.step < 3
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("ホストに、この参加者「") + app.joinName + qsTr("」を共同ホストにしてもらってください")
                color: root.waitingForPermission ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(root.waitingForPermission ? 14 : 13)
            }
            notes: [
                Note { text: qsTr("共同ホストになると、次の段へ自動で進みます。このPCで押す物はありません。") }
            ]
        }
        RouteStop {
            wide: root.wide
            notesWidth: root.notesWidth
            label: qsTr("映像と音を受け取っている")
            look: meeting.step >= 3 ? "done" : "todo"
            last: true
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("映像と音を受け取っている")
                color: meeting.step >= 3 ? Theme.ink : Theme.mute
                font.family: app.sansFamily; font.pixelSize: Theme.px(15); font.bold: true
            }
            Text {
                visible: meeting.step < 3
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("許可が出ると自動で始まります")
                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
            }
        }
    }

    // How the program behaves in a meeting.
    Rectangle { Layout.fillWidth: true; Layout.maximumWidth: root.pageWidth; Layout.topMargin: 28; implicitHeight: 1; color: Theme.line }
    Heading {
        Layout.topMargin: 16
        Layout.bottomMargin: 4
        leftPadding: 44
        text: qsTr("会議中のふるまい")
    }
    Behaviour {
        wide: root.wide
        notesWidth: root.notesWidth
        pageWidth: root.pageWidth
        title: qsTr("受け取る映像の大きさ")
        note: qsTr("Zoomの決まりで、同時に受け取れるのは 1080p なら1人、720p なら2人、360p なら4人までです。「自動」は映している人数に合わせて一番大きいものを選びます。")
        Segmented {
            Accessible.name: qsTr("受け取る映像の大きさ")
            firstText: qsTr("自動")
            secondText: qsTr("720pまで")
            first: app.qualityAuto
            onChosen: (first) => app.qualityAuto = first
        }
    }
    Behaviour {
        wide: root.wide
        notesWidth: root.notesWidth
        pageWidth: root.pageWidth
        title: qsTr("回線が切れたとき")
        note: qsTr("回線が原因で会議から落ちたとき、同じ会議に自動で入り直します（10分まで）。主催者が会議を終えたときや、外されたときは入り直しません。")
        Segmented {
            Accessible.name: qsTr("回線が切れたとき")
            firstText: qsTr("入り直す")
            secondText: qsTr("入り直さない")
            first: app.rejoins
            onChosen: (first) => app.rejoins = first
        }
    }
    Behaviour {
        wide: root.wide
        notesWidth: root.notesWidth
        pageWidth: root.pageWidth
        title: qsTr("入室を知らせる")
        note: qsTr("枠に新しい人が入ったとき、画面の上に名前を数秒だけ出します。音は鳴らしません。会場へ出す音には何も混ざりません。")
        Segmented {
            Accessible.name: qsTr("入室を知らせる")
            firstText: qsTr("入")
            secondText: qsTr("切")
            first: app.tellsArrivals
            onChosen: (first) => app.tellsArrivals = first
        }
    }
}
