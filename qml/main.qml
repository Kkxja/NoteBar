import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"

ApplicationWindow {
    id: root

    visible: true
    width: 380
    height: 640
    minimumWidth: 300
    minimumHeight: 360
    title: qsTr("NoteBar")

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8

            Label {
                text: qsTr("NoteBar")
                font.bold: true
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("записів: %1").arg(itemModel.count)
                opacity: 0.6
            }
            ToolButton {
                text: addPanel.visible ? qsTr("Закрити") : qsTr("Нова нотатка")
                onClicked: {
                    addPanel.visible = !addPanel.visible
                    if (addPanel.visible) {
                        noteField.forceActiveFocus()
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Панель додавання нотатки вручну.
        Pane {
            id: addPanel

            visible: false
            Layout.fillWidth: true

            contentItem: ColumnLayout {
                spacing: 8

                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 90

                    TextArea {
                        id: noteField
                        placeholderText: qsTr("Текст нотатки")
                        wrapMode: TextArea.Wrap
                        selectByMouse: true
                    }
                }
                RowLayout {
                    Layout.fillWidth: true

                    CheckBox {
                        id: pinNew
                        text: qsTr("Закріпити")
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Button {
                        text: qsTr("Додати")
                        highlighted: true
                        enabled: noteField.text.trim().length > 0
                        onClicked: {
                            itemModel.addNote(noteField.text, pinNew.checked)
                            noteField.clear()
                            pinNew.checked = false
                            addPanel.visible = false
                        }
                    }
                }
            }
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            topMargin: 8
            bottomMargin: 8
            model: itemModel
            delegate: ItemCard {}

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 48
                visible: list.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                opacity: 0.6
                text: qsTr("Історія порожня. Скопіюйте щось (Ctrl+C) або додайте нотатку.")
            }
        }
    }

    // Коротке повідомлення про помилку дії.
    Rectangle {
        id: toast

        property alias text: toastLabel.text

        function show(message) {
            text = message
            visible = true
            toastTimer.restart()
        }

        visible: false
        z: 10
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        width: Math.min(parent.width - 32, toastLabel.implicitWidth + 24)
        height: toastLabel.implicitHeight + 16
        radius: 6
        color: root.palette.toolTipBase
        border.color: root.palette.mid

        Label {
            id: toastLabel
            anchors.centerIn: parent
            width: parent.width - 24
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: root.palette.toolTipText
        }
        Timer {
            id: toastTimer
            interval: 3500
            onTriggered: toast.visible = false
        }
    }

    Connections {
        target: itemModel

        function onActionFailed(message) {
            toast.show(message)
        }
    }
}