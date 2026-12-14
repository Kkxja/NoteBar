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
    property bool editingNote: false
    property var editingId
    property string editingKind: ""
    property date editingDate
    property bool editingPinned: false
    function finishEditing(save) {
        if (save && editField.text.trim().length > 0 && itemModel.validTitle(editTitleField.text))
            itemModel.editText(editingId, editField.text, editTitleField.text)
        editingNote = false
        editField.clear()
        editTitleField.clear()
    }
    property bool groupMenuOpen: false

    readonly property bool keepPanelOpen:
    groupMenuOpen ||
    groupFilterCombo.popup.visible ||
    authProfileCombo.popup.visible ||
    profilePopup.visible ||
    settingsPopup.visible ||
    transferPopup.visible ||
    exportDialog.visible ||
    importDialog.visible ||
    deleteGroupPopup.visible ||
    deleteAccountPopup.visible

    readonly property bool effectiveHover: panelHover.hovered || keepPanelOpen
    onEffectiveHoverChanged: dock.setHovered(effectiveHover)
    onActiveChanged: dock.setActive(active)
    readonly property int dateWidth: Math.ceil(dateMetrics.advanceWidth) + 16
    TextMetrics {
        id: dateMetrics
        font.pixelSize: 11
        text: "00.00.00"
    }
    Shortcut {
        sequence: "Esc"
        enabled: !root.keepPanelOpen
        onActivated: dock.collapse()
    }
    component StyledCombo: ComboBox {
        id: combo
        implicitHeight: 30
        font.pixelSize: 12
        leftPadding: 10
        rightPadding: 28
        background: Rectangle {
            radius: 9; color: Theme.Theme.card
            border.color: Theme.Theme.divider
        }
        contentItem: Label {
            text: combo.displayText; font: combo.font
            color: Theme.Theme.text; elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        indicator: Label {
            x: combo.width - width - 10
            y: (combo.height - height) / 2
            text: "⌄"; color: Theme.Theme.text; font.pixelSize: 16
        }
        delegate: ItemDelegate {
            id: option
            required property int index
            width: combo.width - 8
            height: 28
            highlighted: combo.highlightedIndex === index
            contentItem: Label {
                text: combo.textAt(option.index); color: Theme.Theme.text
                font.pixelSize: 12; elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 6
                color: option.highlighted || option.hovered ? Theme.Theme.card : Theme.Theme.surface
            }
        }
        popup: Popup {
            y: combo.height + 4
            width: combo.width
            padding: 4
            implicitHeight: Math.min(contentItem.implicitHeight + 8, 180)
            background: Rectangle {
                radius: 9; color: Theme.Theme.surface
                border.color: Theme.Theme.divider
            }
            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: combo.popup.visible ? combo.delegateModel : null
                currentIndex: combo.highlightedIndex
                ScrollIndicator.vertical: ScrollIndicator {}
            }
        }
    }
    component MenuButton: Button {
        id: menuButton
        focusPolicy: Qt.NoFocus
        implicitHeight: 34
        font.pixelSize: 14
        background: Rectangle {
            radius: 9
            color: menuButton.down ? Theme.Theme.inactive : Theme.Theme.surface
            border.color: Theme.Theme.divider
        }
        contentItem: Label {
            text: menuButton.text; font: menuButton.font
            color: Theme.Theme.text
            opacity: menuButton.enabled ? 1 : 0.4
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }
    component StyledField: TextField {
        id: field
        implicitHeight: 34
        font.pixelSize: 13
        color: Theme.Theme.text
        placeholderTextColor: Theme.Theme.muted
        leftPadding: 10
        rightPadding: 10
        verticalAlignment: TextInput.AlignVCenter
        background: Rectangle {
            radius: 9
            color: Theme.Theme.card
            border.color: field.activeFocus ? Theme.Theme.text : Theme.Theme.divider
        }
    }
    component StyledCheck: CheckBox {
        id: check
        font.pixelSize: 13
        spacing: 8
        padding: 4
        indicator: Rectangle {
            x: check.leftPadding
            y: (check.height - height) / 2
            width: 14; height: 14; radius: 3
            color: check.checked ? Theme.Theme.inactive : Theme.Theme.surface
            border.color: Theme.Theme.divider
            Label {
                anchors.centerIn: parent
                text: check.checked ? "✓" : ""
                color: Theme.Theme.text
                font.pixelSize: 12
            }
        }
        contentItem: Label {
            leftPadding: check.indicator.width + check.spacing
            text: check.text
            font: check.font
            color: Theme.Theme.text
            verticalAlignment: Text.AlignVCenter
        }
    }
    component DashedBackground: Item {
        id: dashed
        property real cornerRadius: 8
        Rectangle {
            anchors.fill: parent
            radius: dashed.cornerRadius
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
                startX: dashed.cornerRadius
                startY: 0.75
                PathLine {
                    x: outline.width - dashed.cornerRadius
                    y: 0.75
                }
                PathQuad {
                    x: outline.width - 0.75
                    y: dashed.cornerRadius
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
                DragHandler {
                    target: null
                    enabled: dock.expanded && !dock.locked
                    onActiveChanged: {
                        if (active) {
                            dock.beginMove()
                        } else {
                            dock.endMove()
                        }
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
                    const edges = ["right", "bottom", "left", "top"]
                    const index = edges.indexOf(dock.dockEdge)
                    dock.setDockEdge(edges[(index + 1) % edges.length])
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
                Accessible.name: dock.locked ? qsTr("Unpin panel") : qsTr("Pin panel")
                background: Rectangle {
                    radius: 8
                    color: dock.locked ? Theme.Theme.accent : Theme.Theme.surface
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
            Item {
                id: sidebar
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.topMargin: contentLayout.y + searchRow.y
                anchors.bottomMargin: Theme.Theme.contentVerticalMargin
                anchors.rightMargin: Theme.Theme.contentHorizontalMargin
                width: Theme.Theme.sidebarWidth
                visible: auth.authenticated
                Button {
                    id: addNoteButton
                    enabled: !root.editingNote
                    focusPolicy: Qt.NoFocus
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Theme.Theme.addButtonSize
                    height: Theme.Theme.addButtonSize
                    padding: 8
                    visible: dock.expanded
                    Accessible.name: addPanel.visible ? qsTr("Cancel") : qsTr("Add note")
                    background: Rectangle {
                        radius: 6
                        color: Theme.Theme.card
                        border.width: 1
                        border.color: Theme.Theme.text
                        antialiasing: true
                    }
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
                            noteTitleField.clear()
                            pinNew.checked = false
                        }
                    }
                }
            }
            ColumnLayout {
                id: contentLayout
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.leftMargin: Theme.Theme.contentHorizontalMargin
                anchors.topMargin: Theme.Theme.contentVerticalMargin
                anchors.bottomMargin: Theme.Theme.contentVerticalMargin
                anchors.rightMargin: Theme.Theme.contentHorizontalMargin
                spacing: 0
                visible: auth.authenticated
                RowLayout {
                    id: contentTabs
                    property int currentIndex: 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.Theme.tabHeight
                    Layout.minimumHeight: Theme.Theme.tabHeight
                    Layout.maximumHeight: Theme.Theme.tabHeight
                    spacing: 24
                    onCurrentIndexChanged: {
                        itemModel.pinnedOnly = false
                        itemModel.foldersOnly = currentIndex === 1
                        if (currentIndex === 0)
                            itemModel.folderFilter = ""
                    }
                    Repeater {
                        model: ["Notes", "Groups"]
                        Button {
                            id: tabButton
                            required property int index
                            required property string modelData
                            readonly property bool selected: contentTabs.currentIndex === index
                            focusPolicy: Qt.NoFocus
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            padding: 0
                            text: modelData
                            background: Rectangle {
                                radius: Theme.Theme.tabRadius
                                color: tabButton.selected ? Theme.Theme.card : Theme.Theme.inactive
                                border.width: 2
                                border.color: Theme.Theme.divider
                            }
                            contentItem: Label {
                                text: tabButton.text
                                font.pixelSize: 18
                                font.bold: tabButton.selected
                                color: tabButton.selected ? Theme.Theme.text : Theme.Theme.muted
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            onClicked: contentTabs.currentIndex = index
                        }
                    }
                }
                Rectangle {
                    id: filterBar
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.Theme.filterHeight
                    Layout.minimumHeight: Theme.Theme.filterHeight
                    Layout.maximumHeight: Theme.Theme.filterHeight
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
                                readonly property bool selected: itemModel.kindFilter === modelData.kind
                                focusPolicy: Qt.NoFocus
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.fillHeight: true
                                padding: 0
                                text: modelData.label
                                background: Rectangle {
                                    radius: Theme.Theme.filterRadius
                                    color: filterButton.selected ? Theme.Theme.card : "transparent"
                                }
                                contentItem: Label {
                                    text: filterButton.text
                                    font.pixelSize: 13
                                    color: filterButton.selected ? Theme.Theme.text : Theme.Theme.muted
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                onClicked: {
                                    itemModel.kindFilter = modelData.kind
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    spacing: 4
                    visible: contentTabs.currentIndex === 1 && itemModel.folderNames.length > 0
                    StyledCombo {
                        id: groupFilterCombo
                        Layout.fillWidth: true
                        model: ["All groups"].concat(itemModel.folderNames)
                        displayText: itemModel.folderFilter.length > 0 ? itemModel.folderFilter : qsTr("All groups")
                        onActivated: function(index) {
                            itemModel.folderFilter = index === 0 ? "" : currentText
                        }
                    }
                    Button {
                        id: deleteGroupButton
                        Layout.preferredWidth: 56
                        Layout.preferredHeight: 30
                        enabled: itemModel.folderFilter.length > 0
                        focusPolicy: Qt.NoFocus
                        padding: 0
                        text: qsTr("Delete")
                        background: Rectangle {
                            radius: 9
                            color: deleteGroupButton.down ? Theme.Theme.inactive : Theme.Theme.card
                            border.width: 1
                            border.color: Theme.Theme.divider
                        }
                        contentItem: Label {
                            text: deleteGroupButton.text
                            font.pixelSize: 11
                            color: deleteGroupButton.enabled ? Theme.Theme.text : Theme.Theme.muted
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: {
                            deleteGroupPopup.groupName = itemModel.folderFilter
                            deleteGroupPopup.open()
                        }
                    }
                }
                RowLayout {
                    id: searchRow
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.Theme.searchHeight
                    Layout.minimumHeight: Theme.Theme.searchHeight
                    Layout.maximumHeight: Theme.Theme.searchHeight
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
                        verticalAlignment: TextInput.AlignVCenter
                        placeholderText: qsTr("Search")
                        placeholderTextColor: Theme.Theme.muted
                        color: Theme.Theme.text
                        text: itemModel.searchText
                        onTextEdited: itemModel.searchText = text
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
                        text: itemModel.newestFirst ? "DESC" : "ASC"
                        Accessible.name: qsTr("Sort order")
                        background: DashedBackground {}
                        contentItem: Label {
                            text: sortButton.text
                            color: Theme.Theme.muted
                            font.pixelSize: 11
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                        onClicked: {
                            itemModel.newestFirst = !itemModel.newestFirst
                        }
                    }
                }
                Pane {
                    id: addPanel
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing
                    visible: false
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    Layout.bottomMargin: 8
                    background: Rectangle {
                        radius: 11
                        color: Theme.Theme.card
                        border.color: Theme.Theme.divider
                    }
                    contentItem: ColumnLayout {
                        spacing: 8
                        StyledField {
                            id: noteTitleField
                            Layout.fillWidth: true
                            placeholderText: qsTr("Title (optional)")
                            maximumLength: 80
                        }
                        Label {
                            visible: !itemModel.validTitle(noteTitleField.text)
                            text: qsTr("Maximum 10 words and 80 characters")
                            color: "#b3261e"
                            font.pixelSize: 11
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 90
                            TextArea {
                                id: noteField
                                placeholderText: qsTr("Note text")
                                wrapMode: TextArea.Wrap
                                selectByMouse: true
                                color: Theme.Theme.text
                                placeholderTextColor: Theme.Theme.muted
                                font.pixelSize: 12
                                background: null
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            CheckBox {
                                id: pinNew
                                text: qsTr("Pin")
                                font.pixelSize: 11
                                spacing: 6
                                indicator: Rectangle {
                                    x: pinNew.leftPadding
                                    y: (pinNew.height - height) / 2
                                    width: 12; height: 12; radius: 3
                                    color: Theme.Theme.surface
                                    border.color: Theme.Theme.divider
                                    Label {
                                        anchors.centerIn: parent
                                        text: "✓"; font.pixelSize: 10
                                        color: Theme.Theme.text
                                        visible: pinNew.checked
                                    }
                                }
                                contentItem: Label {
                                    text: pinNew.text; font: pinNew.font
                                    color: Theme.Theme.muted
                                    leftPadding: pinNew.indicator.width + pinNew.spacing
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                            Item {
                                Layout.fillWidth: true
                            }
                            MenuButton {
                                id: addButton
                                text: qsTr("Add")
                                font.pixelSize: 11
                                implicitHeight: 26
                                implicitWidth: 54
                                contentItem: Label {
                                    text: addButton.text; font: addButton.font
                                    color: Theme.Theme.muted
                                    opacity: addButton.enabled ? 1 : 0.4
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                                enabled: noteField.text.trim().length > 0 && itemModel.validTitle(noteTitleField.text)
                                onClicked: {
                                    itemModel.addNote(noteField.text, pinNew.checked, noteTitleField.text)
                                    noteField.clear()
                                    noteTitleField.clear()
                                    pinNew.checked = false
                                    addPanel.visible = false
                                }
                            }
                        }
                    }
                }
                Item {
                    id: notesArea
                    Layout.rightMargin: Theme.Theme.sidebarWidth + Theme.Theme.sidebarSpacing
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 0
                    Layout.preferredHeight: 0
                    ListView {
                        id: list
                        visible: !root.editingNote
                        interactive: !root.editingNote
                        anchors.fill: parent
                        clip: true
                        spacing: 8
                        topMargin: 0
                        bottomMargin: 0
                        boundsBehavior: Flickable.StopAtBounds
                        pixelAligned: true
                        model: itemModel
                        delegate: ItemCard {
                            onGroupMenuChanged: function(open) { root.groupMenuOpen = open }
                            dateColumnWidth: root.dateWidth
                            width: list.width
                            onEditRequested: function(noteId, noteText, noteKind, noteDate, notePinned, noteTitle) {
                                root.editingId = noteId
                                root.editingKind = noteKind
                                root.editingDate = noteDate
                                root.editingPinned = notePinned
                                addPanel.visible = false
                                editField.text = noteText
                                editTitleField.text = noteTitle
                                root.editingNote = true
                                editField.forceActiveFocus()
                            }
                        }
                        ScrollBar.vertical: ScrollBar {
                            id: notesScrollBar
                            visible: !root.editingNote
                            interactive: true
                            parent: sidebar
                            x: Math.round((sidebar.width - width) / 2)
                            y: 0
                            width: Theme.Theme.scrollBarWidth
                            height: Math.max(0, sidebar.height - addNoteButton.height - Theme.Theme.sidebarSpacing)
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
                                implicitWidth: Theme.Theme.scrollBarWidth
                                implicitHeight: 24
                                radius: width / 2
                                antialiasing: true
                                border.width: 0
                                color: notesScrollBar.pressed ? Theme.Theme.accent : Theme.Theme.divider
                            }
                        }
                        Label {
                            anchors.centerIn: parent
                            width: Math.max(0, parent.width - 24)
                            visible: list.count === 0
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            color: Theme.Theme.muted
                            text: qsTr("Історія порожня.")
                        }
                    }
                    Pane {
                        anchors.fill: parent
                        visible: root.editingNote
                        padding: 10
                        background: DashedBackground {}
                        contentItem: ColumnLayout {
                            spacing: 8
                            RowLayout {
                                Layout.fillWidth: true
                                StyledField {
                                    id: editTitleField
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    placeholderText: root.editingKind
                                    maximumLength: 80
                                }
                                Label {
                                    visible: root.editingPinned
                                    text: qsTr("PINNED")
                                    color: Theme.Theme.accent; font.pixelSize: 10
                                }
                                Label {
                                    text: Qt.formatDateTime(root.editingDate, "dd.MM.yy\nh:mm ap").toLowerCase()
                                    color: Theme.Theme.muted; font.pixelSize: 11
                                    Layout.preferredWidth: root.dateWidth
                                    horizontalAlignment: Text.AlignHCenter
                                }
                            }
                            Label {
                                visible: !itemModel.validTitle(editTitleField.text)
                                text: qsTr("Maximum 10 words and 80 characters")
                                color: "#b3261e"
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                            }
                            Flickable {
                                id: editScroll
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                contentWidth: width
                                contentHeight: editField.height
                                boundsBehavior: Flickable.StopAtBounds
                                TextArea.flickable: TextArea {
                                    id: editField
                                    wrapMode: TextEdit.Wrap
                                    selectByMouse: true
                                    font.pixelSize: 12
                                    color: Theme.Theme.text
                                    background: null
                                }
                                ScrollBar.vertical: ScrollBar {
                                    id: editBar
                                    parent: sidebar
                                    visible: root.editingNote
                                    x: Math.round((sidebar.width - width) / 2)
                                    y: 0
                                    width: Theme.Theme.scrollBarWidth
                                    height: Math.max(0, sidebar.height - addNoteButton.height - Theme.Theme.sidebarSpacing)
                                    padding: 0; z: 11
                                    policy: ScrollBar.AlwaysOn
                                    minimumSize: 0.08
                                    background: Rectangle { radius: width / 2; color: Theme.Theme.inactive }
                                    contentItem: Rectangle {
                                        implicitWidth: Theme.Theme.scrollBarWidth
                                        implicitHeight: 24
                                        radius: width / 2
                                        color: editBar.pressed ? Theme.Theme.accent : Theme.Theme.divider
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Repeater {
                                    model: ["Cancel", "Save"]
                                    Button {
                                        id: editAction
                                        required property string modelData
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 24
                                        focusPolicy: Qt.NoFocus
                                        text: modelData
                                        enabled: modelData === "Cancel" || (editField.text.trim().length > 0 && itemModel.validTitle(editTitleField.text))
                                        background: Rectangle {
                                            radius: 5
                                            color: editAction.down ? Theme.Theme.inactive : "transparent"
                                        }
                                        contentItem: Label {
                                            text: editAction.text; font.pixelSize: 11
                                            color: editAction.down ? "#807966" : Theme.Theme.muted
                                            opacity: editAction.enabled ? 1 : 0.4
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                        onClicked: root.finishEditing(modelData === "Save")
                                    }
                                }
                            }
                        }
                    }
                    Rectangle {
                        id: topFade
                        visible: !root.editingNote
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
                                color: Qt.rgba(Theme.Theme.surface.r, Theme.Theme.surface.g, Theme.Theme.surface.b, 0)
                            }
                        }
                    }
                }
            }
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
                        horizontalAlignment: Text.AlignHCenter
                    }
                    StyledCombo {
                        id: authProfileCombo
                        Layout.fillWidth: true
                        model: auth.profiles
                        textRole: "username"
                        onActivated: usernameField.text = currentText
                    }
                    StyledField {
                        id: usernameField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Profile name")
                        text: auth.initialPasswordSetupRequired ? "Default" : ""
                        selectByMouse: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: Theme.Theme.text
                        font.pixelSize: 12
                        text: qsTr("Default is the system profile for existing notes.")
                        visible: auth.initialPasswordSetupRequired
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: Theme.Theme.text
                        font.pixelSize: 12
                        text: qsTr("Password: at least 8 characters, up to 1024 bytes.")
                    }
                    StyledCheck {
                        Layout.fillWidth: true
                        text: qsTr("Stay signed in")
                        checked: auth.rememberSession
                        onToggled: auth.rememberSession = checked
                    }
                    StyledField {
                        id: passwordField
                        Layout.fillWidth: true
                        placeholderText: auth.passwordSetupRequiredFor(usernameField.text) ? qsTr("Create password") : qsTr("Password")
                        echoMode: TextInput.Password
                        selectByMouse: true
                        onAccepted: {
                            if (auth.passwordSetupRequiredFor(
                                    usernameField.text)) {
                                auth.setInitialPassword(usernameField.text, text)
                            } else {
                                auth.login(usernameField.text, text)
                            }
                        }
                    }
                    MenuButton {
                        focusPolicy: Qt.NoFocus
                        Layout.fillWidth: true
                        visible: auth.passwordSetupRequiredFor(usernameField.text)
                        text: qsTr("Set password and sign in")
                        onClicked: auth.setInitialPassword(usernameField.text, passwordField.text)
                    }
                    MenuButton {
                        focusPolicy: Qt.NoFocus
                        Layout.fillWidth: true
                        visible: !auth.passwordSetupRequiredFor(usernameField.text)
                        text: qsTr("Sign in")
                        onClicked: auth.login(usernameField.text, passwordField.text)
                    }
                    MenuButton {
                        focusPolicy: Qt.NoFocus
                        Layout.fillWidth: true
                        text: qsTr("Create profile")
                        enabled: usernameField.text.trim().length > 0 && passwordField.text.length >= 8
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
        Item {
            id: lengthResizeHandle
            visible: dock.expanded
            z: 50
            width: dock.verticalEdge ? parent.width : 10
            height: dock.verticalEdge ? 10 : parent.height
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            Shape {
                anchors.centerIn: parent
                width: 10
                height: 6
                rotation: dock.verticalEdge ? 0 : -90
                antialiasing: true
                ShapePath {
                    strokeColor: Theme.Theme.surface
                    strokeWidth: 2.4
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    joinStyle: ShapePath.RoundJoin
                    startX: 1.5
                    startY: 1.5
                    PathLine {
                        x: 5
                        y: 4.5
                    }
                    PathLine {
                        x: 8.5
                        y: 1.5
                    }
                }
            }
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
            z: 60
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 60
            width: Math.min(parent.width - 32, toastLabel.implicitWidth + 24)
            height: toastLabel.implicitHeight + 16
            radius: 11
            color: Theme.Theme.card
            border.color: Theme.Theme.border
            Label {
                id: toastLabel
                anchors.centerIn: parent
                width: parent.width - 24
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                color: Theme.Theme.text
            }
            Timer {
                id: toastTimer
                interval: 3500
                onTriggered: toast.visible = false
            }
        }
    }
    Popup {
        id: profilePopup
        parent: Overlay.overlay
        width: 220
        padding: 10
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onOpened: {
            const point = profileButton.mapToItem(parent, 0, profileButton.height)
            x = Math.max(8, Math.min(point.x, parent.width - width - 8))
            y = Math.max(8, Math.min(point.y, parent.height - height - 8))
        }
        background: Rectangle {
            radius: 11
            color: Theme.Theme.card
            border.color: Theme.Theme.divider
        }
        contentItem: ColumnLayout {
            spacing: 4
            Label {
                Layout.fillWidth: true
                text: auth.currentUsername
                font.bold: true
                font.pixelSize: 16
                color: Theme.Theme.text
                elide: Text.ElideRight
                padding: 8
            }
            MenuButton {
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                text: qsTr("Settings")
                onClicked: {
                    profilePopup.close()
                    settingsPopup.open()
                }
            }
            MenuButton {
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                text: qsTr("Log out")
                onClicked: {
                    profilePopup.close()
                    auth.logout()
                }
            }
            MenuButton {
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                text: qsTr("Delete account")
                onClicked: {
                    profilePopup.close()
                    deleteAccountPopup.open()
                }
            }
            MenuButton {
                focusPolicy: Qt.NoFocus
                Layout.fillWidth: true
                text: qsTr("Close")
                onClicked: Qt.quit()
            }
        }
    }

    Popup {
    id: deleteAccountPopup
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(320, parent.width - 16)
    padding: 12
    margins: 8
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape

    onOpened: {
        deleteAccountPassword.clear()
        deleteAccountError.text = ""
        deleteAccountPassword.forceActiveFocus()
    }

    onClosed: {
        deleteAccountPassword.clear()
        deleteAccountError.text = ""
    }

    function confirmDeletion() {
        if (deleteAccountPassword.text.length === 0)
            return

        deleteAccountError.text = ""

        const success = auth.deleteAccount(
            deleteAccountPassword.text
        )

        deleteAccountPassword.clear()

        if (success)
            close()
        else
            deleteAccountPassword.forceActiveFocus()
    }

    background: Rectangle {
        radius: 11
        color: Theme.Theme.card
        border.color: Theme.Theme.divider
        border.width: 1
    }

    contentItem: ColumnLayout {
        spacing: 10

        Label {
            Layout.fillWidth: true
            text: qsTr("Delete account")
            font.pixelSize: 16
            font.bold: true
            color: Theme.Theme.text
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Account: %1").arg(auth.currentUsername)
            font.pixelSize: 13
            font.bold: true
            color: Theme.Theme.text
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            text: qsTr(
                "Your account and all its notes, including pinned notes, "
                + "will be permanently deleted. This action cannot be undone."
            )
            font.pixelSize: 13
            color: Theme.Theme.text
            wrapMode: Text.Wrap
        }

        Label {
            Layout.fillWidth: true
            text: qsTr(
                "Before deleting your account, you can export your notes "
                + "using Export / Import in Settings."
            )
            font.pixelSize: 13
            color: Theme.Theme.text
            wrapMode: Text.Wrap
        }

        MenuButton {
            Layout.fillWidth: true
            text: qsTr("Export / Import")
            onClicked: {
                deleteAccountPopup.close()
                transferPopup.open()
            }
        }

        StyledField {
            id: deleteAccountPassword
            Layout.fillWidth: true
            placeholderText: qsTr("Enter your password")
            echoMode: TextInput.Password
            selectByMouse: true
            maximumLength: 1024
        }

        Label {
            id: deleteAccountError
            Layout.fillWidth: true
            visible: text.length > 0
            color: "#b34338"
            font.pixelSize: 12
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Cancel")
                onClicked: deleteAccountPopup.close()
            }

            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Delete account")
                enabled: deleteAccountPassword.text.length > 0
                onClicked: deleteAccountPopup.confirmDeletion()

                background: Rectangle {
                    radius: 8
                    color: parent.enabled
                           ? "#b34338"
                           : Theme.Theme.divider
                }

                contentItem: Label {
                    text: parent.text
                    color: "#ffffff"
                    font.pixelSize: 12
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }

    Connections {
        target: auth

        function onAccountDeletionFailed(message) {
            deleteAccountError.text = message
        }
    }
}

    Popup {
        id: deleteGroupPopup
        property string groupName: ""
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(300, parent.width - 16)
        padding: 12
        margins: 8
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
                    | Popup.CloseOnPressOutside
        onOpened: {
            deleteGroupNotesCheck.checked = false
        }
        background: Rectangle {
            radius: 11
            color: Theme.Theme.card
            border.width: 1
            border.color: Theme.Theme.divider
        }
        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                text: qsTr("Delete group")
                font.pixelSize: 16
                font.bold: true
                color: Theme.Theme.text
            }
            Label {
                Layout.fillWidth: true
                text: qsTr('Delete group "%1"?') .arg(deleteGroupPopup.groupName)
                font.pixelSize: 13
                color: Theme.Theme.text
                wrapMode: Text.Wrap
            }
            StyledCheck {
                id: deleteGroupNotesCheck
                Layout.fillWidth: true
                text: qsTr("Delete notes in this group")
                checked: false
            }
            Label {
                Layout.fillWidth: true
                text: deleteGroupNotesCheck.checked ? qsTr("The group and its notes will be deleted.") : qsTr("Notes will remain in your history.")
                font.pixelSize: 11
                color: Theme.Theme.muted
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Cancel")
                    onClicked: deleteGroupPopup.close()
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Delete")
                    onClicked: {
                        itemModel.removeFolder(deleteGroupPopup.groupName, deleteGroupNotesCheck.checked)
                        deleteGroupPopup.close()
                    }
                }
            }
        }
    }
    Popup {
        id: settingsPopup
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(260, parent.width - 16)
        padding: 12
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            radius: 11; color: Theme.Theme.card
            border.color: Theme.Theme.divider
        }
        contentItem: ColumnLayout {
            spacing: 8
            Label {
                text: qsTr("Settings")
                font.pixelSize: 16; font.bold: true
                color: Theme.Theme.text
            }
            StyledCheck {
                Layout.fillWidth: true
                text: qsTr("Stay signed in")
                checked: auth.rememberSession
                onToggled: auth.rememberSession = checked
            }

            StyledCheck {
                Layout.fillWidth: true
                text: qsTr("Start with Windows")
                checked: startup.enabled
                onToggled: {
                    startup.enabled = checked
                    checked = Qt.binding(function() { return startup.enabled })
                }
            }
            Label {
                Layout.fillWidth: true
                visible: startup.error.length > 0
                text: startup.error
                color: Theme.Theme.text
                wrapMode: Text.WordWrap
                font.pixelSize: 12
            }

            StyledCheck {
                Layout.fillWidth: true
                text: qsTr("Pinned notes only")
                checked: itemModel.pinnedOnly
                onToggled: itemModel.pinnedOnly = checked
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("Auto-delete unpinned notes")
                color: Theme.Theme.text
                font.pixelSize: 13
            }
            Slider {
                id: retentionSlider
                Layout.fillWidth: true
                implicitHeight: 30

                from: 0
                to: 3
                stepSize: 1
                snapMode: Slider.SnapAlways
                live: false
                value: retention.mode

                onPressedChanged: {
                    if (!pressed) retention.mode = Math.round(value)
                }

                onMoved: {
                    if (!pressed) retention.mode = Math.round(value)
                }

                background: Item {
                    x: retentionSlider.leftPadding + 9
                    y: retentionSlider.topPadding
                    width: retentionSlider.availableWidth - 18
                    height: retentionSlider.availableHeight

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width
                        height: 6
                        radius: 3
                        color: "#ded6bf"

                        Rectangle {
                            width: parent.width * retentionSlider.visualPosition
                            height: parent.height
                            radius: 3
                            color: "#0097b2"
                        }
                    }

                    Repeater {
                        model: 4

                        delegate: Rectangle {
                            required property int index

                            x: parent.width * index / 3 - width / 2
                            y: (parent.height - height) / 2
                            width: 6
                            height: 6
                            radius: 3

                            color: index / 3 <= retentionSlider.visualPosition
                                ? "#0097b2" : "#a99c80"
                        }
                    }
                }

                handle: Rectangle {
                    x: retentionSlider.leftPadding
                    + retentionSlider.visualPosition
                    * (retentionSlider.availableWidth - width)

                    y: retentionSlider.topPadding
                    + (retentionSlider.availableHeight - height) / 2

                    implicitWidth: 18
                    implicitHeight: 18
                    radius: 9

                    color: retentionSlider.pressed ? "#0097b2" : "#fff3c2"
                    border.color: Theme.Theme.text
                    border.width: 1
                }
            }
            Label {
                Layout.fillWidth: true
                text: [qsTr("On restart"), qsTr("1 month"), qsTr("3 months"), qsTr("Never")][Math.round(retentionSlider.value)]
                horizontalAlignment: Text.AlignHCenter
                color: Theme.Theme.text
                font.pixelSize: 12
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Export / Import")
                onClicked: {
                    transferPopup.open()
                    settingsPopup.close()
                }
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Close")
                onClicked: settingsPopup.close()
            }
        }
    }
    Popup {
        id: transferPopup
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(280, parent.width - 16)
        padding: 12
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape
        onClosed: backupPassword.clear()
        background: Rectangle {
            radius: 11; color: Theme.Theme.card
            border.color: Theme.Theme.divider
        }
        contentItem: ColumnLayout {
            spacing: 8
            Label {
                text: qsTr("Export / Import")
                font.pixelSize: 16; font.bold: true
                color: Theme.Theme.text
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("Encrypted backup (.nbex). Enter a password of at least 8 characters.")
                color: Theme.Theme.text
                font.pixelSize: 12
            }
            StyledField {
                id: backupPassword
                Layout.fillWidth: true
                placeholderText: qsTr("Backup password")
                echoMode: TextInput.Password
            }
            RowLayout {
                Layout.fillWidth: true
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Export")
                    enabled: backupPassword.text.length >= 8
                    onClicked: exportDialog.open()
                }
                MenuButton {
                    Layout.fillWidth: true
                    text: qsTr("Import")
                    enabled: backupPassword.text.length >= 8
                    onClicked: importDialog.open()
                }
            }
            MenuButton {
                Layout.fillWidth: true
                text: qsTr("Close")
                onClicked: transferPopup.close()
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
            id: panelHover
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
            if (!auth.authenticated) {
                if (root.editingNote) root.finishEditing(false)
                addPanel.visible = false
                noteField.clear()
                noteTitleField.clear()
                pinNew.checked = false
            }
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
