pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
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
        height: dock.panelHeight
        visible: dock.progress > 0
        anchors.right: dock.edgeIsRight ? parent.right : undefined
        anchors.left: dock.edgeIsRight ? undefined : parent.left

        ColumnLayout {
            anchors.fill: parent
            spacing: 0
            visible: auth.authenticated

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
                        property real lastDragY: 0
                        DragHandler {
                            target: null
                            enabled: dock.expanded && !dock.locked
                            onActiveChanged: parent.lastDragY = 0
                            onTranslationChanged: {
                                dock.moveBy(Math.round(translation.y - parent.lastDragY))
                                parent.lastDragY = translation.y
                            }
                        }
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
                        text: qsTr("Профіль")
                        onClicked: auth.logout()
                    }
                    ToolButton {
                        text: qsTr("Backup")
                        onClicked: backupPanel.visible = !backupPanel.visible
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
                id: backupPanel
                visible: false
                Layout.fillWidth: true
                contentItem: ColumnLayout {
                    Label { text: qsTr("Encrypted backup") }
                    TextField {
                        id: backupPassword
                        Layout.fillWidth: true
                        placeholderText: qsTr("Backup password (at least 8 characters)")
                        echoMode: TextInput.Password
                    }
                    RowLayout {
                        Button { text: qsTr("Export"); enabled: backupPassword.text.length >= 8; onClicked: exportDialog.open() }
                        Button { text: qsTr("Import"); enabled: backupPassword.text.length >= 8; onClicked: importDialog.open() }
                    }
                }
            }

            FileDialog {
                id: exportDialog
                fileMode: FileDialog.SaveFile
                title: qsTr("Save encrypted backup")
                nameFilters: [qsTr("NoteBar backup (*.nbex)")]
                defaultSuffix: "nbex"
                onAccepted: backup.exportTo(selectedFile, backupPassword.text)
            }
            FileDialog {
                id: importDialog
                fileMode: FileDialog.OpenFile
                title: qsTr("Import backup")
                nameFilters: [qsTr("NoteBar backup (*.nbex)")]
                onAccepted: backup.importFrom(selectedFile, backupPassword.text)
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
            property real lastDragY: 0
            visible: dock.expanded
            z: 15
            width: parent.width
            height: 10
            anchors.bottom: parent.bottom
            color: root.palette.mid
            opacity: 0.75
            DragHandler {
                target: null
                enabled: dock.expanded
                onActiveChanged: parent.lastDragY = 0
                onTranslationChanged: {
                    dock.resizeBy(Math.round(translation.y - parent.lastDragY))
                    parent.lastDragY = translation.y
                }
            }
        }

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

        Pane {
            anchors.fill: parent
            visible: !auth.authenticated
            z: 20

            contentItem: ScrollView {
                id: authFormScroll
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                width: authFormScroll.availableWidth
                spacing: 10
                Label {
                    Layout.fillWidth: true
                    text: qsTr("NoteBar — профіль")
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                }
                ComboBox {
                    Layout.fillWidth: true
                    model: auth.profiles
                    textRole: "username"
                    onActivated: usernameField.text = currentText
                }
                TextField {
                    id: usernameField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Ім’я профілю")
                    text: auth.initialPasswordSetupRequired ? "Default" : ""
                    selectByMouse: true
                }
                TextField {
                    id: passwordField
                    Layout.fillWidth: true
                    placeholderText: auth.passwordSetupRequiredFor(usernameField.text)
                                     ? qsTr("Створіть пароль (не менше 8 символів)")
                                     : qsTr("Пароль")
                    echoMode: TextInput.Password
                    selectByMouse: true
                    onAccepted: {
                        if (auth.passwordSetupRequiredFor(usernameField.text))
                            auth.setInitialPassword(usernameField.text, text)
                        else
                            auth.login(usernameField.text, text)
                    }
                }
                Button {
                    Layout.fillWidth: true
                    visible: auth.passwordSetupRequiredFor(usernameField.text)
                    text: qsTr("Задати пароль і ввійти")
                    highlighted: true
                    onClicked: auth.setInitialPassword(usernameField.text, passwordField.text)
                }
                Button {
                    Layout.fillWidth: true
                    visible: !auth.passwordSetupRequiredFor(usernameField.text)
                    text: qsTr("Увійти")
                    highlighted: true
                    onClicked: auth.login(usernameField.text, passwordField.text)
                }
                Button {
                    Layout.fillWidth: true
                    visible: true
                    enabled: usernameField.text.trim().length > 0 && passwordField.text.length >= 8
                    text: qsTr("Створити профіль")
                    onClicked: auth.createProfile(usernameField.text, passwordField.text)
                }
                Label {
                    id: authErrorLabel
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    color: "#b3261e"
                    horizontalAlignment: Text.AlignHCenter
                }
                }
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
            enabled: dock.collapsed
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

    Connections {
        target: auth
        function onLoginFailed(message) { authErrorLabel.text = message }
        function onAuthenticatedChanged() {
            authErrorLabel.text = ""
            passwordField.clear()
        }
    }

    Connections {
        target: backup
        function onOperationFinished(success, message) { toast.show(message) }
    }
}
