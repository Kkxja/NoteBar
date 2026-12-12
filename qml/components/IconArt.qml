import QtQuick

Item {
    id: root

    property string icon: "dock"
    property string dockEdge: "right"
    property bool pressed: false
    property color foreground: "#0097b2"
    property color contrast: "#fff3c2"

    Item {
        anchors.fill: parent
        visible: root.icon === "dock"

        rotation: root.dockEdge === "bottom" ? 0
                : root.dockEdge === "left" ? 90
                : root.dockEdge === "top" ? 180 : 270

        Behavior on rotation {
            RotationAnimation {
                duration: 160
                direction: RotationAnimation.Shortest
                easing.type: Easing.InOutQuad
            }
        }

        Rectangle {
            anchors.fill: parent
            radius: width * 0.20
            color: root.contrast
        }

        Rectangle {
            anchors.fill: parent
            anchors.margins: parent.width * 0.0625
            radius: width * 0.17
            color: root.foreground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.leftMargin: parent.width * 0.086
                anchors.rightMargin: parent.width * 0.086
                anchors.bottomMargin: parent.height * 0.071
                height: parent.height * 0.60
                radius: width * 0.17
                color: root.contrast
            }
        }
    }

    Canvas {
        id: artwork
        anchors.fill: parent
        visible: root.icon !== "dock"
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            ctx.scale(width / 80, height / 80)
            ctx.fillStyle = root.pressed ? root.contrast : root.foreground

            if (root.icon === "person") {
                ctx.beginPath()
                ctx.arc(40, 30, 15, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.arc(40, 74, 25, Math.PI, Math.PI * 2)
                ctx.closePath()
                ctx.fill()
            } else if (root.icon === "pin") {
                // Заокруглений трикутник

                ctx.beginPath()

                ctx.moveTo(40, 24)

                ctx.lineTo(20, 68)

                ctx.quadraticCurveTo(17, 75, 22, 71)

                ctx.quadraticCurveTo(49, 38, 56, 24)

                ctx.closePath()
                ctx.fill()

                // Коло

                ctx.beginPath()

                ctx.arc(49, 24, 13, 0, Math.PI * 2)

                ctx.fill()
            }
            ctx.restore()
        }
    }

    onIconChanged: artwork.requestPaint()
    onPressedChanged: artwork.requestPaint()
    onForegroundChanged: artwork.requestPaint()
    onContrastChanged: artwork.requestPaint()
}
