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

        anchors.fill: parent
        visible: dock.progress > 0

        Rectangle {
            anchors.fill: parent
            color: Theme.Theme.window
            radius: 13
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 8
            color: Theme.Theme.surface
            radius: 10
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 8
            spacing: 0
            visible: auth.authenticated

            ToolBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                padding: 4
                background: Rectangle {
                    color: Theme.Theme.window
                    radius: 9
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 8
                    spacing: 6

                    Label {
                        text: qsTr("NoteBar")
                        font.pixelSize: 20
                        color: Theme.Theme.surface
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                        property real lastDrag: 0
                        DragHandler {
                            target: null
                            enabled: dock.expanded && !dock.locked
                            onActiveChanged: {
                                parent.lastDrag = 0
                                dock.resetMoveRemainder()
                            }
                            onTranslationChanged: {
                                const axisOffset = dock.verticalEdge ? translation.y : translation.x
                                dock.moveBy(axisOffset - parent.lastDrag)
                                parent.lastDrag = axisOffset
                            }
                        }
                    }
                    ToolButton {
                        text: addPanel.visible ? "\u00d7" : "+"
                        Accessible.name: addPanel.visible ? qsTr("Close") : qsTr("New note")
                        font.pixelSize: 24
                        font.bold: true
                        palette.buttonText: Theme.Theme.accent
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                        onClicked: {
                            addPanel.visible = !addPanel.visible
                            if (addPanel.visible) {
                                noteField.forceActiveFocus()
                            }
                        }
                    }
                    // Поки панель утримується, вона не ховається сама (лише по Esc).
                    ToolButton {
                        text: "\u25c6"
                        Accessible.name: dock.locked ? qsTr("Unpin panel") : qsTr("Pin panel")
                        font.pixelSize: 19
                        palette.buttonText: Theme.Theme.accent
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                        onClicked: dock.locked = !dock.locked
                    }
                    ComboBox {
                        model: ["\u2190", "\u2192", "\u2191", "\u2193"]
                        currentIndex: ["left", "right", "top", "bottom"].indexOf(dock.dockEdge)
                        onActivated: function(index) { dock.setDockEdge(["left", "right", "top", "bottom"][index]) }
                        implicitWidth: 42
                        implicitHeight: 34
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                    }
                    ToolButton {
                        text: "\u25cf"
                        Accessible.name: qsTr("Profile")
                        font.pixelSize: 18
                        palette.buttonText: Theme.Theme.accent
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                        onClicked: auth.logout()
                    }
                    ToolButton {
                        text: "\u21e7"
                        Accessible.name: qsTr("Backup")
                        font.pixelSize: 20
                        palette.buttonText: Theme.Theme.accent
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                        onClicked: backupPanel.visible = !backupPanel.visible
                    }
                    ToolButton {
                        text: "\u00d7"
                        Accessible.name: qsTr("Exit")
                        font.pixelSize: 22
                        palette.buttonText: Theme.Theme.accent
                        background: Rectangle { radius: 8; color: Theme.Theme.surface }
                        onClicked: Qt.quit()
                    }
                }
            }

            // Панель додавання нотатки вручну.
            TabBar {
                id: contentTabs
                Layout.fillWidth: true
                Layout.preferredHeight: 58
                currentIndex: 0
                background: Rectangle { color: "transparent" }
                TabButton {
                    id: notesTab
                    text: qsTr("Notes")
                    width: (contentTabs.width - 12) / 2
                    background: Rectangle {
                        radius: 12
                        color: notesTab.checked ? Theme.Theme.card : Theme.Theme.surface
                        border.color: notesTab.checked ? Theme.Theme.divider : "transparent"
                    }
                    contentItem: Label {
                        text: notesTab.text
                        color: notesTab.checked ? Theme.Theme.text : Theme.Theme.muted
                        font.pixelSize: 18
                        font.bold: notesTab.checked
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                TabButton {
                    id: groupsTab
                    text: qsTr("Groups")
                    width: (contentTabs.width - 12) / 2
                    background: Rectangle {
                        radius: 12
                        color: groupsTab.checked ? Theme.Theme.card : Theme.Theme.surface
                        border.color: groupsTab.checked ? Theme.Theme.divider : "transparent"
                    }
                    contentItem: Label {
                        text: groupsTab.text
                        color: groupsTab.checked ? Theme.Theme.text : Theme.Theme.muted
                        font.pixelSize: 18
                        font.bold: groupsTab.checked
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                onCurrentIndexChanged: {
                    itemModel.pinnedOnly = false
                    itemModel.foldersOnly = currentIndex === 1
                    if (currentIndex === 0) itemModel.folderFilter = ""
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                spacing: 6
                Pane {
                    Layout.fillWidth: true
                    padding: 4
                    background: Rectangle { radius: 20; color: Theme.Theme.divider }
                    contentItem: RowLayout {
                        spacing: 2
                        ButtonGroup { id: kindGroup }
                        Repeater {
                            model: [
                                { label: "All", kind: "all", enabled: true },
                                { label: "txt", kind: "text", enabled: true },
                                { label: "URL", kind: "url", enabled: true },
                                { label: "media", kind: "image", enabled: true },
                                { label: "files", kind: "all", enabled: false }
                            ]
                            ToolButton {
                                required property var modelData
                                text: modelData.label
                                enabled: modelData.enabled
                                checkable: modelData.enabled
                                checked: modelData.enabled && itemModel.kindFilter === modelData.kind
                                ButtonGroup.group: kindGroup
                                padding: 8
                                palette.buttonText: enabled ? Theme.Theme.muted : "#b9b5a8"
                                background: Rectangle {
                                    radius: 14
                                    color: checked ? Theme.Theme.card : "transparent"
                                }
                                onClicked: itemModel.kindFilter = modelData.kind
                            }
                        }
                    }
                }
                ToolButton {
                    text: itemModel.pinnedOnly ? "\u25c6" : "\u25c7"
                    Accessible.name: qsTr("Pinned notes")
                    palette.buttonText: Theme.Theme.accent
                    background: Rectangle { radius: 10; color: itemModel.pinnedOnly ? Theme.Theme.accentLight : "transparent" }
                    onClicked: itemModel.pinnedOnly = checked
                }
            }
            ComboBox {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                visible: contentTabs.currentIndex === 1 && itemModel.folderNames.length > 0
                editable: true
                model: itemModel.folderNames
                displayText: itemModel.folderFilter.length > 0 ? itemModel.folderFilter : qsTr("All groups")
                onAccepted: itemModel.folderFilter = currentText
                onActivated: itemModel.folderFilter = currentText
                background: Rectangle {
                    radius: 10
                    color: Theme.Theme.card
                    border.color: Theme.Theme.divider
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                spacing: 4
                TextField {
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search")
                    text: itemModel.searchText
                    onTextEdited: itemModel.searchText = text
                    color: Theme.Theme.text
                    background: Rectangle {
                        radius: 10
                        color: Theme.Theme.card
                        border.color: Theme.Theme.border
                        border.width: 1
                    }
                }
                ToolButton {
                    text: itemModel.newestFirst ? "DESC" : "ASC"
                    Accessible.name: qsTr("Sort order")
                    font.pixelSize: 11
                    palette.buttonText: Theme.Theme.text
                    background: Rectangle {
                        radius: 12
                        color: Theme.Theme.card
                        border.color: Theme.Theme.divider
                    }
                    onClicked: itemModel.newestFirst = !itemModel.newestFirst
                }
            }
            Pane {
                id: backupPanel
                visible: false
                Layout.fillWidth: true
                background: Rectangle { radius: 10; color: Theme.Theme.card; border.color: Theme.Theme.divider }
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
                background: Rectangle { radius: 10; color: Theme.Theme.card; border.color: Theme.Theme.divider }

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
                rightMargin: 12
                spacing: 6
                topMargin: 8
                bottomMargin: 8
                model: itemModel
                delegate: ItemCard {}

                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    width: 8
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
            id: depthResizeHandle
            property real lastDelta: 0
            visible: dock.expanded
            z: 20
            color: Theme.Theme.accent
            opacity: 0.95
            width: dock.verticalEdge ? 12 : parent.width
            height: dock.verticalEdge ? parent.height : 12
            anchors.left: dock.verticalEdge && dock.edgeIsRight ? parent.left : undefined
            anchors.right: dock.verticalEdge && !dock.edgeIsRight ? parent.right : undefined
            anchors.top: !dock.verticalEdge && dock.edgeIsBottom ? parent.top : undefined
            anchors.bottom: !dock.verticalEdge && !dock.edgeIsBottom ? parent.bottom : undefined
            DragHandler {
                target: null
                enabled: dock.expanded
                onActiveChanged: parent.lastDelta = 0
                onTranslationChanged: {
                    const axisOffset = dock.verticalEdge ? translation.x : translation.y
                    const direction = (dock.edgeIsRight || dock.edgeIsBottom) ? -1 : 1
                    dock.resizeDepthBy(Math.round((axisOffset - parent.lastDelta) * direction))
                    parent.lastDelta = axisOffset
                }
            }
            HoverHandler {
                cursorShape: dock.verticalEdge ? Qt.SizeHorCursor : Qt.SizeVerCursor
            }
        }
        Rectangle {
            id: lengthResizeHandle
            property real lastDelta: 0
            visible: dock.expanded
            z: 21
            width: 18
            height: 18
            radius: 4
            color: Theme.Theme.accent
            border.color: Theme.Theme.text
            anchors.left: dock.verticalEdge && dock.edgeIsRight ? parent.left : undefined
            anchors.right: !dock.verticalEdge || (dock.verticalEdge && !dock.edgeIsRight) ? parent.right : undefined
            anchors.top: !dock.verticalEdge && dock.edgeIsBottom ? parent.top : undefined
            anchors.bottom: dock.verticalEdge || (!dock.verticalEdge && !dock.edgeIsBottom) ? parent.bottom : undefined
            DragHandler {
                target: null
                enabled: dock.expanded
                onActiveChanged: parent.lastDelta = 0
                onTranslationChanged: {
                    const axisOffset = dock.verticalEdge ? translation.y : translation.x
                    dock.resizeLengthBy(Math.round(axisOffset - parent.lastDelta))
                    parent.lastDelta = axisOffset
                }
            }
            HoverHandler {
                cursorShape: dock.verticalEdge ? Qt.SizeVerCursor : Qt.SizeHorCursor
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
            background: Rectangle { radius: 10; color: Theme.Theme.surface }

            contentItem: ScrollView {
                id: authFormScroll
                clip: true
                contentWidth: availableWidth - 10
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 8 }

                ColumnLayout {
                width: authFormScroll.availableWidth - 10
                spacing: 10
                Label {
                    Layout.fillWidth: true
                        text: qsTr("NoteBar")
                        font.pixelSize: 20
                        color: Theme.Theme.surface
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
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("\u0044\u0065\u0066\u0061\u0075\u006c\u0074\u0020\u2014\u0020\u0441\u0438\u0441\u0442\u0435\u043c\u043d\u0438\u0439\u0020\u043f\u0440\u043e\u0444\u0456\u043b\u044c\u0020\u0434\u043b\u044f\u0020\u0432\u0436\u0435\u0020\u043d\u0430\u044f\u0432\u043d\u0438\u0445\u0020\u043d\u043e\u0442\u0430\u0442\u043e\u043a\u002e\u0020\u0421\u0442\u0432\u043e\u0440\u0456\u0442\u044c\u0020\u0432\u043b\u0430\u0441\u043d\u0438\u0439\u0020\u043f\u0440\u043e\u0444\u0456\u043b\u044c\u002c\u0020\u0449\u043e\u0431\u0020\u043f\u043e\u0447\u0430\u0442\u0438\u0020\u0437\u0020\u043e\u043a\u0440\u0435\u043c\u043e\u0433\u043e\u0020\u043e\u0431\u043b\u0456\u043a\u043e\u0432\u043e\u0433\u043e\u0020\u0437\u0430\u043f\u0438\u0441\u0443\u002e")
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("\u041f\u0430\u0440\u043e\u043b\u044c\u003a\u0020\u0449\u043e\u043d\u0430\u0439\u043c\u0435\u043d\u0448\u0435\u0020\u0038\u0020\u0441\u0438\u043c\u0432\u043e\u043b\u0456\u0432\u002c\u0020\u0434\u043e\u0020\u0031\u0030\u0032\u0034\u0020\u0431\u0430\u0439\u0442\u0456\u0432\u002e")
                }
                CheckBox {
                    Layout.fillWidth: true
                    text: qsTr("\u041d\u0435\u0020\u0432\u0438\u0445\u043e\u0434\u0438\u0442\u0438")
                    checked: auth.rememberSession
                    onToggled: auth.rememberSession = checked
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
        z: 5
        color: Theme.Theme.accent
        visible: dock.collapsed
        TapHandler {
            enabled: dock.collapsed
            onTapped: dock.expand()
        }
    }
    Item {
        anchors.fill: parent

        HoverHandler {
            onHoveredChanged: dock.setHovered(hovered)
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
