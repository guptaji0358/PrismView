import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: bar
    required property var targetWindow
    property bool inspectorOpen: true

    signal openRequested()
    signal toggleInspector()

    height: Theme.titleBarHeight
    color: Theme.surface

    // Drag-to-move & double-click maximize/restore on empty chrome area
    DragHandler {
        id: dragHandler
        target: null
        grabPermissions: PointerHandler.CanTakeOverFromAnything
        onActiveChanged: {
            if (active && targetWindow) {
                targetWindow.startSystemMove()
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        propagateComposedEvents: true
        onDoubleClicked: {
            if (!targetWindow) return
            if (targetWindow.visibility === Window.Maximized) {
                targetWindow.showNormal()
            } else {
                targetWindow.showMaximized()
            }
        }
        onPressed: (mouse) => {
            mouse.accepted = false
        }
    }

    // Bottom hairline
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 6
        spacing: 8

        // Custom geometric Prism brand mark
        Canvas {
            width: 22
            height: 22
            Layout.alignment: Qt.AlignVCenter
            onPaint: {
                var ctx = getContext("2d")
                ctx.reset()
                var grad = ctx.createLinearGradient(0, 0, 22, 22)
                grad.addColorStop(0, Theme.accent)
                grad.addColorStop(1, Theme.accentSecondary)
                ctx.fillStyle = grad
                ctx.beginPath()
                ctx.moveTo(11, 2)
                ctx.lineTo(20, 7.2)
                ctx.lineTo(20, 14.8)
                ctx.lineTo(11, 20)
                ctx.lineTo(2, 14.8)
                ctx.lineTo(2, 7.2)
                ctx.closePath()
                ctx.fill()

                ctx.strokeStyle = "#ffffff"
                ctx.globalAlpha = 0.85
                ctx.lineWidth = 1.2
                ctx.beginPath()
                ctx.moveTo(11, 2)
                ctx.lineTo(11, 11)
                ctx.lineTo(20, 7.2)
                ctx.moveTo(11, 11)
                ctx.lineTo(2, 7.2)
                ctx.moveTo(11, 11)
                ctx.lineTo(11, 20)
                ctx.stroke()
            }
        }

        Text {
            text: "PrismView"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeTitle
            font.weight: Font.DemiBold
            font.letterSpacing: 0.3
            Layout.rightMargin: 4
        }

        Rectangle {
            width: 1
            height: 18
            color: Theme.border
        }

        // Quick file actions
        StudioButton {
            text: "Open"
            variant: "surface"
            implicitHeight: 26
            tip: "Open 3D model (Ctrl+O)"
            onClicked: bar.openRequested()
        }
        StudioButton {
            text: "Sample Cube"
            variant: "ghost"
            implicitHeight: 26
            tip: "Load built-in reference cube"
            onClicked: viewer.loadReferenceCube()
        }
        StudioButton {
            text: "Close"
            variant: "ghost"
            implicitHeight: 26
            enabled: viewer.hasModel
            tip: "Close current model (Ctrl+W)"
            onClicked: viewer.closeModel()
        }

        Item { Layout.fillWidth: true }

        // Active document pill in center-right
        Rectangle {
            visible: viewer.hasModel
            height: 24
            radius: Theme.radiusPill
            color: Theme.surfaceAlt
            border.color: Theme.border
            border.width: 1
            implicitWidth: Math.min(docRow.implicitWidth + 18, 300)

            RowLayout {
                id: docRow
                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    color: Theme.success
                }

                Text {
                    text: viewer.modelName
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.sizeSmall
                    elide: Text.ElideMiddle
                    Layout.maximumWidth: 190
                }

                Rectangle {
                    height: 16
                    radius: 4
                    color: Theme.accentSoft
                    implicitWidth: fmtLbl.implicitWidth + 8
                    Text {
                        id: fmtLbl
                        anchors.centerIn: parent
                        text: viewer.formatLabel
                        color: "#b7d4ff"
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }

        // Inspector toggle
        StudioButton {
            text: bar.inspectorOpen ? "Inspector" : "Inspector"
            variant: "surface"
            implicitHeight: 26
            checked: bar.inspectorOpen
            tip: "Toggle read-only model inspector"
            onClicked: bar.toggleInspector()
        }

        Rectangle {
            width: 1
            height: 18
            color: Theme.border
            Layout.leftMargin: 2
            Layout.rightMargin: 2
        }

        // Custom minimalist window buttons (non-Windows chrome)
        RowLayout {
            spacing: 2

            StudioButton {
                implicitWidth: 34
                implicitHeight: 26
                horizontalPadding: 0
                variant: "ghost"
                tip: "Minimize"
                onClicked: if (bar.targetWindow) bar.targetWindow.showMinimized()
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 10
                        height: 1.5
                        radius: 1
                        color: parent.parent.hovered ? "#ffffff" : Theme.textMuted
                    }
                }
            }

            StudioButton {
                implicitWidth: 34
                implicitHeight: 26
                horizontalPadding: 0
                variant: "ghost"
                tip: (bar.targetWindow && bar.targetWindow.visibility === Window.Maximized) ? "Restore" : "Maximize"
                onClicked: {
                    if (!bar.targetWindow) return
                    if (bar.targetWindow.visibility === Window.Maximized) {
                        bar.targetWindow.showNormal()
                    } else {
                        bar.targetWindow.showMaximized()
                    }
                }
                contentItem: Item {
                    Rectangle {
                        anchors.centerIn: parent
                        width: 9
                        height: 9
                        radius: 2
                        color: "transparent"
                        border.color: parent.parent.hovered ? "#ffffff" : Theme.textMuted
                        border.width: 1.4
                    }
                }
            }

            StudioButton {
                implicitWidth: 36
                implicitHeight: 26
                horizontalPadding: 0
                variant: "danger"
                tip: "Close PrismView"
                onClicked: if (bar.targetWindow) bar.targetWindow.close()
                contentItem: Canvas {
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        ctx.strokeStyle = parent.hovered ? "#ffffff" : Theme.textMuted
                        ctx.lineWidth = 1.5
                        ctx.lineCap = "round"
                        var cx = width / 2, cy = height / 2, d = 4.2
                        ctx.beginPath()
                        ctx.moveTo(cx - d, cy - d)
                        ctx.lineTo(cx + d, cy + d)
                        ctx.moveTo(cx + d, cy - d)
                        ctx.lineTo(cx - d, cy + d)
                        ctx.stroke()
                    }
                    Connections {
                        target: parent
                        function onHoveredChanged() { parent.requestPaint() }
                    }
                }
            }
        }
    }
}
