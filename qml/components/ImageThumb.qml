import QtQuick
import QtQuick.Controls

// Мініатюра зображення запису. Декодування обмежене за висотою, щоб великі
// скриншоти не завантажувалися в пам'ять повністю.
Item {
    id: root

    property url source
    property bool expanded: false

    implicitHeight: expanded ? 360 : 110

    Image {
        id: image

        anchors.fill: parent
        source: root.source
        fillMode: Image.PreserveAspectFit
        horizontalAlignment: Image.AlignLeft
        asynchronous: true
        cache: false
        sourceSize.height: root.expanded ? 720 : 220
    }

    BusyIndicator {
        anchors.centerIn: parent
        running: image.status === Image.Loading
        visible: running
    }

    Label {
        anchors.centerIn: parent
        visible: image.status === Image.Error || (root.source == "" && image.status === Image.Null)
        text: qsTr("Зображення недоступне")
        opacity: 0.6
    }
}