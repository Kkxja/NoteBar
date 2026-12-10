import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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
    readonly property string kindLabel: kind === "image" ? qsTr("ЗОБРАЖЕННЯ")
                                        : kind === "url" ? qsTr("ПОСИЛАННЯ")
                                        : qsTr("ТЕКСТ")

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
    width: ListView.view ? ListView.view.width - 16 : 300
    padding: 10

    background: Rectangle {
        radius: 6
        color: card.pinned ? Qt.alpha(card.palette.highlight, 0.10) : card.palette.base
        border.color: card.palette.mid
    }

    Timer {
        id: confirmTimer
        interval: 3000
        onTriggered: card.confirmingDelete = false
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
                    text: card.kindLabel
                    font.pixelSize: 11
                    font.bold: true
                    opacity: 0.7
                }
                Label {
                    visible: card.pinned
                    text: qsTr("· закріплено")
                    font.pixelSize: 11
                    color: card.palette.highlight
                }
                Item {
                    Layout.fillWidth: true
                }
                Label {
                    text: Qt.formatDateTime(card.createdAt, "dd.MM.yyyy HH:mm")
                    font.pixelSize: 11
                    opacity: 0.6
                }
            }

            // Текст або посилання. PlainText обов'язковий: вміст буфера може бути схожим на розмітку.
            Label {
                visible: !card.isImage && !card.editing
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                maximumLineCount: card.expanded ? 100000 : 3
                elide: Text.ElideRight
                text: card.expanded ? card.shownContent : card.preview
                color: card.kind === "url" ? card.palette.link : card.palette.text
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

            Button {
                text: qsTr("Копіювати")
                flat: true
                onClicked: itemModel.copyToClipboard(card.itemId)
            }
            Button {
                text: card.pinned ? qsTr("Відкріпити") : qsTr("Закріпити")
                flat: true
                onClicked: itemModel.setPinned(card.itemId, !card.pinned)
            }
            Button {
                visible: !card.isImage
                enabled: !card.editing
                text: qsTr("Редагувати")
                flat: true
                onClicked: card.startEditing()
            }
            TextField {
                Layout.preferredWidth: 110
                placeholderText: card.folderName.length ? card.folderName : qsTr("Папка")
                text: ""
                selectByMouse: true
                onAccepted: {
                    itemModel.setFolder(card.itemId, text)
                    clear()
                }
            }
            Item {
                Layout.fillWidth: true
            }
            Button {
                text: card.confirmingDelete ? qsTr("Підтвердити?") : qsTr("Видалити")
                flat: true
                highlighted: card.confirmingDelete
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
