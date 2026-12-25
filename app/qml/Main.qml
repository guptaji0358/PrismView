import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PrismView 1.0
import "components"

ApplicationWindow {
    id: window
    width: 1360
    height: 840
    minimumWidth: 940
    minimumHeight: 620
    visible: true
    flags: Qt.Window | Qt.FramelessWindowHint
    title: viewer.hasModel
        ? "PrismView — " + viewer.modelName
        : "PrismView — 3D Model Viewer"
    color: Theme.bg

    property bool dragHovering: false
    property bool captureTransparentBg: false

    Component.onCompleted: Theme.activeThemeId = viewer.activeTheme
    Connections {
        target: viewer
        function onUiSettingsChanged() {
            if (Theme.activeThemeId !== viewer.activeTheme) {
                Theme.activeThemeId = viewer.activeTheme
            }
        }
    }

    // Keyboard shortcuts
    Shortcut { sequence: "Ctrl+O"; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: viewer.closeModel() }
    Shortcut { sequence: "R"; onActivated: viewer.resetCamera() }
    Shortcut { sequence: "F"; onActivated: viewer.fitModel(viewport.width, viewport.height) }
    Shortcut { sequence: "G"; onActivated: viewer.showGrid = !viewer.showGrid }
    Shortcut { sequence: "Space"; onActivated: viewer.togglePlayPause() }
    Shortcut { sequence: "I"; onActivated: viewer.inspectorOpen = !viewer.inspectorOpen }
    Shortcut { sequence: "0"; onActivated: viewer.setCameraPreset(0) }
    Shortcut { sequence: "1"; onActivated: viewer.setCameraPreset(1) }
    Shortcut { sequence: "2"; onActivated: viewer.setCameraPreset(2) }
    Shortcut { sequence: "3"; onActivated: viewer.setCameraPreset(3) }
    Shortcut { sequence: "4"; onActivated: viewer.setCameraPreset(4) }
    Shortcut { sequence: "5"; onActivated: viewer.setCameraPreset(5) }
    Shortcut { sequence: "6"; onActivated: viewer.setCameraPreset(6) }

    FileDialog {
        id: openDialog
        title: "Open 3D Model"
        nameFilters: [
            "Supported 3D Models (*.glb *.gltf *.fbx *.obj *.stl)",
            "glTF 2.0 (*.glb *.gltf)",
            "Autodesk FBX (*.fbx)",
            "Wavefront OBJ (*.obj)",
            "STL Mesh (*.stl)",
            "All Files (*.*)"
        ]
        onAccepted: viewer.openModel(selectedFile.toString())
    }

    FileDialog {
        id: saveScreenshotDialog
        title: "Save Viewport Screenshot"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: ["PNG Image (*.png)"]
        onAccepted: viewer.saveScreenshot(selectedFile.toString(), window.captureTransparentBg)
    }

    FileDialog {
        id: openHdrDialog
        title: "Load HDR Environment Map"
        nameFilters: ["Radiance HDR (*.hdr)", "All Files (*.*)"]
        onAccepted: viewer.loadEnvironmentHdr(selectedFile.toString())
    }

    // Outer frameless shell with subtle crisp border
    Rectangle {
        id: shell
        anchors.fill: parent
        color: Theme.bg
        border.color: window.active ? Theme.borderStrong : Theme.border
        border.width: window.visibility === Window.Maximized ? 0 : 1
        clip: true

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: window.visibility === Window.Maximized ? 0 : 1
            spacing: 0

            // Custom frameless title bar
            CustomTitleBar {
                Layout.fillWidth: true
                targetWindow: window
                inspectorOpen: viewer.inspectorOpen
                onOpenRequested: openDialog.open()
                onToggleInspector: viewer.inspectorOpen = !viewer.inspectorOpen
            }

            // Edge-to-edge 3D viewport stage with floating glass chrome
            Item {
                id: viewportHost
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                ViewportItem {
                    id: viewport
                    anchors.fill: parent
                    controller: viewer
                }

                // Orbit / Pan / Zoom mouse handler
                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                    property real lastX: 0
                    property real lastY: 0
                    property bool dragging: false

                    onPressed: (mouse) => {
                        lastX = mouse.x
                        lastY = mouse.y
                        dragging = true
                        viewer.setViewportDragging(true)
                    }
                    onReleased: {
                        dragging = false
                        viewer.setViewportDragging(false)
                    }
                    onCanceled: {
                        dragging = false
                        viewer.setViewportDragging(false)
                    }
                    onPositionChanged: (mouse) => {
                        if (!dragging) return
                        const dx = mouse.x - lastX
                        const dy = mouse.y - lastY
                        lastX = mouse.x
                        lastY = mouse.y
                        const isPan = (mouse.buttons & Qt.MiddleButton)
                                   || (mouse.buttons & Qt.RightButton)
                                   || ((mouse.buttons & Qt.LeftButton) && (mouse.modifiers & Qt.ShiftModifier))
                        if (isPan) {
                            viewer.pan(dx, dy, height)
                        } else if (mouse.buttons & Qt.LeftButton) {
                            viewer.orbit(dx, dy)
                        }
                    }
                    onWheel: (wheel) => {
                        viewer.zoom(wheel.angleDelta.y / 120.0)
                    }
                }

                // Drag & drop support
                DropArea {
                    anchors.fill: parent
                    onEntered: (drag) => {
                        if (drag.hasUrls) {
                            window.dragHovering = true
                            drag.accept()
                        }
                    }
                    onExited: { window.dragHovering = false }
                    onDropped: (drop) => {
                        window.dragHovering = false
                        if (drop.hasUrls && drop.urls.length > 0) {
                            viewer.openModel(drop.urls[0].toString())
                        }
                    }
                }

                // Subtle glowing border when dragging a file over a loaded scene
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 8
                    radius: Theme.radiusPanel
                    color: "transparent"
                    border.color: Theme.accent
                    border.width: 2
                    visible: window.dragHovering && viewer.hasModel
                    opacity: 0.85
                }

                // Floating Top-Left Viewport HUD Pill
                FloatingPanel {
                    id: hudBar
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.margins: Theme.edgeMargin
                    height: Theme.hudHeight
                    radius: Theme.radiusPill
                    width: Math.min(hudRow.implicitWidth + 16, viewportHost.width - (viewer.inspectorOpen ? Theme.inspectorWidth + 132 : 124))

                    Flickable {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        clip: true
                        contentWidth: hudRow.implicitWidth
                        contentHeight: height
                        boundsBehavior: Flickable.StopAtBounds
                        interactive: contentWidth > width

                        RowLayout {
                            id: hudRow
                            y: (parent.height - height) / 2
                            spacing: 3

                        StudioComboBox {
                            implicitWidth: 112
                            implicitHeight: 26
                            iconName: "shading"
                            model: ["Material PBR", "Solid Clay", "Wireframe"]
                            itemIcons: ["shading", "cube", "wireframe"]
                            currentIndex: viewer.shadingMode
                            onActivated: (idx) => viewer.shadingMode = idx
                        }

                        StudioButton {
                            text: "Wire"
                            iconName: "wireframe"
                            pill: true
                            implicitHeight: 26
                            enabled: viewer.shadingMode !== 2
                            checked: viewer.wireframeOverlay
                            tip: "Overlay wireframe edges on PBR / Solid shading"
                            onClicked: viewer.wireframeOverlay = !viewer.wireframeOverlay
                        }

                        StudioButton {
                            text: viewer.orthographic ? "Ortho" : "Persp"
                            iconName: viewer.orthographic ? "ortho" : "persp"
                            pill: true
                            implicitHeight: 26
                            checked: viewer.orthographic
                            tip: "Toggle Perspective / Orthographic camera"
                            onClicked: viewer.orthographic = !viewer.orthographic
                        }

                        Rectangle { width: 1; height: 18; color: Theme.border; Layout.leftMargin: 2; Layout.rightMargin: 2 }

                        StudioComboBox {
                            implicitWidth: 88
                            implicitHeight: 26
                            iconName: "camera"
                            model: ["Iso", "Front", "Back", "Left", "Right", "Top", "Bottom"]
                            itemIcons: ["cube", "view_front", "view_back", "view_left", "view_right", "view_top", "view_bottom"]
                            currentIndex: 0
                            onActivated: (idx) => viewer.setCameraPreset(idx)
                        }

                        StudioButton {
                            text: "Fit"
                            iconName: "fit"
                            pill: true
                            implicitHeight: 26
                            tip: "Fit model in viewport (F)"
                            onClicked: viewer.fitModel(viewport.width, viewport.height)
                        }
                        StudioButton {
                            text: "Reset"
                            iconName: "reset"
                            pill: true
                            implicitHeight: 26
                            tip: "Reset camera (R)"
                            onClicked: viewer.resetCamera()
                        }

                        StudioButton {
                            id: spinBtn
                            text: "Spin"
                            iconName: "turntable"
                            pill: true
                            implicitHeight: 26
                            checked: viewer.turntableEnabled || spinPopup.visible
                            tip: "Turntable auto-rotate (pauses while dragging)"
                            onClicked: spinPopup.visible ? spinPopup.close() : spinPopup.open()
                        }

                        StudioButton {
                            id: lightBtn
                            text: "Light"
                            iconName: "sun"
                            pill: true
                            implicitHeight: 26
                            checked: lightingPopup.visible || viewer.hasEnvironment
                            tip: "Lighting rig, exposure, ground shadow & HDR environment"
                            onClicked: lightingPopup.visible ? lightingPopup.close() : lightingPopup.open()
                        }

                        Rectangle { width: 1; height: 18; color: Theme.border; Layout.leftMargin: 2; Layout.rightMargin: 2 }

                        StudioButton {
                            text: "Grid"
                            iconName: "grid"
                            pill: true
                            implicitHeight: 26
                            checked: viewer.showGrid
                            tip: "Toggle ground grid (G)"
                            onClicked: viewer.showGrid = !viewer.showGrid
                        }
                        StudioButton {
                            text: "Axes"
                            iconName: "axes"
                            pill: true
                            implicitHeight: 26
                            checked: viewer.showAxes
                            tip: "Toggle XYZ axes"
                            onClicked: viewer.showAxes = !viewer.showAxes
                        }

                        StudioButton {
                            id: partsBtn
                            text: "Parts"
                            iconName: "parts"
                            pill: true
                            implicitHeight: 26
                            enabled: viewer.hasModel && viewer.nodeVisibility.length > 0
                            checked: partsPopup.visible
                            tip: "Show / hide individual scene parts (view-only)"
                            onClicked: partsPopup.visible ? partsPopup.close() : partsPopup.open()
                        }

                        StudioComboBox {
                            implicitWidth: 104
                            implicitHeight: 26
                            iconName: "background"
                            model: ["Dark Studio", "Slate", "Midnight", "Light Studio"]
                            itemIcons: ["moon", "swatch", "stars", "sun"]
                            currentIndex: viewer.backgroundPreset
                            onActivated: (idx) => viewer.backgroundPreset = idx
                        }

                        StudioButton {
                            id: captureBtn
                            iconName: "snapshot"
                            pill: true
                            implicitWidth: 30
                            implicitHeight: 26
                            horizontalPadding: 0
                            checked: capturePopup.visible
                            tip: "Capture viewport screenshot (PNG / clipboard)"
                            onClicked: capturePopup.visible ? capturePopup.close() : capturePopup.open()
                        }
                        }
                    }
                }

                // Turntable popover
                Popup {
                    id: spinPopup
                    parent: spinBtn
                    x: 0
                    y: spinBtn.height + 10
                    width: 224
                    padding: 12

                    background: FloatingPanel {
                        color: Theme.surface
                        border.color: Theme.borderStrong
                    }

                    contentItem: ColumnLayout {
                        spacing: 8
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "TURNTABLE"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeMicro
                                font.weight: Font.Bold
                                font.letterSpacing: 1.1
                                Layout.fillWidth: true
                            }
                            StudioButton {
                                text: viewer.turntableEnabled ? "On" : "Off"
                                pill: true
                                implicitHeight: 22
                                horizontalPadding: 10
                                checked: viewer.turntableEnabled
                                variant: viewer.turntableEnabled ? "accent" : "surface"
                                onClicked: viewer.turntableEnabled = !viewer.turntableEnabled
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "Speed"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeSmall
                                Layout.fillWidth: true
                            }
                            Text {
                                text: Math.round(viewer.turntableSpeed) + "°/s"
                                color: Theme.text
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeSmall
                            }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            from: 5
                            to: 120
                            value: viewer.turntableSpeed
                            onMoved: viewer.turntableSpeed = value
                        }
                    }
                }

                // Lighting & HDR Environment popover
                Popup {
                    id: lightingPopup
                    parent: lightBtn
                    x: 0
                    y: lightBtn.height + 10
                    width: 280
                    padding: 12

                    background: FloatingPanel {
                        color: Theme.surface
                        border.color: Theme.borderStrong
                    }

                    contentItem: ColumnLayout {
                        spacing: 8

                        Text {
                            text: "LIGHTING RIG"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.sizeMicro
                            font.weight: Font.Bold
                            font.letterSpacing: 1.1
                        }

                        StudioComboBox {
                            Layout.fillWidth: true
                            implicitHeight: 26
                            iconName: "sun"
                            model: ["Neutral Studio", "Dramatic Rim", "Hard Key"]
                            currentIndex: viewer.lightingPreset
                            onActivated: (idx) => viewer.lightingPreset = idx
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Exposure"; color: Theme.textMuted; font.pixelSize: Theme.sizeSmall; Layout.fillWidth: true }
                            Text {
                                text: (viewer.exposure >= 0 ? "+" : "") + viewer.exposure.toFixed(2) + " EV"
                                color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.sizeSmall
                            }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            from: -2.5; to: 2.5; value: viewer.exposure
                            onMoved: viewer.exposure = value
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Key Azimuth"; color: Theme.textMuted; font.pixelSize: Theme.sizeSmall; Layout.fillWidth: true }
                            Text { text: Math.round(viewer.lightAzimuth) + "°"; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.sizeSmall }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            from: -180; to: 180; value: viewer.lightAzimuth
                            onMoved: viewer.lightAzimuth = value
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Key Elevation"; color: Theme.textMuted; font.pixelSize: Theme.sizeSmall; Layout.fillWidth: true }
                            Text { text: Math.round(viewer.lightElevation) + "°"; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.sizeSmall }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            from: 5; to: 85; value: viewer.lightElevation
                            onMoved: viewer.lightElevation = value
                        }

                        StudioButton {
                            Layout.fillWidth: true
                            text: viewer.showGroundShadow ? "Ground Shadow: On" : "Ground Shadow: Off"
                            variant: viewer.showGroundShadow ? "surface" : "ghost"
                            checked: viewer.showGroundShadow
                            pill: true
                            implicitHeight: 26
                            onClicked: viewer.showGroundShadow = !viewer.showGroundShadow
                        }

                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border; Layout.topMargin: 2; Layout.bottomMargin: 2 }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "HDR ENVIRONMENT"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeMicro
                                font.weight: Font.Bold
                                font.letterSpacing: 1.1
                                Layout.fillWidth: true
                            }
                            Text {
                                text: viewer.environmentName
                                color: viewer.hasEnvironment ? Theme.accentText : Theme.textDim
                                font.family: Theme.fontMono
                                font.pixelSize: 9
                                elide: Text.ElideMiddle
                                Layout.maximumWidth: 120
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            StudioButton {
                                Layout.fillWidth: true
                                text: "Load .hdr…"
                                iconName: "open"
                                variant: "surface"
                                pill: true
                                implicitHeight: 26
                                onClicked: {
                                    lightingPopup.close()
                                    openHdrDialog.open()
                                }
                            }
                            StudioButton {
                                text: "Clear"
                                variant: "ghost"
                                pill: true
                                implicitHeight: 26
                                enabled: viewer.hasEnvironment
                                onClicked: viewer.clearEnvironmentHdr()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Intensity"; color: Theme.textMuted; font.pixelSize: Theme.sizeSmall; Layout.fillWidth: true }
                            Text { text: viewer.envIntensity.toFixed(2) + "×"; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.sizeSmall }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            enabled: viewer.hasEnvironment
                            from: 0.0; to: 3.0; value: viewer.envIntensity
                            onMoved: viewer.envIntensity = value
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Rotation"; color: Theme.textMuted; font.pixelSize: Theme.sizeSmall; Layout.fillWidth: true }
                            Text { text: Math.round(viewer.envRotation) + "°"; color: Theme.text; font.family: Theme.fontMono; font.pixelSize: Theme.sizeSmall }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            enabled: viewer.hasEnvironment
                            from: 0; to: 360; value: viewer.envRotation
                            onMoved: viewer.envRotation = value
                        }

                        StudioButton {
                            Layout.fillWidth: true
                            text: viewer.showSkybox ? "Skybox Backdrop: On" : "Skybox Backdrop: Off"
                            variant: viewer.showSkybox ? "surface" : "ghost"
                            checked: viewer.showSkybox
                            enabled: viewer.hasEnvironment
                            pill: true
                            implicitHeight: 26
                            onClicked: viewer.showSkybox = !viewer.showSkybox
                        }
                    }
                }

                // Screenshot capture popover
                Popup {
                    id: capturePopup
                    parent: captureBtn
                    x: captureBtn.width - width
                    y: captureBtn.height + 10
                    width: 224
                    padding: 12

                    background: FloatingPanel {
                        color: Theme.surface
                        border.color: Theme.borderStrong
                    }

                    contentItem: ColumnLayout {
                        spacing: 8
                        Text {
                            text: "CAPTURE VIEWPORT"
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.sizeMicro
                            font.weight: Font.Bold
                            font.letterSpacing: 1.1
                        }
                        StudioButton {
                            Layout.fillWidth: true
                            text: window.captureTransparentBg ? "Transparent BG: On" : "Transparent BG: Off"
                            variant: window.captureTransparentBg ? "surface" : "ghost"
                            checked: window.captureTransparentBg
                            pill: true
                            implicitHeight: 26
                            onClicked: window.captureTransparentBg = !window.captureTransparentBg
                        }
                        StudioButton {
                            Layout.fillWidth: true
                            text: "Save PNG…"
                            iconName: "snapshot"
                            variant: "accent"
                            pill: true
                            implicitHeight: 28
                            onClicked: {
                                capturePopup.close()
                                saveScreenshotDialog.open()
                            }
                        }
                        StudioButton {
                            Layout.fillWidth: true
                            text: "Copy to Clipboard"
                            iconName: "copy"
                            variant: "surface"
                            pill: true
                            implicitHeight: 28
                            onClicked: {
                                capturePopup.close()
                                viewer.copyScreenshotToClipboard(window.captureTransparentBg)
                            }
                        }
                    }
                }

                // Interactive corner Orientation Gizmo
                OrientationGizmo {
                    anchors.top: parent.top
                    anchors.right: viewer.inspectorOpen ? inspector.left : parent.right
                    anchors.margins: Theme.edgeMargin
                    yawDeg: viewer.cameraYaw
                    pitchDeg: viewer.cameraPitch
                    onPresetClicked: (presetIdx) => viewer.setCameraPreset(presetIdx)
                }

                // Parts visibility popover
                Popup {
                    id: partsPopup
                    parent: partsBtn
                    x: 0
                    y: partsBtn.height + 10
                    width: 284
                    height: Math.min(400, partsColumn.implicitHeight + 20)
                    padding: 10

                    background: FloatingPanel {
                        color: Theme.surface
                        border.color: Theme.borderStrong
                    }

                    contentItem: ColumnLayout {
                        id: partsColumn
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "SCENE PARTS"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeMicro
                                font.weight: Font.Bold
                                font.letterSpacing: 1.1
                                Layout.fillWidth: true
                            }
                            StudioButton {
                                text: "Show All"
                                variant: "surface"
                                pill: true
                                implicitHeight: 22
                                horizontalPadding: 10
                                onClicked: viewer.showAllNodes()
                            }
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, 320)
                            clip: true
                            model: viewer.nodeVisibility
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded; width: 4 }
                            delegate: Item {
                                required property var modelData
                                width: ListView.view.width
                                height: 30
                                RowLayout {
                                    anchors.fill: parent
                                    spacing: 6
                                    Text {
                                        text: modelData.name
                                        color: modelData.hidden ? Theme.textDim : Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.sizeSmall
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    StudioButton {
                                        text: modelData.hidden ? "Show" : "Hide"
                                        iconName: modelData.hidden ? "eye" : "eye_off"
                                        variant: modelData.hidden ? "surface" : "ghost"
                                        pill: true
                                        implicitHeight: 22
                                        horizontalPadding: 10
                                        onClicked: viewer.setNodeHidden(modelData.index, !modelData.hidden)
                                    }
                                }
                            }
                        }
                    }
                }

                // Left edge-gesture drawer: model facts from ViewerController.
                // Drag the left edge strip inward to open, the drawer's own edge to close.
                EdgeDrawer {
                    id: infoDrawer
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.topMargin: 64
                    anchors.bottomMargin: Theme.edgeMargin
                    drawerWidth: 260

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: Theme.spacingLg
                        spacing: Theme.spacingSm

                        // Inline row: muted label, mono value.
                        component InfoRow: RowLayout {
                            property string label: ""
                            property string value: ""
                            Layout.fillWidth: true
                            spacing: Theme.spacingSm
                            Text {
                                text: parent.label
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeSmall
                                Layout.preferredWidth: 84
                            }
                            Text {
                                text: parent.value
                                color: Theme.text
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeSmall
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "MODEL"
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeMicro
                                font.weight: Font.Bold
                                font.letterSpacing: 1.2
                                Layout.fillWidth: true
                            }
                            SpringButton {
                                text: "Hide"
                                fontSize: Theme.sizeSmall
                                implicitHeight: 26
                                onClicked: infoDrawer.open = false
                            }
                        }

                        InfoRow { label: "Name"; value: viewer.hasModel ? viewer.modelName : "No model loaded" }
                        InfoRow { label: "Format"; value: viewer.formatLabel }
                        InfoRow { label: "File size"; value: viewer.fileSizeFormatted }
                        InfoRow { label: "Vertices"; value: String(viewer.vertexCount) }
                        InfoRow { label: "Triangles"; value: String(viewer.triangleCount) }
                        InfoRow { label: "Meshes"; value: String(viewer.meshCount) }
                        InfoRow { label: "Materials"; value: String(viewer.materialCount) }
                        InfoRow { label: "Textures"; value: String(viewer.textureCount) }
                        InfoRow { label: "Dimensions"; value: viewer.dimensionsText }
                        InfoRow { label: "Animations"; value: String(viewer.animationNames.length) }

                        Item { Layout.fillHeight: true }
                    }
                }

                // Left edge strip: drag inward to open the info drawer.
                EdgeHandle {
                    side: "left"
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.topMargin: 64
                    anchors.bottom: parent.bottom
                    onDragStarted: infoDrawer.beginDrag()
                    onDragged: (d) => infoDrawer.dragBy(d)
                    onDragFinished: infoDrawer.endDrag()
                }

                // Floating Right Inspector Drawer
                InspectorDrawer {
                    id: inspector
                    anchors.top: parent.top
                    anchors.bottom: animDock.visible ? animDock.top : parent.bottom
                    anchors.right: parent.right
                    anchors.topMargin: Theme.edgeMargin
                    anchors.rightMargin: Theme.edgeMargin
                    anchors.bottomMargin: Theme.edgeMargin
                    open: viewer.inspectorOpen
                }

                // Floating Bottom Animation Dock
                AnimationDock {
                    id: animDock
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottomMargin: Theme.edgeMargin
                    width: Math.min(900, viewportHost.width - (viewer.inspectorOpen ? Theme.inspectorWidth + 44 : 24))
                    visible: viewer.hasModel
                }

                // Subtle bottom-left status + core badge
                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: Theme.edgeMargin
                    radius: Theme.radiusPill
                    color: Theme.hintBg
                    border.color: Theme.border
                    border.width: 1
                    height: 26
                    width: statusChipRow.implicitWidth + 18

                    RowLayout {
                        id: statusChipRow
                        anchors.centerIn: parent
                        spacing: 8

                        Rectangle {
                            width: 6
                            height: 6
                            radius: 3
                            color: viewer.isLoading ? Theme.warn : (viewer.errorMessage.length > 0 ? Theme.danger : Theme.success)
                        }
                        Text {
                            text: viewer.hasModel
                                ? "LMB Orbit • RMB Pan • Scroll Zoom • F Fit"
                                : viewer.statusMessage
                            color: Theme.textMuted
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.sizeMicro
                            elide: Text.ElideRight
                            Layout.maximumWidth: 260
                        }
                        Rectangle { width: 1; height: 12; color: Theme.border }
                        Text {
                            text: "v" + viewer.coreVersion
                            color: Theme.textDim
                            font.family: Theme.fontMono
                            font.pixelSize: 9
                        }
                    }
                }

                // Empty State Overlay
                EmptyStateOverlay {
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: viewer.inspectorOpen ? -Theme.inspectorWidth / 2 : 0
                    visible: !viewer.hasModel && !viewer.isLoading && viewer.errorMessage.length === 0
                    dragActive: window.dragHovering
                    onOpenRequested: openDialog.open()
                }

                // Loading Overlay
                FloatingPanel {
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: viewer.inspectorOpen ? -Theme.inspectorWidth / 2 : 0
                    width: 260
                    height: 92
                    color: Theme.surface
                    border.color: Theme.accent
                    visible: viewer.isLoading

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10
                        BusyIndicator {
                            Layout.alignment: Qt.AlignHCenter
                            running: viewer.isLoading
                            implicitWidth: 28
                            implicitHeight: 28
                        }
                        Text {
                            text: viewer.statusMessage
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.sizeBody
                        }
                    }
                }

                // Dismissible Error Toast
                ToastBanner {
                    anchors.top: hudBar.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.horizontalCenterOffset: viewer.inspectorOpen ? -Theme.inspectorWidth / 2 : 0
                    anchors.topMargin: 12
                    width: Math.min(parent.width - 64, 540)
                    message: viewer.errorMessage
                    onDismissed: viewer.clearError()
                }
            }
        }

        // 8-direction invisible resize handles for frameless window
        Item {
            visible: window.visibility !== Window.Maximized
            anchors.fill: parent
            readonly property int e: 5

            MouseArea { anchors { top: parent.top; left: parent.left; right: parent.right } height: parent.e; cursorShape: Qt.SizeVerCursor; onPressed: window.startSystemResize(Qt.TopEdge) }
            MouseArea { anchors { bottom: parent.bottom; left: parent.left; right: parent.right } height: parent.e; cursorShape: Qt.SizeVerCursor; onPressed: window.startSystemResize(Qt.BottomEdge) }
            MouseArea { anchors { left: parent.left; top: parent.top; bottom: parent.bottom } width: parent.e; cursorShape: Qt.SizeHorCursor; onPressed: window.startSystemResize(Qt.LeftEdge) }
            MouseArea { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: parent.e; cursorShape: Qt.SizeHorCursor; onPressed: window.startSystemResize(Qt.RightEdge) }

            MouseArea { anchors { top: parent.top; left: parent.left } width: parent.e + 4; height: parent.e + 4; cursorShape: Qt.SizeFDiagCursor; onPressed: window.startSystemResize(Qt.TopEdge | Qt.LeftEdge) }
            MouseArea { anchors { top: parent.top; right: parent.right } width: parent.e + 4; height: parent.e + 4; cursorShape: Qt.SizeBDiagCursor; onPressed: window.startSystemResize(Qt.TopEdge | Qt.RightEdge) }
            MouseArea { anchors { bottom: parent.bottom; left: parent.left } width: parent.e + 4; height: parent.e + 4; cursorShape: Qt.SizeBDiagCursor; onPressed: window.startSystemResize(Qt.BottomEdge | Qt.LeftEdge) }
            MouseArea { anchors { bottom: parent.bottom; right: parent.right } width: parent.e + 4; height: parent.e + 4; cursorShape: Qt.SizeFDiagCursor; onPressed: window.startSystemResize(Qt.BottomEdge | Qt.RightEdge) }
        }
    }
}
