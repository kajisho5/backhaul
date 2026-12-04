import QtQuick
import QtQuick.Layouts
import Backhaul

// Operator screen of the single-output roles (one person, two-shot, slide): on the left the
// road from Zoom to the monitor and, under it, the picture as it goes out; on the right the
// few controls of the role, along the same road (who comes in, the slot, the output).
RowLayout {
    id: root
    readonly property bool twoShot: app.role === "twoshot"
    readonly property bool slide: app.role === "slide"
    readonly property var rows: twoShot ? [app.twoShotLeft, app.twoShotRight] : [app.roleRow]
    // The stretch from Zoom takes the worst state of the slots it carries. The totals are read
    // first so that a change of any slot's state asks again.
    readonly property string arriveLook: {
        const all = app.slotList.stoppedCount + app.slotList.unsteadyCount
        if (all < 0) return "solid"
        return app.slotList.stoppedAmong(rows) > 0 ? "stop" : app.slotList.unsteadyAmong(rows) > 0 ? "warn" : "solid"
    }
    readonly property string outName: app.roleOutputChoice > 0 ? app.roleOutputChoices[app.roleOutputChoice] || "" : ""
    spacing: 0

    ColumnLayout {
        id: main
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 0

        RoleRoad { Layout.fillWidth: true }

        // As large as the space allows.
        RoleTile {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.topMargin: 22
            Layout.bottomMargin: 24
        }
    }

    Rectangle { Layout.fillHeight: true; Layout.preferredWidth: 1; color: Theme.line }

    Flickable {
        Layout.fillWidth: false
        Layout.minimumWidth: 340
        Layout.preferredWidth: 340
        Layout.maximumWidth: 340
        Layout.fillHeight: true
        contentHeight: side.implicitHeight + 48
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        ColumnLayout {
            id: side
            x: 20; y: 20
            width: parent.width - 40
            spacing: 0

            // ---- where it comes in: who (one person), which two, or whose screen ----
            RailStretch {
                node: "start"
                look: root.arriveLook
                bottomGap: 22
                z: 3

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Text {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: root.slide ? qsTr("Zoomの共有画面") : root.twoShot ? qsTr("Zoomの参加者から並べる2人") : qsTr("Zoomの参加者から出す人")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                    Text {
                        visible: !root.slide && !root.twoShot
                        text: app.participantCount + qsTr("人")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                    }
                }

                // What has gone wrong with the slots of this role, by shape, words and colour.
                Repeater {
                    model: app.slotList
                    delegate: ColumnLayout {
                        id: trouble
                        required property int index
                        required property string zoomName
                        required property string state
                        required property string stateText
                        required property bool isShare
                        readonly property bool used: root.rows.indexOf(index) >= 0
                        readonly property bool bad: state === "lost" || state === "unstable"
                        visible: root.slide ? used : (used && bad)
                        Layout.fillWidth: true
                        Layout.topMargin: root.slide ? 2 : 8
                        spacing: 2
                        // The slide: whose screen it is, always.
                        Text {
                            visible: root.slide
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: trouble.zoomName.length > 0 ? trouble.zoomName : qsTr("共有なし")
                            color: trouble.zoomName.length > 0 ? Theme.ink : Theme.mute
                            font.family: app.sansFamily; font.pixelSize: Theme.px(16); font.bold: true
                        }
                        Text {
                            visible: trouble.bad
                            Layout.fillWidth: true
                            Layout.topMargin: root.slide ? 6 : 0
                            wrapMode: Text.WordWrap
                            text: Theme.stateMark(trouble.state)
                                  + (root.twoShot ? (trouble.index === app.twoShotLeft ? qsTr("左") : qsTr("右")) + "　" : "")
                                  + (root.slide ? "" : trouble.zoomName + "　")
                                  + (trouble.state === "lost" ? (trouble.isShare ? qsTr("共有停止") : qsTr("回線切れ")) : trouble.stateText)
                            color: Theme.stateInk(trouble.state)
                            font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: true
                        }
                        Text {
                            visible: text.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            lineHeight: 1.2
                            text: root.slide ? (trouble.state === "lost" ? qsTr("共有が止まりました。だれかが共有を始めると、自動でその画面に切り替わります。")
                                                : qsTr("だれかが画面共有を始めると、その画面を出します。共有する人が替わると、自動で新しい共有に切り替わります。"))
                                  : trouble.state === "lost" && !root.twoShot ? qsTr("ほかの人に替えるときは、下の「この人を出す」を押します。") : ""
                            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                    }
                }

                // ---- one person: who ----
                ColumnLayout {
                    visible: !root.twoShot && !root.slide
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    spacing: 0
                    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.line }
                    Text {
                        visible: app.participantCount === 0
                        Layout.fillWidth: true
                        Layout.topMargin: 12
                        wrapMode: Text.WordWrap
                        text: app.connected ? qsTr("まだだれもいません。") : qsTr("会議に参加すると、ここに参加者が並びます（設定 → Zoom接続）。")
                        color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13)
                    }
                    Repeater {
                        model: app.participants
                        delegate: Item {
                            id: person
                            required property int index
                            required property string name
                            required property string tag
                            required property bool inSlot
                            required property bool isSelf
                            // Anyone but this PC itself can be shown, hosts included (a chairperson often hosts).
                            readonly property bool canShow: !inSlot && !isSelf
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.max(40, showButton.height + 12)
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                width: parent.width - (person.canShow ? showButton.width + 8 : 60) - (roleTag.visible ? roleTag.width + 8 : 0)
                                text: person.name
                                elide: Text.ElideRight
                                color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(13); font.bold: person.inSlot
                            }
                            Text {
                                visible: !person.canShow
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: parent.right
                                text: person.inSlot ? qsTr("出力中") : person.tag
                                color: person.inSlot ? Theme.ink : Theme.mute
                                font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: person.inSlot
                            }
                            Text {
                                id: roleTag
                                visible: person.canShow && (person.tag === qsTr("主催") || person.tag === qsTr("共同"))
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: showButton.left
                                anchors.rightMargin: 8
                                text: person.tag
                                color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(11)
                            }
                            PlainButton {
                                id: showButton
                                visible: person.canShow
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: parent.right
                                text: qsTr("この人を出す")
                                strong: true
                                implicitHeight: 28
                                Accessible.name: person.name + qsTr("を出す")
                                onClicked: app.assignTo(0, person.index)
                            }
                            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.line }
                        }
                    }
                }

                // ---- two-shot: who is left and right ----
                ColumnLayout {
                    visible: root.twoShot
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 6
                    z: 3
                    Text { Layout.topMargin: 6; text: qsTr("左"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Dropdown {
                        Layout.fillWidth: true
                        z: open ? 20 : 0
                        name: qsTr("左に出す人")
                        options: app.pickNames
                        current: app.twoShotLeftPick
                        dimmed: current === 0
                        onPicked: (i) => app.pickForSlot(app.twoShotLeft, i)
                    }
                    PlainButton {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.topMargin: 2
                        text: qsTr("⇅ 左右を入れ替える")
                        textSize: 13
                        implicitHeight: 32
                        onClicked: app.swapTwoShot()
                    }
                    Text { text: qsTr("右"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                    Dropdown {
                        Layout.fillWidth: true
                        z: open ? 20 : 0
                        name: qsTr("右に出す人")
                        options: app.pickNames
                        current: app.twoShotRightPick
                        dimmed: current === 0
                        onPicked: (i) => app.pickForSlot(app.twoShotRight, i)
                    }
                }
            }

            // ---- this PC's slot: the name card, how two are put together, how a slide is fitted ----
            RailStretch {
                node: "circle"
                nodeText: root.slide ? "S" : root.twoShot ? "1 2" : "1"
                bottomGap: 22
                z: 2
                Text {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 24
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: root.slide ? qsTr("枠 S") : root.twoShot ? qsTr("枠 1 と 枠 2 をまとめる") : qsTr("枠 1")
                    color: Theme.ink; font.family: app.sansFamily; font.pixelSize: Theme.px(14); font.bold: true
                }
                // The name on the name card: one per person.
                Repeater {
                    model: app.slotList
                    delegate: ColumnLayout {
                        id: nameField
                        required property int index
                        required property string label
                        readonly property string side: !root.twoShot ? "" : (index === app.twoShotLeft ? qsTr("左：") : qsTr("右："))
                        visible: !root.slide && root.rows.indexOf(index) >= 0
                        Layout.fillWidth: true
                        Layout.topMargin: root.twoShot && index === app.twoShotRight ? 12 : 8
                        spacing: 0
                        LabeledInput {
                            Layout.fillWidth: true
                            label: nameField.side + qsTr("名前（待機中とカメラオフのときに表示）")
                            value: nameField.label
                            maxLength: 40
                            onEdited: (text) => app.setLabel(nameField.index, text)
                        }
                    }
                }
                Text { visible: root.slide; Layout.fillWidth: true; Layout.topMargin: 8; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("画面の形が16:9でないとき"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RailChoices {
                    visible: root.slide
                    stacked: true
                    name: qsTr("画面の形が16:9でないとき")
                    options: [qsTr("全体を見せる（黒帯）"), qsTr("16:9に切る")]
                    current: app.cropSlides ? 1 : 0
                    onPicked: (index) => app.cropSlides = index === 1
                }
                ShareCursorChoice {
                    visible: root.slide
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    textSize: 13
                }
                Text { visible: root.twoShot; Layout.fillWidth: true; Layout.topMargin: 14; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("並べ方"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RailChoices {
                    visible: root.twoShot
                    stacked: true
                    name: qsTr("並べ方")
                    options: [qsTr("縦長に切って大きく"), qsTr("16:9のまま並べる")]
                    current: app.twoShotFill ? 0 : 1
                    onPicked: (index) => app.twoShotFill = index === 0
                }
                Text { visible: root.twoShot; Layout.fillWidth: true; Layout.topMargin: 14; Layout.bottomMargin: 6; wrapMode: Text.WordWrap; text: qsTr("片方がカメラオフのとき"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                RailChoices {
                    visible: root.twoShot
                    stacked: true
                    name: qsTr("片方がカメラオフのとき")
                    options: [qsTr("名前カード"), qsTr("もう1人を全画面")]
                    current: app.twoShotSolo ? 1 : 0
                    onPicked: (index) => app.twoShotSolo = index === 1
                }
            }

            // ---- where it goes out ----
            RailStretch {
                bottomGap: 10
                Text { text: qsTr("会場への出口"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12) }
            }
            RailStretch {
                node: "branch"
                last: true
                bottomGap: 0
                z: 1
                RailExit {
                    name: root.outName.length > 0 ? root.outName : qsTr("モニター")
                    note: root.outName.length > 0 ? qsTr("出力中") : qsTr("出していません")
                    noteColor: root.outName.length > 0 ? Theme.mute : Theme.warn
                    noteStrong: root.outName.length === 0
                }
                Text { Layout.fillWidth: true; Layout.topMargin: 8; Layout.bottomMargin: 6; text: qsTr("出力先のモニター"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                Dropdown {
                    Layout.fillWidth: true
                    z: open ? 20 : 0
                    name: qsTr("出力先のモニター")
                    options: app.roleOutputChoices
                    current: app.roleOutputChoice
                    dimmed: current === 0
                    onPicked: (i) => app.setRoleOutputChoice(i)
                }
                Text {
                    visible: app.roleOutputChoices.length < 2 && !app.demo
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    wrapMode: Text.WordWrap
                    text: "▲ " + qsTr("出力に使えるモニターがつながっていません。")
                    color: Theme.warn; font.family: app.sansFamily; font.pixelSize: Theme.px(12); font.bold: true
                }

                // What to show when the line drops: one choice per person.
                Repeater {
                    model: app.slotList
                    delegate: ColumnLayout {
                        id: one
                        required property int index
                        required property string state
                        required property string videoOut
                        required property bool freezeOnLoss
                        required property int lossPolicy
                        readonly property string side: !root.twoShot ? "" : (index === app.twoShotLeft ? qsTr("左：") : qsTr("右："))
                        readonly property string standIn: videoOut === "freeze" ? (root.slide ? qsTr("最後の画面で静止") : qsTr("静止"))
                                                        : videoOut === "card" ? qsTr("名前カード")
                                                        : videoOut === "image" ? qsTr("画像")
                                                        : videoOut === "black" ? qsTr("黒") : ""
                        visible: root.rows.indexOf(index) >= 0
                        Layout.fillWidth: true
                        Layout.topMargin: root.twoShot && index === app.twoShotRight ? 12 : 14
                        spacing: 6
                        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; text: root.slide ? qsTr("共有が止まったとき") : one.side + qsTr("回線切れ時"); color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(13) }
                        RailChoices {
                            stacked: root.slide
                            name: root.slide ? qsTr("共有が止まったとき") : one.side + qsTr("回線切れ時")
                            options: root.slide ? [qsTr("最後の画面で静止"), qsTr("黒")] : [qsTr("静止"), qsTr("名前カード"), qsTr("画像")]
                            current: root.slide ? (one.freezeOnLoss ? 0 : 1) : one.lossPolicy
                            onPicked: (index) => { if (root.slide) app.setFreezeOnLoss(one.index, index === 0); else app.setLossPolicy(one.index, index) }
                        }
                        Text {
                            visible: one.state === "lost" && one.standIn.length > 0
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("いま「%1」で出しています").arg(one.standIn)
                            color: Theme.mute; font.family: app.sansFamily; font.pixelSize: Theme.px(12)
                        }
                    }
                }
                LabeledInput {
                    visible: root.slide
                    Layout.fillWidth: true
                    Layout.topMargin: 14
                    label: qsTr("まだ共有がないときに出す文字（空にすると黒）")
                    value: app.standbyText
                    maxLength: 24
                    onEdited: (text) => app.standbyText = text
                }
            }
        }
    }
}
