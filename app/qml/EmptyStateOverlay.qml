import QtQuick
import QtQuick.Layouts

FloatingPanel {
    id: emptyCard
    property bool dragActive: false
    signal openRequested()

    width: 390
    height: 256
    radius: 16
    color: dragActive ? Theme.scrimActive : Theme.overlayScrim
    border.color: dragActive ? Theme.accent : Theme.borderStrong
    border.width: dragActive ? 2 : 1

    Behavior on border.color { ColorAnimation { duration: Theme.fastMs } }
    Behavior on color { ColorAnimation { duration: Theme.fastMs } }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 12
        width: parent.width - 48

        // Minimal wireframe prism emblem
        Canvas {
            id: emblemCanvas
            Layout.alignment: Qt.AlignHCenter
            width: 58
            height: 58
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                var cx = 29, cy = 29, r = 24
                var grad = ctx.createLinearGradient(6, 6, 52, 52)
                grad.addColorStop(0, Theme.accent)
                grad.addColorStop(1, Theme.accentSecondary)

                // Outer glow ring
                ctx.strokeStyle = grad
                ctx.globalAlpha = 0.22
                ctx.lineWidth = 5
                ctx.beginPath()
                ctx.arc(cx, cy, r, 0, Math.PI * 2)
                ctx.stroke()

                // Isometric cube wireframe
                ctx.globalAlpha = 1.0
                ctx.lineWidth = 2
                ctx.lineJoin = "round"
                ctx.beginPath()
                ctx.moveTo(29, 10)
                ctx.lineTo(46, 20)
                ctx.lineTo(46, 38)
                ctx.lineTo(29, 48)
                ctx.lineTo(12, 38)
                ctx.lineTo(12, 20)
                ctx.closePath()
                ctx.moveTo(29, 10)
                ctx.lineTo(29, 29)
                ctx.lineTo(46, 20)
                ctx.moveTo(29, 29)
                ctx.lineTo(12, 20)
                ctx.moveTo(29, 29)
                ctx.lineTo(29, 48)
                ctx.stroke()
            }
            Connections {
                target: Theme
                function onActiveThemeIdChanged() { emblemCanvas.requestPaint() }
            }
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: emptyCard.dragActive ? "Drop to Inspect Model" : "Drop a 3D Model to Begin"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeHeading
            font.weight: Font.DemiBold
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
            text: "Supports GLB, glTF 2.0, Autodesk FBX, Wavefront OBJ, and STL meshes.\nRead-only studio inspection with PBR lighting & animation."
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            lineHeight: 1.35
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            spacing: 10

            StudioButton {
                text: "Open Model…"
                iconName: "open_file"
                variant: "accent"
                pill: true
                implicitHeight: 34
                horizontalPadding: 18
                onClicked: emptyCard.openRequested()
            }

            StudioButton {
                text: "Try Sample Cube"
                iconName: "cube"
                variant: "surface"
                pill: true
                implicitHeight: 34
                horizontalPadding: 16
                onClicked: viewer.loadReferenceCube()
            }
        }
    }
}
