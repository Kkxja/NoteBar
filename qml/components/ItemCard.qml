import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes
import "../theme" as Theme

Frame {
    id: card

    required property var itemId
    required property string kind
    required property string preview
    required property string content
    required property url imageUrl
    required property bool pinned
    required property date createdAt
    required property string folderName
    required property string noteTitle

    property int dateColumnWidth: 58

    readonly property bool isImage: kind === "image"

    readonly property int maxExpandedChars: 20000

    readonly property string shownContent:
        content.length > maxExpandedChars
        ? content.substring(0, maxExpandedChars) + "\u2026"
        : content

    readonly property string kindLabel:
        kind === "image" ? qsTr("MEDIA")
        : kind === "url" ? qsTr("URL")
        : qsTr("Title")

    readonly property string displayedTitle:
        noteTitle.length > 0 ? noteTitle : kindLabel

    property bool expanded: false
    property bool confirmingDelete: false

    property var folderOptions:
        [qsTr("No group")].concat(itemModel.folderNames)

    signal groupMenuChanged(bool open)

    Component.onDestruction: {
        if (folderPopup.visible)
            card.groupMenuChanged(false)
    }

    signal editRequested(
        var noteId,
        string noteText,
        string noteKind,
        date noteDate,
        bool notePinned,
        string noteTitle
    )

    component StyledCombo: ComboBox {
        id: combo

        implicitHeight: 30
        font.pixelSize: 12

        leftPadding: 10
        rightPadding: 28

        background: Rectangle {
            radius: 9
            color: Theme.Theme.card
            border.color: Theme.Theme.divider
        }

        contentItem: Label {
            text: combo.displayText
            font: combo.font

            color: Theme.Theme.text
            elide: Text.ElideRight

            verticalAlignment: Text.AlignVCenter
        }

        indicator: Label {
            x: combo.width - width - 10
            y: (combo.height - height) / 2

            text: "⌄"
            color: Theme.Theme.text
            font.pixelSize: 16
        }

        delegate: ItemDelegate {
            id: option

            required property int index
            required property string modelData

            width: combo.width - 8
            height: 28

            highlighted: combo.highlightedIndex === index

            contentItem: Label {
                text: option.modelData

                color: Theme.Theme.text
                font.pixelSize: 12

                elide: Text.ElideRight

                verticalAlignment: Text.AlignVCenter
            }

            background: Rectangle {
                radius: 6

                color: option.highlighted || option.hovered
                    ? Theme.Theme.card
                    : Theme.Theme.surface
            }
        }

        popup: Popup {
            y: combo.height + 4

            width: combo.width

            padding: 4

            implicitHeight: Math.min(
                contentItem.implicitHeight + 8,
                180
            )

            background: Rectangle {
                radius: 9
                color: Theme.Theme.surface
                border.color: Theme.Theme.divider
            }

            contentItem: ListView {
                clip: true

                implicitHeight: contentHeight

                model: combo.popup.visible
                    ? combo.delegateModel
                    : null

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

            color: menuButton.down
                ? Theme.Theme.inactive
                : Theme.Theme.surface

            border.color: Theme.Theme.divider
        }

        contentItem: Label {
            text: menuButton.text
            font: menuButton.font

            color: Theme.Theme.text

            opacity: menuButton.enabled ? 1 : 0.4

            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    padding: 10

    background: Item {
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
                strokeColor: Theme.Theme.border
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

    component ActionButton: Button {
        id: actionButton

        Layout.fillWidth: true

        Layout.preferredWidth:
            contentItem.implicitWidth + 4

        Layout.minimumWidth:
            contentItem.implicitWidth + 4

        Layout.preferredHeight: 24
        Layout.minimumHeight: 24
        Layout.maximumHeight: 24

        padding: 0

        focusPolicy: Qt.NoFocus

        background: Rectangle {
            radius: 5

            color: actionButton.down
                ? Theme.Theme.inactive
                : "transparent"

            Behavior on color {
                ColorAnimation {
                    duration: 90
                }
            }
        }

        contentItem: Label {
            text: actionButton.text

            font.pixelSize: 11

            color: actionButton.down
                ? "#807966"
                : Theme.Theme.muted

            Behavior on color {
                ColorAnimation {
                    duration: 90
                }
            }

            opacity: actionButton.enabled ? 1 : 0.4

            elide: Text.ElideRight

            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component Separator: Label {
        text: "|"

        color: Theme.Theme.muted

        font.pixelSize: 11

        Layout.preferredHeight: 24

        verticalAlignment: Text.AlignVCenter
    }

    Timer {
        id: confirmTimer

        interval: 3000

        onTriggered: card.confirmingDelete = false
    }

    contentItem: ColumnLayout {
        spacing: 8

        RowLayout {
            Layout.fillWidth: true

            spacing: 8

            ColumnLayout {
                id: body

                Layout.fillWidth: true

                Layout.alignment: Qt.AlignTop

                spacing: 6

                TapHandler {
                    enabled: true

                    onTapped:
                        card.expanded = !card.expanded
                }

                RowLayout {
                    Layout.fillWidth: true

                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0

                        text: card.displayedTitle

                        textFormat: Text.PlainText

                        font.pixelSize: 12
                        font.bold: true

                        color: Theme.Theme.text

                        wrapMode: card.expanded
                            ? Text.Wrap
                            : Text.NoWrap

                        maximumLineCount:
                            card.expanded ? 10 : 1

                        elide: Text.ElideRight
                    }

                    Label {
                        visible: card.pinned

                        text: qsTr("PINNED")

                        font.pixelSize: 10

                        color: Theme.Theme.accent

                        Layout.alignment: Qt.AlignTop
                    }
                }

                Label {
                    visible: !card.isImage

                    Layout.fillWidth: true

                    text: card.expanded
                        ? card.shownContent
                        : card.preview

                    textFormat: Text.PlainText

                    wrapMode: Text.Wrap

                    maximumLineCount:
                        card.expanded ? 100000 : 4

                    elide: Text.ElideRight

                    color: Theme.Theme.text

                    font.pixelSize: 12
                }

                ImageThumb {
                    visible: card.isImage

                    Layout.fillWidth: true

                    Layout.preferredHeight: implicitHeight

                    source: card.imageUrl

                    expanded: card.expanded
                }
            }

            Label {
                text: Qt.formatDateTime(
                    card.createdAt,
                    "dd.MM.yy"
                ) + "\n" + Qt.formatDateTime(
                    card.createdAt,
                    "h:mm ap"
                ).toLowerCase()

                color: Theme.Theme.muted

                font.pixelSize: 11

                Layout.preferredWidth:
                    card.dateColumnWidth

                Layout.minimumWidth:
                    card.dateColumnWidth

                Layout.maximumWidth:
                    card.dateColumnWidth

                Layout.rightMargin: -card.rightPadding

                Layout.alignment: Qt.AlignTop

                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
        }

        RowLayout {
            Layout.fillWidth: true

            spacing: 4

            Item {
                Layout.fillWidth: true

                Layout.preferredWidth: 0
            }

            ActionButton {
                text: qsTr("Copy")

                onClicked:
                    itemModel.copyToClipboard(card.itemId)
            }

            Separator {}

            ActionButton {
                text: card.pinned
                    ? qsTr("Unpin")
                    : qsTr("Pin")

                onClicked: itemModel.setPinned(
                    card.itemId,
                    !card.pinned
                )
            }

            Separator {}

            ActionButton {
                text: qsTr("Edit")

                enabled: !card.isImage

                onClicked: card.editRequested(
                    card.itemId,
                    card.content,
                    card.kindLabel,
                    card.createdAt,
                    card.pinned,
                    card.noteTitle
                )
            }

            Separator {}

            ActionButton {
                text: card.confirmingDelete
                    ? qsTr("Confirm")
                    : qsTr("Delete")

                onClicked: {
                    if (card.confirmingDelete) {
                        itemModel.removeItem(card.itemId)
                    } else {
                        card.confirmingDelete = true

                        confirmTimer.restart()
                    }
                }
            }

            Separator {}

            ActionButton {
                id: folderButton

                text: qsTr("Group")

                Accessible.name: card.folderName.length
                    ? qsTr("Group: %1").arg(card.folderName)
                    : qsTr("Move to group")

                onClicked: folderPopup.open()
            }
        }
    }

    Popup {
        id: folderPopup

        parent: Overlay.overlay

        anchors.centerIn: parent

        width: Math.min(
            250,
            parent.width - 16
        )

        margins: 8

        padding: 12

        modal: true

        focus: true

        closePolicy:
            Popup.CloseOnEscape |
            Popup.CloseOnPressOutside

        background: Rectangle {
            radius: 11

            color: Theme.Theme.card

            border.color: Theme.Theme.divider
        }

        onVisibleChanged:
            card.groupMenuChanged(visible)

        onClosed: {
            newFolderRow.visible = false

            newFolderField.clear()
        }

        contentItem: ColumnLayout {
            spacing: 8

            Label {
                text: qsTr("Move to group")

                font.bold: true

                color: Theme.Theme.text
            }

            StyledCombo {
                Layout.fillWidth: true

                model: card.folderOptions

                currentIndex: card.folderName.length
                    ? card.folderOptions.indexOf(
                        card.folderName
                    )
                    : 0

                onActivated: function(index) {
                    itemModel.setFolder(
                        card.itemId,
                        index === 0 ? "" : currentText
                    )

                    folderPopup.close()
                }
            }

            RowLayout {
                Layout.fillWidth: true

                MenuButton {
                    Layout.fillWidth: true

                    text: qsTr("+ New group")

                    Accessible.name: qsTr("Create group")

                    onClicked: {
                        newFolderRow.visible = true

                        newFolderField.forceActiveFocus()
                    }
                }
            }

            RowLayout {
                id: newFolderRow

                Layout.fillWidth: true

                visible: false

                TextField {
                    id: newFolderField

                    Layout.fillWidth: true

                    placeholderText: qsTr("Group name")

                    color: Theme.Theme.text

                    placeholderTextColor: Theme.Theme.muted

                    font.pixelSize: 12

                    background: Rectangle {
                        radius: 9

                        color: Theme.Theme.surface

                        border.color: Theme.Theme.divider
                    }

                    onAccepted: {
                        if (text.trim().length > 0) {
                            itemModel.setFolder(
                                card.itemId,
                                text.trim()
                            )

                            folderPopup.close()
                        }
                    }
                }

                MenuButton {
                    text: qsTr("Create")

                    enabled:
                        newFolderField.text.trim().length > 0

                    onClicked: {
                        itemModel.setFolder(
                            card.itemId,
                            newFolderField.text.trim()
                        )

                        folderPopup.close()
                    }
                }
            }
        }
    }
}