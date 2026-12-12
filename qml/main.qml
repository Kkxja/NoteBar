pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Shapes
import "components"
import "theme" as Theme

ApplicationWindow {
    id: root

    visible: false
    title: qsTr("NoteBar")
    color: "transparent"

    onActiveChanged: dock.setActive(active)

    readonly property int dateWidth:
        Math.ceil(dateMetrics.advanceWidth) + 16

    TextMetrics {
        id: dateMetrics
        font.pixelSize: 11
        text: "00.00.00"
    }

    Shortcut {
        sequence: "Esc"
        onActivated: dock.collapse()
    }

    component DashedBackground: Item {
        Rectangle {
            anchors.fill: parent
            radius: 11
            color: Theme.Theme.card
        }

        Shape {
            id: outline
            anchors.fill: parent
            antialiasing: true

            ShapePath {
                strokeColor: Theme.Theme.text
                strokeWidth: 1.5
                capStyle: ShapePath.FlatCap
                joinStyle: ShapePath.RoundJoin
                strokeStyle: ShapePath.DashLine
                dashPattern: [2, 2]
                fillColor: "transparent"

                startX: 11
                startY: 0.75

                PathLine {
                    x: outline.width - 11
                    y: 0.75
                }

                PathQuad {
                    x: outline.width - 0.75
                    y: 11
                    controlX: outline.width - 0.75
                    controlY: 0.75
                }

                PathLine {
                    x: outline.width - 0.75
                    y: outline.height - 11
                }

                PathQuad {
                    x: outline.width - 11
                    y: outline.height - 0.75
                    controlX: outline.width - 0.75
                    controlY: outline.height - 0.75
                }

                PathLine {
                    x: 11
                    y: outline.height - 0.75
                }

                PathQuad {
                    x: 0.75
                    y: outline.height - 11
                    controlX: 0.75
                    controlY: outline.height - 0.75
                }

                PathLine {
                    x: 0.75
                    y: 11
                }

                PathQuad {
                    x: 11
                    y: 0.75
                    controlX: 0.75
                    controlY: 0.75
                }
            }
        }
    }

    Rectangle {
        id: panel

        anchors.fill: parent

        radius: Theme.Theme.windowRadius
        color: Theme.Theme.window

        clip: true
        visible: dock.progress > 0

        RowLayout {
            id: header

            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right

            anchors.leftMargin: 32
            anchors.rightMargin: 8

            height: Theme.Theme.headerHeight
            spacing: 6

            Label {
                text: qsTr("NoteBar")

                font.pixelSize: 20
                font.bold: true

                color: Theme.Theme.surface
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
                        const offset = dock.verticalEdge
                                     ? translation.y
                                     : translation.x

                        dock.moveBy(offset - parent.lastDrag)
                        parent.lastDrag = offset
                    }
                }
            }

            ToolButton {
                id: dockLocationButton

                focusPolicy: Qt.NoFocus

                Layout.preferredWidth: 40
                Layout.preferredHeight: 40

                padding: 0

                Accessible.name: qsTr("Change dock edge")

                background: Rectangle {
                    radius: 8
                    color: Theme.Theme.surface
                }

                contentItem: IconArt {
                    icon: "dock"
                    dockEdge: dock.dockEdge
                }

                onClicked: {
                    const edges = [
                        "right", "bottom", "left", "top"
                    ]

                    const index = edges.indexOf(dock.dockEdge)

                    dock.setDockEdge(
                        edges[(index + 1) % edges.length]
                    )
                }
            }

            ToolButton {
                id: profileButton

                focusPolicy: Qt.NoFocus

                Layout.preferredWidth: 40
                Layout.preferredHeight: 40

                padding: 0

                visible: auth.authenticated

                Accessible.name: qsTr("Account menu")

                background: Rectangle {
                    radius: 8
                    color: Theme.Theme.surface
                }

                contentItem: IconArt {
                    icon: "person"
                }

                onClicked: profilePopup.open()
            }

            ToolButton {
                focusPolicy: Qt.NoFocus

                Layout.preferredWidth: 40
                Layout.preferredHeight: 40

                padding: 0

                Accessible.name: dock.locked
                               ? qsTr("Unpin panel")
                               : qsTr("Pin panel")

                background: Rectangle {
                    radius: 8

                    color: dock.locked
                         ? Theme.Theme.accent
                         : Theme.Theme.surface
                }

                contentItem: IconArt {
                    icon: "pin"
                    pressed: dock.locked
                }

                onClicked: dock.locked = !dock.locked
            }
        }

        Rectangle {
            id: surface

            anchors.fill: parent

            anchors.topMargin: Theme.Theme.headerHeight
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            anchors.bottomMargin: 10

            radius: Theme.Theme.surfaceRadius
            color: Theme.Theme.surface

            clip: true

            // Права область

            Item {
                id: sidebar

                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom

                anchors.topMargin: contentLayout.y + searchRow.y

                anchors.bottomMargin:
                    Theme.Theme.contentVerticalMargin

                anchors.rightMargin:
                    Theme.Theme.contentHorizontalMargin

                width: Theme.Theme.sidebarWidth

                visible: auth.authenticated

                // Кнопка додавання нотатки

                Button {
                    id: addNoteButton

                    focusPolicy: Qt.NoFocus

                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter:
                        parent.horizontalCenter

                    width: Theme.Theme.addButtonSize
                    height: Theme.Theme.addButtonSize

                    padding: 8

                    visible: dock.expanded

                    Accessible.name: addPanel.visible
                                   ? qsTr("Cancel")
                                   : qsTr("Add note")

                    background: DashedBackground {}

                    contentItem: Item {
                        Item {
                            anchors.centerIn: parent

                            width: 16
                            height: 16

                            rotation: addPanel.visible ? 45 : 0

                            Behavior on rotation {
                                NumberAnimation {
                                    duration: 180
                                    easing.type: Easing.OutCubic
                                }
                            }

                            Rectangle {
                                anchors.centerIn: parent

                                width: 16
                                height: 3

                                radius: 1.5
                                color: Theme.Theme.text
                            }

                            Rectangle {
                                anchors.centerIn: parent

                                width: 3
                                height: 16

                                radius: 1.5
                                color: Theme.Theme.text
                            }
                        }
                    }

                    onClicked: {
                        addPanel.visible = !addPanel.visible

                        if (addPanel.visible) {
                            noteField.forceActiveFocus()
                        } else {
                            noteField.clear()
                            pinNew.checked = false
                        }
                    }
                }
            }

            // Основна область

            ColumnLayout {
                id: contentLayout

                anchors.top: parent.top
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.right: parent.right

                anchors.leftMargin:
                    Theme.Theme.contentHorizontalMargin

                anchors.topMargin:
                    Theme.Theme.contentVerticalMargin

                anchors.bottomMargin:
                    Theme.Theme.contentVerticalMargin

                anchors.rightMargin:
                    Theme.Theme.contentHorizontalMargin

                spacing: 0

                visible: auth.authenticated

                // Вкладки Notes та Groups

                RowLayout {
                    id: contentTabs

                    property int currentIndex: 0

                    Layout.fillWidth: true

                    Layout.preferredHeight:
                        Theme.Theme.tabHeight

                    Layout.minimumHeight:
                        Theme.Theme.tabHeight

                    Layout.maximumHeight:
                        Theme.Theme.tabHeight

                    spacing: 24

                    onCurrentIndexChanged: {
                        itemModel.pinnedOnly = false

                        itemModel.foldersOnly =
                            currentIndex === 1

                        if (currentIndex === 0)
                            itemModel.folderFilter = ""
                    }

                    Repeater {
                        model: ["Notes", "Groups"]

                        Button {
                            id: tabButton

                            required property int index
                            required property string modelData

                            readonly property bool selected:
                                contentTabs.currentIndex === index

                            focusPolicy: Qt.NoFocus

                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true

                            padding: 0
                            text: modelData

                            background: Rectangle {
                                radius: Theme.Theme.tabRadius

                                color: tabButton.selected
                                     ? Theme.Theme.card
                                     : Theme.Theme.inactive

                                border.width: 2
                                border.color: Theme.Theme.divider
                            }

                            contentItem: Label {
                                text: tabButton.text

                                font.pixelSize: 18
                                font.bold: tabButton.selected

                                color: tabButton.selected
                                     ? Theme.Theme.text
                                     : Theme.Theme.muted

                                horizontalAlignment:
                                    Text.AlignHCenter

                                verticalAlignment:
                                    Text.AlignVCenter
                            }

                            onClicked:
                                contentTabs.currentIndex = index
                        }
                    }
                }

                // Фільтри типів нотаток

                Rectangle {
                    id: filterBar

                    Layout.fillWidth: true

                    Layout.preferredHeight:
                        Theme.Theme.filterHeight

                    Layout.minimumHeight:
                        Theme.Theme.filterHeight

                    Layout.maximumHeight:
                        Theme.Theme.filterHeight

                    Layout.topMargin: 8
                    Layout.bottomMargin: 8

                    color: Theme.Theme.inactive
                    radius: Theme.Theme.filterRadius

                    RowLayout {
                        anchors.fill: parent

                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 4
                        anchors.bottomMargin: 4

                        spacing: 8

                        Repeater {
                            model: [
                                { label: "All", kind: "all" },
                                { label: "txt", kind: "text" },
                                { label: "URL", kind: "url" },
                                { label: "media", kind: "image" }
                            ]

                            Button {
                                id: filterButton

                                required property var modelData

                                readonly property bool selected:
                                    itemModel.kindFilter ===
                                    modelData.kind

                                focusPolicy: Qt.NoFocus

                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true

                                padding: 0
                                text: modelData.label

                                background: Rectangle {
                                    radius:
                                        Theme.Theme.filterRadius

                                    color: filterButton.selected
                                         ? Theme.Theme.card
                                         : "transparent"
                                }

                                contentItem: Label {
                                    text: filterButton.text

                                    font.pixelSize: 13

                                    color: filterButton.selected
                                         ? Theme.Theme.text
                                         : Theme.Theme.muted

                                    horizontalAlignment:
                                        Text.AlignHCenter

                                    verticalAlignment:
                                        Text.AlignVCenter
                                }

                                onClicked: {
                                    itemModel.kindFilter =
                                        modelData.kind
                                }
                            }
                        }
                    }
                }

                // Вибір групи

                ComboBox {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8

                    visible: contentTabs.currentIndex === 1
                             && itemModel.folderNames.length > 0

                    model: ["All groups"].concat(
                        itemModel.folderNames
                    )

                    displayText: itemModel.folderFilter.length > 0
                               ? itemModel.folderFilter
                               : qsTr("All groups")

                    onActivated: function(index) {
                        itemModel.folderFilter =
                            index === 0 ? "" : currentText
                    }

                    background: Rectangle {
                        radius: 11
                        color: Theme.Theme.card
                        border.color: Theme.Theme.divider
                    }
                }

                // Пошук та сортування

                RowLayout {
                    id: searchRow
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing
                    Layout.fillWidth: true

                    Layout.preferredHeight:
                        Theme.Theme.searchHeight

                    Layout.minimumHeight:
                        Theme.Theme.searchHeight

                    Layout.maximumHeight:
                        Theme.Theme.searchHeight

                    Layout.bottomMargin: 8

                    spacing: 4

                    TextField {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        font.pixelSize: 11

                        leftPadding: 10
                        rightPadding: 10
                        topPadding: 0
                        bottomPadding: 0

                        verticalAlignment:
                            TextInput.AlignVCenter

                        placeholderText: qsTr("Search")

                        placeholderTextColor:
                            Theme.Theme.muted

                        color: Theme.Theme.text

                        text: itemModel.searchText

                        onTextEdited:
                            itemModel.searchText = text

                        background: DashedBackground {}
                    }

                    Button {
                        id: sortButton

                        focusPolicy: Qt.NoFocus

                        Layout.preferredWidth: root.dateWidth
                        Layout.minimumWidth: root.dateWidth
                        Layout.maximumWidth: root.dateWidth

                        Layout.fillHeight: true

                        padding: 0

                        text: itemModel.newestFirst
                            ? "DESC"
                            : "ASC"

                        Accessible.name: qsTr("Sort order")

                        background: DashedBackground {}

                        contentItem: Label {
                            text: sortButton.text

                            color: Theme.Theme.muted
                            font.pixelSize: 11

                            horizontalAlignment:
                                Text.AlignHCenter

                            verticalAlignment:
                                Text.AlignVCenter
                        }

                        onClicked: {
                            itemModel.newestFirst =
                                !itemModel.newestFirst
                        }
                    }
                }

                // Резервне копіювання

                Pane {
                    id: backupPanel
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing

                    visible: false

                    Layout.fillWidth: true
                    Layout.topMargin: 8

                    background: Rectangle {
                        radius: 11
                        color: Theme.Theme.card
                        border.color: Theme.Theme.divider
                    }

                    contentItem: ColumnLayout {
                        Label {
                            text: qsTr("Encrypted backup")
                        }

                        TextField {
                            id: backupPassword

                            Layout.fillWidth: true

                            placeholderText:
                                qsTr("Backup password")

                            echoMode: TextInput.Password
                        }

                        RowLayout {
                            Button {
                                focusPolicy: Qt.NoFocus

                                text: qsTr("Export")

                                enabled:
                                    backupPassword.text.length >= 8

                                onClicked: exportDialog.open()
                            }

                            Button {
                                focusPolicy: Qt.NoFocus

                                text: qsTr("Import")

                                enabled:
                                    backupPassword.text.length >= 8

                                onClicked: importDialog.open()
                            }
                        }
                    }
                }

                // Створення нотатки

                Pane {
                    id: addPanel
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing

                    visible: false

                    Layout.fillWidth: true
                    Layout.topMargin: 8

                    background: Rectangle {
                        radius: 11
                        color: Theme.Theme.card
                        border.color: Theme.Theme.divider
                    }

                    contentItem: ColumnLayout {
                        spacing: 8

                        ScrollView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 90

                            TextArea {
                                id: noteField

                                placeholderText:
                                    qsTr("Текст нотатки")

                                wrapMode: TextArea.Wrap
                                selectByMouse: true

                                color: Theme.Theme.text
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
                                focusPolicy: Qt.NoFocus

                                text: qsTr("Додати")

                                enabled:
                                    noteField.text.trim().length > 0

                                onClicked: {
                                    itemModel.addNote(
                                        noteField.text,
                                        pinNew.checked
                                    )

                                    noteField.clear()
                                    pinNew.checked = false
                                    addPanel.visible = false
                                }
                            }
                        }
                    }
                }

                // Область нотаток

                Item {
                    id: notesArea
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    Layout.preferredHeight: 0

                    ListView {
                        id: list

                        anchors.fill: parent

                        clip: true
                        spacing: 8

                        topMargin: 0
                        bottomMargin: 0

                        boundsBehavior:
                            Flickable.StopAtBounds

                        pixelAligned: true

                        model: itemModel

                        delegate: ItemCard {
                            dateColumnWidth: root.dateWidth
                            width: list.width
                        }

                        // Повзунок належить списку,
                        // але розміщується у правій області

                        ScrollBar.vertical: ScrollBar {
                            id: notesScrollBar
                            interactive: true

                            parent: sidebar

                            x: Math.round(
                                (sidebar.width - width) / 2
                            )

                            y: 0

                            width: Theme.Theme.scrollBarWidth

                            height: Math.max(
                                0,
                                sidebar.height - addNoteButton.height
                                - Theme.Theme.sidebarSpacing
                            )

                            padding: 0

                            policy: ScrollBar.AlwaysOn

                            minimumSize: 0.08

                            z: 10

                            background: Rectangle {
                                radius: width / 2

                                color: Theme.Theme.inactive

                                antialiasing: true
                                border.width: 0
                            }

                            contentItem: Rectangle {
                                implicitWidth:
                                    Theme.Theme.scrollBarWidth

                                implicitHeight: 24

                                radius: width / 2

                                antialiasing: true
                                border.width: 0

                                color: notesScrollBar.pressed
                                     ? Theme.Theme.accent
                                     : Theme.Theme.divider
                            }
                        }

                        Label {
                            anchors.centerIn: parent

                            width: Math.max(
                                0, parent.width - 24
                            )

                            visible: list.count === 0

                            horizontalAlignment:
                                Text.AlignHCenter

                            wrapMode: Text.Wrap

                            color: Theme.Theme.muted

                            text: qsTr("Історія порожня.")
                        }
                    }

                    // Фіксований градієнт

                    Rectangle {
                        id: topFade

                        anchors.top: notesArea.top
                        anchors.left: notesArea.left
                        anchors.right: notesArea.right

                        height: 3
                        z: 10

                        gradient: Gradient {
                            GradientStop {
                                position: 0.0
                                color: Theme.Theme.surface
                            }

                            GradientStop {
                                position: 1.0

                                color: Qt.rgba(
                                    Theme.Theme.surface.r,
                                    Theme.Theme.surface.g,
                                    Theme.Theme.surface.b,
                                    0
                                )
                            }
                        }
                    }
                }
            }

            // Авторизація

            ScrollView {
                id: authFormScroll

                anchors.fill: parent
                anchors.margins: 16

                visible: !auth.authenticated

                clip: true

                contentWidth: availableWidth

                ColumnLayout {
                    width: authFormScroll.availableWidth

                    spacing: 10

                    Label {
                        Layout.fillWidth: true

                        text: qsTr("NoteBar")

                        font.pixelSize: 20
                        font.bold: true

                        color: Theme.Theme.text

                        horizontalAlignment:
                            Text.AlignHCenter
                    }

                    ComboBox {
                        Layout.fillWidth: true

                        model: auth.profiles
                        textRole: "username"

                        onActivated:
                            usernameField.text = currentText
                    }

                    TextField {
                        id: usernameField

                        Layout.fillWidth: true

                        placeholderText:
                            qsTr("Ім’я профілю")

                        text: auth.initialPasswordSetupRequired
                            ? "Default"
                            : ""

                        selectByMouse: true
                    }

                    Label {
                        Layout.fillWidth: true

                        wrapMode: Text.Wrap

                        text: qsTr(
                            "Default — системний профіль для наявних нотаток."
                        )
                    }

                    Label {
                        Layout.fillWidth: true

                        wrapMode: Text.Wrap

                        text: qsTr(
                            "Пароль: щонайменше 8 символів, до 1024 байтів."
                        )
                    }

                    CheckBox {
                        Layout.fillWidth: true

                        text: qsTr("Не виходити")

                        checked: auth.rememberSession

                        onToggled:
                            auth.rememberSession = checked
                    }

                    TextField {
                        id: passwordField

                        Layout.fillWidth: true

                        placeholderText:
                            auth.passwordSetupRequiredFor(
                                usernameField.text
                            )
                            ? qsTr("Створіть пароль")
                            : qsTr("Пароль")

                        echoMode: TextInput.Password
                        selectByMouse: true

                        onAccepted: {
                            if (auth.passwordSetupRequiredFor(
                                    usernameField.text)) {

                                auth.setInitialPassword(
                                    usernameField.text,
                                    text
                                )
                            } else {
                                auth.login(
                                    usernameField.text,
                                    text
                                )
                            }
                        }
                    }

                    Button {
                        focusPolicy: Qt.NoFocus

                        Layout.fillWidth: true

                        visible:
                            auth.passwordSetupRequiredFor(
                                usernameField.text
                            )

                        text: qsTr("Задати пароль і ввійти")

                        onClicked: auth.setInitialPassword(
                            usernameField.text,
                            passwordField.text
                        )
                    }

                    Button {
                        focusPolicy: Qt.NoFocus

                        Layout.fillWidth: true

                        visible:
                            !auth.passwordSetupRequiredFor(
                                usernameField.text
                            )

                        text: qsTr("Увійти")

                        onClicked: auth.login(
                            usernameField.text,
                            passwordField.text
                        )
                    }

                    Button {
                        focusPolicy: Qt.NoFocus

                        Layout.fillWidth: true

                        text: qsTr("Створити профіль")

                        enabled:
                            usernameField.text.trim().length > 0
                            && passwordField.text.length >= 8

                        onClicked: auth.createProfile(
                            usernameField.text,
                            passwordField.text
                        )
                    }

                    Label {
                        id: authErrorLabel

                        Layout.fillWidth: true

                        wrapMode: Text.Wrap

                        color: "#b3261e"

                        horizontalAlignment:
                            Text.AlignHCenter
                    }
                }
            }
        }

        // Зміна довжини вікна

        Item {
            id: lengthResizeHandle

            visible: dock.expanded

            z: 50

            width: dock.verticalEdge ? parent.width : 6
            height: dock.verticalEdge ? 6 : parent.height

            anchors.right: parent.right
            anchors.bottom: parent.bottom

            DragHandler {
                target: null

                enabled: dock.expanded

                xAxis.enabled: !dock.verticalEdge
                yAxis.enabled: dock.verticalEdge

                onActiveChanged: {
                    if (active)
                        dock.beginResize(false)
                    else
                        dock.endResize()
                }
            }

            HoverHandler {
                cursorShape: dock.verticalEdge
                           ? Qt.SizeVerCursor
                           : Qt.SizeHorCursor
            }
        }

        // Сповіщення

        Rectangle {
            id: toast

            property alias text: toastLabel.text

            function show(message) {
                text = message
                visible = true
                toastTimer.restart()
            }

            visible: false

            z: 60

            anchors.horizontalCenter:
                parent.horizontalCenter

            anchors.bottom: parent.bottom
            anchors.bottomMargin: 60

            width: Math.min(
                parent.width - 32,
                toastLabel.implicitWidth + 24
            )

            height: toastLabel.implicitHeight + 16

            radius: 11

            color: Theme.Theme.card
            border.color: Theme.Theme.border

            Label {
                id: toastLabel

                anchors.centerIn: parent

                width: parent.width - 24

                wrapMode: Text.Wrap

                horizontalAlignment:
                    Text.AlignHCenter

                color: Theme.Theme.text
            }

            Timer {
                id: toastTimer

                interval: 3500

                onTriggered: toast.visible = false
            }
        }
    }

    // Меню профілю

    Popup {
        id: profilePopup

        parent: Overlay.overlay

        width: 220
        padding: 10

        modal: true
        focus: true

        closePolicy:
            Popup.CloseOnEscape | Popup.CloseOnPressOutside

        onOpened: {
            const point = profileButton.mapToItem(
                parent, 0, profileButton.height
            )

            x = Math.max(
                8,
                Math.min(point.x, parent.width - width - 8)
            )

            y = Math.max(
                8,
                Math.min(point.y, parent.height - height - 8)
            )
        }

        background: Rectangle {
            radius: 11
            color: Theme.Theme.card
            border.color: Theme.Theme.border
        }

        contentItem: ColumnLayout {
            spacing: 4

            Label {
                Layout.fillWidth: true

                text: auth.currentUsername

                font.bold: true

                color: Theme.Theme.text

                elide: Text.ElideRight

                padding: 8
            }

            ToolButton {
                focusPolicy: Qt.NoFocus

                Layout.fillWidth: true

                text: qsTr("Settings")

                onClicked: {
                    profilePopup.close()
                    settingsPopup.open()
                }
            }

            ToolButton {
                focusPolicy: Qt.NoFocus

                Layout.fillWidth: true

                text: qsTr("Log out")

                onClicked: {
                    profilePopup.close()
                    auth.logout()
                }
            }

            ToolButton {
                focusPolicy: Qt.NoFocus

                Layout.fillWidth: true

                text: qsTr("Close")

                onClicked: Qt.quit()
            }
        }
    }

    // Налаштування

    Popup {
        id: settingsPopup

        parent: Overlay.overlay

        width: 230
        padding: 10

        modal: true
        focus: true

        closePolicy:
            Popup.CloseOnEscape | Popup.CloseOnPressOutside

        onOpened: {
            const point = profileButton.mapToItem(
                parent, 0, profileButton.height
            )

            x = Math.max(
                8,
                Math.min(point.x, parent.width - width - 8)
            )

            y = Math.max(
                8,
                Math.min(point.y, parent.height - height - 8)
            )
        }

        background: Rectangle {
            radius: 11
            color: Theme.Theme.card
            border.color: Theme.Theme.border
        }

        contentItem: ColumnLayout {
            Label {
                text: qsTr("Settings")

                font.bold: true

                color: Theme.Theme.text
            }

            CheckBox {
                text: qsTr("Stay signed in")

                checked: auth.rememberSession

                onToggled:
                    auth.rememberSession = checked
            }

            CheckBox {
                text: qsTr("Pinned notes only")

                checked: itemModel.pinnedOnly

                onToggled:
                    itemModel.pinnedOnly = checked
            }

            ToolButton {
                focusPolicy: Qt.NoFocus

                Layout.fillWidth: true

                text: qsTr("Backup")

                onClicked: {
                    settingsPopup.close()
                    backupPanel.visible = !backupPanel.visible
                }
            }
        }
    }

    // Експорт

    FileDialog {
        id: exportDialog

        fileMode: FileDialog.SaveFile

        title: qsTr("Save encrypted backup")

        nameFilters: [
            qsTr("NoteBar backup (*.nbex)")
        ]

        defaultSuffix: "nbex"

        onAccepted: backup.exportTo(
            selectedFile,
            backupPassword.text
        )
    }

    // Імпорт

    FileDialog {
        id: importDialog

        fileMode: FileDialog.OpenFile

        title: qsTr("Import backup")

        nameFilters: [
            qsTr("NoteBar backup (*.nbex)")
        ]

        onAccepted: backup.importFrom(
            selectedFile,
            backupPassword.text
        )
    }

    // Згорнута панель

    Rectangle {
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
            onHoveredChanged:
                dock.setHovered(hovered)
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

        function onLoginFailed(message) {
            authErrorLabel.text = message
        }

        function onAuthenticatedChanged() {
            authErrorLabel.text = ""
            passwordField.clear()
        }
    }

    Connections {
        target: backup

        function onOperationFinished(success, message) {
            toast.show(message)
        }
    }
}