import QtQuick

Item {
    id: root

    property string icon: "dock"
    property string dockEdge: "right"
    property bool pressed: false
    property color foreground: "#009bb1"
    property color contrast: "#fff3c4"

    Canvas {
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.save()
            ctx.scale(width / 24, height / 24)
            ctx.lineJoin = "round"
            ctx.lineCap = "round"
            ctx.fillStyle = root.pressed ? root.contrast : root.foreground
            ctx.strokeStyle = root.foreground
            ctx.lineWidth = 2.2

            if (root.icon === "dock") {
                ctx.beginPath()
                ctx.moveTo(5, 2.5)
                ctx.lineTo(19, 2.5)
                ctx.quadraticCurveTo(21.5, 2.5, 21.5, 5)
                ctx.lineTo(21.5, 19)
                ctx.quadraticCurveTo(21.5, 21.5, 19, 21.5)
                ctx.lineTo(5, 21.5)
                ctx.quadraticCurveTo(2.5, 21.5, 2.5, 19)
                ctx.lineTo(2.5, 5)
                ctx.quadraticCurveTo(2.5, 2.5, 5, 2.5)
                ctx.stroke()
                ctx.fillStyle = root.foreground
                if (root.dockEdge === "top") ctx.fillRect(4, 4, 16, 4)
                else if (root.dockEdge === "bottom") ctx.fillRect(4, 16, 16, 4)
                else if (root.dockEdge === "left") ctx.fillRect(4, 4, 4, 16)
                else ctx.fillRect(16, 4, 4, 16)
            } else if (root.icon === "person") {
                ctx.beginPath()
                ctx.arc(12, 6.5, 4.6, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.moveTo(2.5, 21.5)
                ctx.quadraticCurveTo(3, 13.5, 12, 13.5)
                ctx.quadraticCurveTo(21, 13.5, 21.5, 21.5)
                ctx.closePath()
                ctx.fill()
            } else if (root.icon === "pin") {
                ctx.beginPath()
                ctx.arc(16.8, 5.5, 4.4, 0, Math.PI * 2)
                ctx.fill()
                ctx.beginPath()
                ctx.moveTo(14, 8.5)
                ctx.lineTo(19.8, 11.4)
                ctx.lineTo(12.2, 18.7)
                ctx.lineTo(8, 22)
                ctx.lineTo(9.7, 16.8)
                ctx.closePath()
                ctx.fill()
            }
            ctx.restore()
        }
    }

    onIconChanged: children[0].requestPaint()
    onDockEdgeChanged: children[0].requestPaint()
    onPressedChanged: children[0].requestPaint()
}