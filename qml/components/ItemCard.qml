import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Shapes
import "../theme" as Theme

// Картка одного запису. Ролі моделі приходять як required-властивості.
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

    readonly property bool isImage: kind === "image"
    readonly property int maxExpandedChars: 20000
    readonly property string shownContent: content.length > maxExpandedChars
                                           ? content.substring(0, maxExpandedChars) + "\u2026"
                                           : content
    readonly property string kindLabel: kind === "image" ? qsTr("MEDIA") : kind === "url" ? qsTr("URL") : qsTr("NOTE")

    property bool expanded: false
    property bool editing: false
    property bool confirmingDelete: false

    function startEditing() {
        editor.text = card.content
        card.expanded = true
        card.editing = true
        editor.forceActiveFocus()
    }

    x: 8
    width: ListView.view ? ListView.view.width - 28 : 300
    padding: 10

    background: Item {
        Rectangle {
            anchors.fill: parent
            radius: 10
            color: card.pinned ? Theme.Theme.accentLight : Theme.Theme.card
        }
        Shape {
            id: cardOutline
            anchors.fill: parent
            antialiasing: true
            ShapePath {
                strokeColor: Theme.Theme.border
                strokeWidth: 1
                strokeStyle: ShapePath.DashLine
                dashPattern: [2, 2]
                fillColor: "transparent"
                startX: 10
                startY: 1
                PathLine { x: cardOutline.width - 10; y: 1 }
                PathQuad { x: cardOutline.width - 1; y: 10; controlX: cardOutline.width - 1; controlY: 1 }
                PathLine { x: cardOutline.width - 1; y: cardOutline.height - 10 }
                PathQuad { x: cardOutline.width - 10; y: cardOutline.height - 1; controlX: cardOutline.width - 1; controlY: cardOutline.height - 1 }
                PathLine { x: 10; y: cardOutline.height - 1 }
                PathQuad { x: 1; y: cardOutline.height - 10; controlX: 1; controlY: cardOutline.height - 1 }
                PathLine { x: 1; y: 10 }
                PathQuad { x: 10; y: 1; controlX: 1; controlY: 1 }
            }
        }
    }

    Timer {
        id: confirmTimer
        interval: 3000
        onTriggered: card.confirmingDelete = false
    }

    property var folderOptions: [qsTr("\u0411\u0435\u0437\u0020\u043f\u0430\u043f\u043a\u0438")].concat(itemModel.folderNames)

    Popup {
        id: folderPopup
        parent: Overlay.overlay
        width: 250
        padding: 12
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onOpened: {
            const point = folderButton.mapToItem(parent, 0, folderButton.height)
            x = Math.max(8, Math.min(point.x, parent.width - width - 8))
            y = Math.max(8, Math.min(point.y, parent.height - height - 8))
        }

        contentItem: ColumnLayout {
            spacing: 8
            Label {
                text: qsTr("\u041f\u0435\u0440\u0435\u043c\u0456\u0441\u0442\u0438\u0442\u0438\u0020\u0434\u043e\u0020\u043f\u0430\u043f\u043a\u0438")
                font.bold: true
            }
            ComboBox {
                Layout.fillWidth: true
                model: card.folderOptions
                currentIndex: card.folderName.length
                              ? card.folderOptions.indexOf(card.folderName) : 0
                onActivated: function(index) {
                    itemModel.setFolder(card.itemId, index === 0 ? "" : currentText)
                    folderPopup.close()
                }
            }
            RowLayout {
                Layout.fillWidth: true
                ToolButton {
                    text: "+"
                    Accessible.name: qsTr("\u0421\u0442\u0432\u043e\u0440\u0438\u0442\u0438\u0020\u043f\u0430\u043f\u043a\u0443")
                    onClicked: {
                        newFolderRow.visible = true
                        newFolderField.forceActiveFocus()
                    }
                }
                Label { text: qsTr("\u041d\u043e\u0432\u0430\u0020\u043f\u0430\u043f\u043a\u0430") }
            }
            RowLayout {
                id: newFolderRow
                Layout.fillWidth: true
                visible: false
                TextField {
                    id: newFolderField
                    Layout.fillWidth: true
                    placeholderText: qsTr("\u041d\u0430\u0437\u0432\u0430\u0020\u043f\u0430\u043f\u043a\u0438")
                    onAccepted: createFolderButton.clicked()
                }
                Button {
                    id: createFolderButton
                    text: qsTr("\u0421\u0442\u0432\u043e\u0440\u0438\u0442\u0438")
                    enabled: newFolderField.text.trim().length > 0
                    onClicked: {
                        itemModel.setFolder(card.itemId, newFolderField.text.trim())
                        folderPopup.close()
                    }
                }
            }
        }
    }

    contentItem: ColumnLayout {
        spacing: 8

        // Шапка й вміст: клік розгортає або згортає картку.
        ColumnLayout {
            id: body

            Layout.fillWidth: true
            spacing: 6

            TapHandler {
                enabled: !card.editing
                onTapped: card.expanded = !card.expanded
            }

            RowLayout {
                Layout.fillWidth: true

                Label {
                    text: card.kind === "text" ? qsTr("Title") : card.kindLabel
                    font.pixelSize: 11
                    font.bold: true
                    color: Theme.Theme.text
                }
                Label {
                    visible: card.pinned
                    text: qsTr("PINNED")
                    font.pixelSize: 11
                    color: Theme.Theme.accent
                }
                Item {
                    Layout.fillWidth: true
                }
                Label {
                    text: Qt.formatDateTime(card.createdAt, "dd.MM.yyyy HH:mm")
                    opacity: 1
                    color: Theme.Theme.muted
                    font.pixelSize: 10
                }
            }

            // Текст або посилання. PlainText обов'язковий: вміст буфера може бути схожим на розмітку.
            Label {
                visible: !card.isImage && !card.editing
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                maximumLineCount: card.expanded ? 100000 : 4
                elide: Text.ElideRight
                text: card.expanded ? card.shownContent : card.preview
                color: card.kind === "url" ? Theme.Theme.accent : Theme.Theme.text
            }

            ImageThumb {
                visible: card.isImage
                Layout.fillWidth: true
                Layout.preferredHeight: implicitHeight
                source: card.imageUrl
                expanded: card.expanded
            }

            // Редагування.
            ColumnLayout {
                visible: card.editing
                Layout.fillWidth: true
                spacing: 6

                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 140

                    TextArea {
                        id: editor
                        wrapMode: TextArea.Wrap
                        selectByMouse: true
                    }
                }
                RowLayout {
                    Layout.fillWidth: true

                    Item {
                        Layout.fillWidth: true
                    }
                    Button {
                        text: qsTr("Скасувати")
                        onClicked: card.editing = false
                    }
                    Button {
                        text: qsTr("Зберегти")
                        highlighted: true
                        enabled: editor.text.trim().length > 0
                        onClicked: {
                            itemModel.editText(card.itemId, editor.text)
                            card.editing = false
                        }
                    }
                }
            }
        }

        // Дії.
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Item { Layout.fillWidth: true }
            ToolButton {
                text: qsTr("Copy")
                font.pixelSize: 11
                padding: 3
                palette.buttonText: Theme.Theme.muted
                onClicked: itemModel.copyToClipboard(card.itemId)
            }
            ToolButton {
                text: card.pinned ? qsTr("Unpin") : qsTr("Pin")
                font.pixelSize: 11
                padding: 3
                palette.buttonText: Theme.Theme.muted
                onClicked: itemModel.setPinned(card.itemId, !card.pinned)
            }
            ToolButton {
                visible: !card.isImage
                enabled: !card.editing
                text: qsTr("Edit")
                font.pixelSize: 11
                padding: 3
                palette.buttonText: Theme.Theme.muted
                onClicked: card.startEditing()
            }
            ToolButton {
                id: folderButton
                text: "\uD83D\uDCC1"
                Accessible.name: card.folderName.length ? qsTr("Group: %1").arg(card.folderName) : qsTr("Move to group")
                font.pixelSize: 15
                padding: 3
                palette.buttonText: Theme.Theme.accent
                onClicked: folderPopup.open()
            }
            ToolButton {
                text: card.confirmingDelete ? qsTr("Confirm?") : qsTr("Delete")
                font.pixelSize: 11
                padding: 3
                palette.buttonText: Theme.Theme.muted
                onClicked: {
                    if (card.confirmingDelete) {
                        itemModel.removeItem(card.itemId)
                    } else {
                        card.confirmingDelete = true
                        confirmTimer.restart()
                    }
                }
            }
        }
    }
}
