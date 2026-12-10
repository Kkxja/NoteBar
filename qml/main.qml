pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "components"
import "theme" as Theme

ApplicationWindow {
    id: root

    // Вікно показує C++ (DockController::attachWindow) після застосування стилю й геометрії.
    visible: false
    title: qsTr("NoteBar")
    color: Theme.Theme.window

    onActiveChanged: dock.setActive(active)

    Shortcut {
        sequence: "Esc"
        onActivated: dock.collapse()
    }

    // Панель має сталу ширину й притиснута до краю, до якого прикріплене вікно.
    // Вікно лише відкриває більшу або меншу її частину, тож під час висування
    // вміст не перекомпоновується.
    Item {
        id: panel

        width: dock.panelWidth
        height: parent.height
        visible: dock.progress > 0
        anchors.right: dock.edgeIsRight ? parent.right : undefined
        anchors.left: dock.edgeIsRight ? undefined : parent.left

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            ToolBar {
                Layout.fillWidth: true

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 4
                    spacing: 0

                    Label {
                        text: qsTr("NoteBar · %1").arg(itemModel.count)
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    ToolButton {
                        text: addPanel.visible ? qsTr("Закрити") : qsTr("Нова")
                        onClicked: {
                            addPanel.visible = !addPanel.visible
                            if (addPanel.visible) {
                                noteField.forceActiveFocus()
                            }
                        }
                    }
                    // Поки панель утримується, вона не ховається сама (лише по Esc).
                    ToolButton {
                        text: dock.locked ? qsTr("Відпустити") : qsTr("Утримувати")
                        onClicked: dock.locked = !dock.locked
                    }
                    ToolButton {
                        text: qsTr("Вийти")
                        onClicked: Qt.quit()
                    }
                }
            }

            // Панель додавання нотатки вручну.
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8

                ButtonGroup { id: kindGroup }
                Repeater {
                    model: [
                        { label: qsTr("Усе"), kind: "all" },
                        { label: qsTr("Текст"), kind: "text" },
                        { label: qsTr("URL"), kind: "url" },
                        { label: qsTr("Медіа"), kind: "image" }
                    ]
                    ToolButton {
                        required property var modelData
                        text: modelData.label
                        checkable: true
                        checked: itemModel.kindFilter === modelData.kind
                        ButtonGroup.group: kindGroup
                        onClicked: itemModel.kindFilter = modelData.kind
                    }
                }
                ToolButton {
                    text: itemModel.newestFirst ? qsTr("Спочатку нові") : qsTr("Спочатку старі")
                    onClicked: itemModel.newestFirst = !itemModel.newestFirst
                }
            }

            TabBar {
                id: contentTabs
                Layout.fillWidth: true
                currentIndex: 0
                TabButton { text: qsTr("Останні") }
                TabButton { text: qsTr("Закріплені") }
                TabButton { text: qsTr("Папки") }
                onCurrentIndexChanged: {
                    itemModel.pinnedOnly = currentIndex === 1
                    itemModel.foldersOnly = currentIndex === 2
                    if (currentIndex !== 2) itemModel.folderFilter = ""
                }
            }

            ComboBox {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                visible: contentTabs.currentIndex === 2
                editable: true
                model: itemModel.folderNames
                displayText: itemModel.folderFilter.length > 0 ? itemModel.folderFilter : qsTr("Усі папки")
                onAccepted: itemModel.folderFilter = currentText
                onActivated: itemModel.folderFilter = currentText
            }

            TextField {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                placeholderText: qsTr("Пошук")
                text: itemModel.searchText
                onTextEdited: itemModel.searchText = text
            }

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
    }

    // Тонка смужка, поки панель згорнута: щезає в міру висування.
    Rectangle {
        id: handle

        anchors.fill: parent
        color: root.palette.highlight
        opacity: 1 - dock.progress
        visible: opacity > 0
    }

    // Наведення курсора керує висуванням і ховання, клік по смужці відкриває відразу.
    Item {
        anchors.fill: parent

        HoverHandler {
            onHoveredChanged: dock.setHovered(hovered)
        }
        TapHandler {
            onTapped: {
                if (dock.collapsed) {
                    dock.expand()
                }
            }
        }
    }

    Connections {
        target: itemModel

        function onActionFailed(message) {
            toast.show(message)
        }
    }
}
