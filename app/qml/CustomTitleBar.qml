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
            id: brandCanvas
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

                ctx.strokeStyle = Theme.textOnAccent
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
            Connections {
                target: Theme
                function onActiveThemeIdChanged() { brandCanvas.requestPaint() }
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
            iconName: "open"
            variant: "surface"
            implicitHeight: 26
            tip: "Open 3D model (Ctrl+O)"
            onClicked: bar.openRequested()
        }
        StudioButton {
            text: "Sample Cube"
            iconName: "cube"
            variant: "ghost"
            implicitHeight: 26
            tip: "Load built-in reference cube"
            onClicked: viewer.loadReferenceCube()
        }
        StudioButton {
            text: "Close"
            iconName: "close_model"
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
            implicitHeight: 24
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
                        color: Theme.accentText
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                        font.bold: true
                    }
                }
            }
        }

        Item { Layout.fillWidth: true }

        // Live theme switcher
        StudioComboBox {
            implicitWidth: 148
            implicitHeight: 26
            iconName: "theme"
            model: Theme.themeLabels
            // One icon per entry in Theme.themeIds: prism_dark, midnight_amber, prism_light
            itemIcons: ["moon", "stars", "sun"]
            currentIndex: Math.max(0, Theme.themeIds.indexOf(viewer.activeTheme))
            onActivated: (idx) => {
                if (idx >= 0 && idx < Theme.themeIds.length) {
                    viewer.activeTheme = Theme.themeIds[idx]
                }
            }
        }

        // Inspector toggle
        StudioButton {
            text: "Inspector"
            iconName: "inspector"
            variant: "surface"
            implicitHeight: 26
            checked: bar.inspectorOpen
            tip: "Toggle read-only model inspector"
            onClicked: bar.toggleInspector()
        }

        Rectangle {
            implicitWidth: 1
            implicitHeight: 18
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
                iconName: "minimize"
                onClicked: if (bar.targetWindow) bar.targetWindow.showMinimized()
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
                iconName: (bar.targetWindow && bar.targetWindow.visibility === Window.Maximized) ? "restore" : "maximize"
            }

            StudioButton {
                implicitWidth: 36
                implicitHeight: 26
                horizontalPadding: 0
                variant: "danger"
                tip: "Close PrismView"
                onClicked: if (bar.targetWindow) bar.targetWindow.close()
                iconName: "window_close"
            }
        }
    }
}
