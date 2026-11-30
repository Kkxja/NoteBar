import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: root

    visible: true
    width: 360
    height: 640
    title: qsTr("NoteBar")

    Label {
        anchors.centerIn: parent
        text: qsTr("NoteBar")
        font.pixelSize: 24
    }
}