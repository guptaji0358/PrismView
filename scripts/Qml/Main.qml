import QtQuick
import QtQuick.Dialogs
import PrismView 1.0
import "components"

// Obsidian monolith shell: full-bleed viewport, bento islands, edge drawers.
Window {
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
    // Which inline sheet is open: "" | "spin" | "light" | "capture" | "parts" | "settings" | "recent" | "help"
    property string sheet: ""

    Component.onCompleted: {
        Theme.activeThemeId = viewer.activeTheme
        Theme.fontScale = viewer.fontScale
    }
    Connections {
        target: viewer
        function onUiSettingsChanged() {
            if (Theme.activeThemeId !== viewer.activeTheme)
                Theme.activeThemeId = viewer.activeTheme
            if (Theme.fontScale !== viewer.fontScale)
                Theme.fontScale = viewer.fontScale
        }
    }

    // Title bar buttons; an entry with keys is also a keyboard shortcut and a help row.
    // side "end" puts the button next to the window keys.
    readonly property var actions: [
        { id: "open",       group: "file",   icon: "open",          keys: "Ctrl+O",       label: "Open model" },
        { id: "recent",     group: "file",   icon: "recent",        keys: "Ctrl+R",       label: "Recent files" },
        { id: "reload",     group: "file",   icon: "rotate",        keys: "F5",           label: "Reload model" },
        { id: "close",      group: "file",   icon: "close_model",   keys: "Ctrl+W",       label: "Close model" },
        { id: "previous",   group: "browse", icon: "chevron_left",  keys: "Left",         label: "Previous model in folder" },
        { id: "next",       group: "browse", icon: "chevron_right", keys: "Right",        label: "Next model in folder" },
        { id: "reveal",     group: "browse", icon: "reveal",        keys: "Ctrl+E",       label: "Show in Explorer" },
        { id: "copypath",   group: "browse", icon: "link",          keys: "Ctrl+Shift+C", label: "Copy file path" },
        { id: "savepng",    group: "capture",  icon: "save",          keys: "Ctrl+S",       label: "Save screenshot" },
        { id: "copyimage",  group: "capture",  icon: "copy",          keys: "Ctrl+C",       label: "Copy view to clipboard" },
        { id: "fullscreen", group: "view",   icon: "fullscreen",    keys: "F11",          label: "Full screen" },
        { id: "inspector",  group: "view",   icon: "inspector",     keys: "I",            label: "Inspector" },
        { id: "help",       group: "view",   icon: "help",          keys: "F1",           label: "Keyboard shortcuts" },
        { id: "fit",        group: "scene",  side: "end", icon: "fit",      keys: "F",            label: "Fit model in view" },
        { id: "reset",      group: "scene",  side: "end", icon: "reset",    keys: "R",            label: "Reset camera" },
        { id: "wire",       group: "scene",  side: "end", icon: "wireframe", keys: "",            label: "Wireframe overlay" },
        { id: "ortho",      group: "scene",  side: "end", icon: "persp",    keys: "",             label: "Perspective / orthographic" },
        { id: "grid",       group: "scene",  side: "end", icon: "grid",     keys: "G",            label: "Ground grid" },
        { id: "axes",       group: "scene",  side: "end", icon: "axes",     keys: "",             label: "XYZ axes" },
        { id: "measure",    group: "scene",  side: "end", icon: "size",     keys: "M",            label: "Measure distance" },
        { id: "convert",    group: "app",    side: "end", icon: "convert",  keys: "Ctrl+Shift+E", label: "Convert model format" },
        { id: "settings",   group: "app",    side: "end", icon: "settings", keys: "",             label: "Settings: text size" }
    ]
    function helpRows(group) {
        return actions.filter((a) => a.group === group && a.keys).map((a) => [a.keys, a.label])
    }
    readonly property bool fullScreen: visibility === Window.FullScreen
    property int windowedVisibility: Window.Windowed

    function actionEnabled(id) {
        switch (id) {
        case "reload": case "previous": case "next": case "reveal": case "copypath":
            return viewer.hasModelFile
        case "close": return viewer.hasModel || viewer.isLoading
        case "savepng": case "copyimage": case "measure": return viewer.hasModel
        case "wire": return viewer.shadingMode !== 2
        }
        return true
    }
    function actionChecked(id) {
        switch (id) {
        case "recent": return sheet === "recent"
        case "help": return sheet === "help"
        case "inspector": return viewer.inspectorOpen
        case "fullscreen": return fullScreen
        case "wire": return viewer.wireframeOverlay
        case "measure": return viewer.measureActive
        case "ortho": return viewer.orthographic
        case "grid": return viewer.showGrid
        case "axes": return viewer.showAxes
        case "settings": return sheet === "settings"
        }
        return false
    }
    function actionIcon(action) {
        if (action.id === "fullscreen" && fullScreen) return "exit_fullscreen"
        if (action.id === "ortho" && viewer.orthographic) return "ortho"
        return action.icon
    }
    function toggleFullScreen() {
        if (fullScreen) {
            visibility = windowedVisibility
        } else {
            windowedVisibility = visibility
            visibility = Window.FullScreen
        }
    }
    function runAction(id) {
        if (!actionEnabled(id)) return
        switch (id) {
        case "open": sheet = ""; openDialog.open(); break
        case "recent": sheet = sheet === "recent" ? "" : "recent"; break
        case "reload": viewer.reloadModel(); break
        case "close": viewer.closeModel(); break
        case "previous": viewer.openSibling(-1); break
        case "next": viewer.openSibling(1); break
        case "reveal": viewer.showInFileManager(); break
        case "copypath": viewer.copyModelPath(); titleBar.confirm(id); break
        case "savepng": sheet = ""; saveScreenshotDialog.open(); break
        case "copyimage": viewer.copyScreenshotToClipboard(captureTransparentBg); titleBar.confirm(id); break
        case "fullscreen": toggleFullScreen(); break
        case "inspector": viewer.inspectorOpen = !viewer.inspectorOpen; break
        case "help": sheet = sheet === "help" ? "" : "help"; break
        case "fit": viewer.fitModel(viewport.width, viewport.height); break
        case "reset": viewer.resetCamera(); break
        case "wire": viewer.wireframeOverlay = !viewer.wireframeOverlay; break
        case "ortho": viewer.orthographic = !viewer.orthographic; break
        case "grid": viewer.showGrid = !viewer.showGrid; break
        case "axes": viewer.showAxes = !viewer.showAxes; break
        case "measure": viewer.measureActive = !viewer.measureActive; break
        case "convert": converterWindow.show(); break
        case "settings": sheet = sheet === "settings" ? "" : "settings"; break
        }
    }

    Instantiator {
        model: window.actions.filter((a) => a.keys)
        delegate: Shortcut {
            required property var modelData
            sequence: modelData.keys
            onActivated: window.runAction(modelData.id)
        }
    }
    Shortcut { sequence: "Space"; onActivated: viewer.togglePlayPause() }
    Shortcut { sequence: "0"; onActivated: viewer.setCameraPreset(0) }
    Shortcut { sequence: "1"; onActivated: viewer.setCameraPreset(1) }
    Shortcut { sequence: "2"; onActivated: viewer.setCameraPreset(2) }
    Shortcut { sequence: "3"; onActivated: viewer.setCameraPreset(3) }
    Shortcut { sequence: "4"; onActivated: viewer.setCameraPreset(4) }
    Shortcut { sequence: "5"; onActivated: viewer.setCameraPreset(5) }
    Shortcut { sequence: "6"; onActivated: viewer.setCameraPreset(6) }
    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (window.sheet !== "") window.sheet = ""
            else if (viewer.measureActive) viewer.measureActive = false
            else if (window.fullScreen) window.toggleFullScreen()
        }
    }

    ConverterWindow {
        id: converterWindow
        transientParent: window
    }

    FileDialog {
        id: openDialog
        title: "Open 3D Model"
        nameFilters: [
            "Supported 3D Models (*.glb *.gltf *.fbx *.obj *.stl *.ply)",
            "glTF 2.0 (*.glb *.gltf)",
            "Autodesk FBX (*.fbx)",
            "Wavefront OBJ (*.obj)",
            "STL Mesh (*.stl)",
            "PLY Mesh (*.ply)",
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

    Rectangle {
        id: shell
        anchors.fill: parent
        color: Theme.bg
        border.color: window.active ? Theme.borderStrong : Theme.border
        border.width: window.visibility === Window.Maximized ? 0 : 1

        CustomTitleBar {
            id: titleBar
            z: 10
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            targetWindow: window
            actions: window.actions
            actionHost: window
            onActionTriggered: (actionId) => window.runAction(actionId)
        }

        Item {
            id: viewportHost
            anchors.top: titleBar.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            clip: true

            ViewportItem {
                id: viewport
                anchors.fill: parent
                controller: viewer
            }

            // Orbit / pan / zoom on the viewport.
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                property real lastX: 0
                property real lastY: 0
                property bool dragging: false
                // A press that barely moves is a click; anything further is a camera drag.
                property real pressX: 0
                property real pressY: 0
                property bool moved: false
                cursorShape: viewer.measureActive ? Qt.CrossCursor : Qt.ArrowCursor

                onPressed: (mouse) => {
                    pressX = mouse.x
                    pressY = mouse.y
                    moved = false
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
                    if (Math.abs(mouse.x - pressX) + Math.abs(mouse.y - pressY) > 4) moved = true
                    const dx = mouse.x - lastX
                    const dy = mouse.y - lastY
                    lastX = mouse.x
                    lastY = mouse.y
                    const isPan = (mouse.buttons & Qt.MiddleButton)
                               || (mouse.buttons & Qt.RightButton)
                               || ((mouse.buttons & Qt.LeftButton) && (mouse.modifiers & Qt.ShiftModifier))
                    if (isPan)
                        viewer.pan(dx, dy, height)
                    else if (mouse.buttons & Qt.LeftButton)
                        viewer.orbit(dx, dy)
                }
                onWheel: (wheel) => viewer.zoom(wheel.angleDelta.y / 120.0)
                onClicked: (mouse) => {
                    window.sheet = ""
                    if (!moved && mouse.button === Qt.LeftButton)
                        viewer.pickMeasurePoint(mouse.x, mouse.y, width, height)
                }
            }

            MeasureOverlay {
                anchors.fill: parent
            }

            DropArea {
                anchors.fill: parent
                onEntered: (drag) => {
                    if (drag.hasUrls) {
                        window.dragHovering = true
                        drag.accept()
                    }
                }
                onExited: window.dragHovering = false
                onDropped: (drop) => {
                    window.dragHovering = false
                    if (drop.hasUrls && drop.urls.length > 0)
                        viewer.openModel(drop.urls[0].toString())
                }
            }

            // Drop target outline: a neon hairline frame.
            Rectangle {
                anchors.fill: parent
                anchors.margins: 6
                color: "transparent"
                border.color: Theme.accent
                border.width: 2
                visible: window.dragHovering && viewer.hasModel
                opacity: 0.85
            }

            // Bento toolbar: two islands top-left (controls with a menu or sheet).
            // Flow wraps the two islands onto a second line when the
            // viewport is too narrow (or the inspector covers the right side),
            // so larger text sizes never push controls off-screen.
            Flow {
                id: hud
                x: Theme.edgeMargin
                y: Theme.edgeMargin
                spacing: 8
                width: Math.max(160, Math.min(hudA.width + hudB.width + spacing,
                        viewportHost.width - Theme.edgeMargin * 2
                        - (viewer.inspectorOpen ? Theme.inspectorWidth + Theme.edgeMargin : 0)))

                FloatingPanel {
                    id: hudA
                    width: viewRow.implicitWidth + 16
                    height: Math.max(34, viewRow.implicitHeight + 12)
                    radius: Theme.radiusControl + 4
                    Row {
                        id: viewRow
                        anchors.centerIn: parent
                        spacing: 4
                        StudioComboBox {
                            // Wide enough for "MATERIAL PBR" without eliding.
                            implicitWidth: Math.round(150 * Theme.fontScale)
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            iconName: "shading"
                            model: ["Material PBR", "Solid Clay", "Wireframe"]
                            itemIcons: ["shading", "cube", "wireframe"]
                            currentIndex: viewer.shadingMode
                            onActivated: (idx) => viewer.shadingMode = idx
                        }
                        StudioComboBox {
                            implicitWidth: Math.round(88 * Theme.fontScale)
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            iconName: "camera"
                            model: ["Iso", "Front", "Back", "Left", "Right", "Top", "Bottom"]
                            itemIcons: ["cube", "view_front", "view_back", "view_left", "view_right", "view_top", "view_bottom"]
                            currentIndex: 0
                            onActivated: (idx) => { currentIndex = idx; viewer.setCameraPreset(idx) }
                        }
                    }
                }

                FloatingPanel {
                    id: hudB
                    width: toolRow.implicitWidth + 16
                    height: Math.max(34, toolRow.implicitHeight + 12)
                    radius: Theme.radiusControl + 4
                    Row {
                        id: toolRow
                        anchors.centerIn: parent
                        spacing: 4
                        StudioButton {
                            text: "Spin"
                            iconName: "turntable"
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            checked: viewer.turntableEnabled || window.sheet === "spin"
                            tip: "Turntable auto-rotate (pauses while dragging)"
                            onClicked: window.sheet = window.sheet === "spin" ? "" : "spin"
                        }
                        StudioButton {
                            text: "Light"
                            iconName: "sun"
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            checked: window.sheet === "light" || viewer.hasEnvironment
                            tip: "Lighting rig, exposure, ground shadow & HDR environment"
                            onClicked: window.sheet = window.sheet === "light" ? "" : "light"
                        }
                        StudioButton {
                            text: "Parts"
                            iconName: "parts"
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            enabled: viewer.hasModel && viewer.nodeVisibility.length > 0
                            checked: window.sheet === "parts"
                            tip: "Show / hide individual scene parts (view-only)"
                            onClicked: window.sheet = window.sheet === "parts" ? "" : "parts"
                        }
                        StudioButton {
                            text: "Section"
                            iconName: "clip"
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            enabled: viewer.hasModel
                            checked: viewer.sectionAxis !== 0 || window.sheet === "section"
                            tip: "Cut the view open to look inside (view-only)"
                            onClicked: window.sheet = window.sheet === "section" ? "" : "section"
                        }
                        StudioComboBox {
                            // Wide enough for "LIGHT STUDIO" without eliding.
                            implicitWidth: Math.round(140 * Theme.fontScale)
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            iconName: "background"
                            model: ["Dark Studio", "Slate", "Midnight", "Light Studio"]
                            itemIcons: ["moon", "swatch", "stars", "sun"]
                            currentIndex: viewer.backgroundPreset
                            onActivated: (idx) => viewer.backgroundPreset = idx
                        }
                        StudioButton {
                            iconName: "snapshot"
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            checked: window.sheet === "capture"
                            tip: "Capture viewport screenshot (PNG / clipboard)"
                            onClicked: window.sheet = window.sheet === "capture" ? "" : "capture"
                        }
                    }
                }
            }

                // Left edge-gesture drawer: model facts (ViewerController), restored from master.
                EdgeDrawer {
                    id: infoDrawer
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.topMargin: Theme.titleBarHeight + Theme.edgeMargin
                    anchors.bottomMargin: Theme.edgeMargin
                    drawerWidth: Math.round(260 * Theme.fontScale)

                    Column {
                        anchors.fill: parent
                        anchors.margins: Theme.spacingLg
                        spacing: 10

                        Text {
                            text: "MODEL FACTS"
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.sizeMicro
                            font.letterSpacing: 1.4
                        }
                        Repeater {
                            model: [
                                ["Name", viewer.hasModel ? viewer.modelName : "No model loaded"],
                                ["Format", viewer.formatLabel],
                                ["File size", viewer.fileSizeFormatted],
                                ["Vertices", String(viewer.vertexCount)],
                                ["Triangles", String(viewer.triangleCount)],
                                ["Meshes", String(viewer.meshCount)],
                                ["Materials", String(viewer.materialCount)],
                                ["Textures", String(viewer.textureCount)],
                                ["Dimensions", viewer.dimensionsText],
                                ["Animations", String(viewer.animationNames.length)]
                            ]
                            delegate: Row {
                                required property var modelData
                                width: parent ? parent.width : 0
                                spacing: 8
                                Text {
                                    width: Math.round(84 * Theme.fontScale)
                                    text: modelData[0].toUpperCase()
                                    color: Theme.textMuted
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.sizeMicro
                                    font.letterSpacing: 0.8
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    width: parent.width - Math.round(84 * Theme.fontScale) - 8
                                    text: modelData[1]
                                    color: Theme.text
                                    wrapMode: Text.WrapAnywhere
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.sizeSmall
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }

                EdgeHandle {
                    side: "left"
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.topMargin: Theme.titleBarHeight + Theme.edgeMargin
                    anchors.bottom: parent.bottom
                    onDragStarted: infoDrawer.beginDrag()
                    onDragged: (d) => infoDrawer.dragBy(d)
                    onDragFinished: infoDrawer.endDrag()
                }

                InspectorDrawer {
                    id: inspector
                    topInset: hud.height + Theme.edgeMargin * 2
                    bottomInset: animDock.visible ? animDock.height + Theme.edgeMargin * 2 : Theme.edgeMargin
                    open: viewer.inspectorOpen
                }

                OrientationGizmo {
                    anchors.bottom: parent.bottom
                    anchors.right: parent.right
                    anchors.bottomMargin: animDock.visible ? animDock.height + Theme.edgeMargin * 2 : Theme.edgeMargin
                    anchors.rightMargin: viewer.inspectorOpen ? Theme.inspectorWidth + Theme.edgeMargin * 2 : Theme.edgeMargin
                    yawDeg: viewer.cameraYaw
                    pitchDeg: viewer.cameraPitch
                    onPresetClicked: (presetIdx) => viewer.setCameraPreset(presetIdx)
                }

                AnimationDock {
                    id: animDock
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottomMargin: Theme.edgeMargin
                    width: Math.min(900, viewportHost.width - (viewer.inspectorOpen ? Theme.inspectorWidth + 44 : 24))
                    visible: viewer.hasModel
                }

                EmptyStateOverlay {
                    x: (viewportHost.width - width) / 2
                    y: Math.max(hud.height + 24, (viewportHost.height - height) / 2)
                    visible: !viewer.hasModel && !viewer.isLoading && viewer.errorMessage.length === 0
                    dragActive: window.dragHovering
                    onOpenRequested: openDialog.open()
                }

                ToastBanner {
                    anchors.top: hud.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.topMargin: 12
                    width: Math.min(parent.width - 64, 540)
                    message: viewer.errorMessage
                    onDismissed: viewer.clearError()
                }

                RecentPanel {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.topMargin: 6
                    anchors.leftMargin: Theme.edgeMargin
                    maxHeight: Math.min(440, parent.height - 24)
                    visible: window.sheet === "recent"
                    files: viewer.recentFiles
                    onFileChosen: (path) => { window.sheet = ""; viewer.openModel(path) }
                    onClearRequested: viewer.clearRecentFiles()
                }

                ShortcutsPanel {
                    anchors.centerIn: parent
                    maxHeight: parent.height - 24
                    visible: window.sheet === "help"
                    columns: [
                        [
                            { title: "File", rows: window.helpRows("file") },
                            { title: "Browse", rows: window.helpRows("browse") },
                            { title: "Capture", rows: window.helpRows("capture") },
                            { title: "Tools", rows: window.helpRows("app") }
                        ],
                        [
                            { title: "View", rows: window.helpRows("view").concat([
                                ["Esc", "Close panel / full screen"]
                            ]) },
                            { title: "Camera & playback", rows: window.helpRows("scene").concat([
                                ["0 – 6", "Camera presets"],
                                ["Space", "Play / pause animation"]
                            ]) }
                        ]
                    ]
                }

                // Parts sheet: view-only node visibility.
                FloatingPanel {
                    anchors.top: hud.bottom
                    anchors.left: parent.left
                    anchors.topMargin: 8
                    anchors.leftMargin: Theme.edgeMargin + 40
                    width: Math.round(280 * Theme.fontScale)
                    height: Math.min(360, showAllButton.height + 6 + partsList.contentHeight + 24)
                    visible: window.sheet === "parts"

                    // Keeps the wheel from zooming the model once the list reaches its end.
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.NoButton
                        onWheel: (wheel) => wheel.accepted = true
                    }
                    StudioButton {
                        id: showAllButton
                        anchors { top: parent.top; left: parent.left; right: parent.right; margins: 12 }
                        text: "Show all"
                        iconName: "eye"
                        variant: "surface"
                        onClicked: viewer.showAllNodes()
                    }
                    // ListView only builds the rows in view, so large part counts stay instant.
                    ListView {
                        id: partsList
                        anchors {
                            top: showAllButton.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
                            topMargin: 6; leftMargin: 12; rightMargin: 12; bottomMargin: 12
                        }
                        clip: true
                        spacing: 6
                        boundsBehavior: Flickable.StopAtBounds
                        model: viewer.nodeVisibility
                        delegate: StudioButton {
                            required property var modelData
                            readonly property bool partHidden: viewer.hiddenRevision >= 0 && viewer.isPartHidden(modelData.index)
                            width: ListView.view.width
                            text: modelData.name
                            iconName: partHidden ? "eye_off" : "eye"
                            checked: !partHidden
                            onClicked: viewer.setNodeHidden(modelData.index, !partHidden)
                        }
                    }
                }

                // Light sheet: lighting preset, key direction, exposure, HDR.
                FloatingPanel {
                    anchors.top: hud.bottom
                    anchors.left: parent.left
                    anchors.topMargin: 8
                    anchors.leftMargin: Theme.edgeMargin + 80
                    width: Math.round(280 * Theme.fontScale)
                    height: lightCol.implicitHeight + 24
                    visible: window.sheet === "light"

                    Column {
                        id: lightCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 12
                        spacing: 8
                        StudioComboBox {
                            width: parent.width
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            iconName: "sun"
                            itemIcons: ["sun", "stars", "spot"]
                            model: ["Neutral Studio", "Dramatic Rim", "Hard Key"]
                            currentIndex: viewer.lightingPreset
                            onActivated: (idx) => viewer.lightingPreset = idx
                        }
                        Row {
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "exposure"; size: 12; color: Theme.textMuted }
                            Text { text: "EXPOSURE " + viewer.exposure.toFixed(2) + " EV"; color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.sizeMicro; anchors.verticalCenter: parent.verticalCenter }
                        }
                        StudioSlider { width: parent.width; from: -2.5; to: 2.5; value: viewer.exposure; onMoved: (v) => viewer.exposure = v }
                        Row {
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "azimuth"; size: 12; color: Theme.textMuted }
                            Text { text: "KEY AZIMUTH " + Math.round(viewer.lightAzimuth) + "°"; color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.sizeMicro; anchors.verticalCenter: parent.verticalCenter }
                        }
                        StudioSlider { width: parent.width; from: -180; to: 180; value: viewer.lightAzimuth; onMoved: (v) => viewer.lightAzimuth = v }
                        Row {
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "elevation"; size: 12; color: Theme.textMuted }
                            Text { text: "KEY ELEVATION " + Math.round(viewer.lightElevation) + "°"; color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.sizeMicro; anchors.verticalCenter: parent.verticalCenter }
                        }
                        StudioSlider { width: parent.width; from: 5; to: 85; value: viewer.lightElevation; onMoved: (v) => viewer.lightElevation = v }
                        StudioButton {
                            width: parent.width
                            text: viewer.showGroundShadow ? "Ground shadow: on" : "Ground shadow: off"
                            iconName: "ground"
                            checked: viewer.showGroundShadow
                            onClicked: viewer.showGroundShadow = !viewer.showGroundShadow
                        }
                        Row {
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "hdr"; size: 12; color: Theme.textMuted }
                            Text { text: "HDR " + viewer.environmentName.toUpperCase(); color: viewer.hasEnvironment ? Theme.accentText : Theme.textDim; font.family: Theme.fontMono; font.pixelSize: Theme.sizeMicro; wrapMode: Text.WrapAnywhere; width: lightCol.width - 18; anchors.verticalCenter: parent.verticalCenter }
                        }
                        StudioButton { width: parent.width; text: "Load .hdr…"; iconName: "open"; variant: "surface"; onClicked: { window.sheet = ""; openHdrDialog.open() } }
                        StudioButton { width: parent.width; text: "Clear HDR"; iconName: "close_model"; enabled: viewer.hasEnvironment; onClicked: viewer.clearEnvironmentHdr() }
                        Row {
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "intensity"; size: 12; color: Theme.textMuted }
                            Text { text: "INTENSITY " + viewer.envIntensity.toFixed(2) + "×"; color: Theme.textMuted; font.family: Theme.fontMono; font.pixelSize: Theme.sizeMicro; anchors.verticalCenter: parent.verticalCenter }
                        }
                        StudioSlider { width: parent.width; enabled: viewer.hasEnvironment; from: 0; to: 3; value: viewer.envIntensity; onMoved: (v) => viewer.envIntensity = v }
                    }
                }

                // Section sheet: cutting plane axis, position and side.
                FloatingPanel {
                    anchors.top: hud.bottom
                    anchors.left: parent.left
                    anchors.topMargin: 8
                    anchors.leftMargin: Theme.edgeMargin + 120
                    width: Math.round(260 * Theme.fontScale)
                    height: sectionCol.implicitHeight + 24
                    visible: window.sheet === "section"

                    Column {
                        id: sectionCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 12
                        spacing: 8
                        StudioComboBox {
                            width: parent.width
                            implicitHeight: Math.round(26 * Theme.fontScale)
                            iconName: "clip"
                            model: ["Off", "Cut along X", "Cut along Y", "Cut along Z"]
                            currentIndex: viewer.sectionAxis
                            onActivated: (idx) => viewer.sectionAxis = idx
                        }
                        StudioSlider {
                            width: parent.width
                            enabled: viewer.sectionAxis !== 0
                            from: 0
                            to: 1
                            value: viewer.sectionPosition
                            onMoved: (v) => viewer.sectionPosition = v
                        }
                        StudioButton {
                            width: parent.width
                            text: "Flip side"
                            iconName: "rotate"
                            enabled: viewer.sectionAxis !== 0
                            checked: viewer.sectionFlip
                            onClicked: viewer.sectionFlip = !viewer.sectionFlip
                        }
                    }
                }

                // Inline sheet: one bento island under the toolbar.
                FloatingPanel {
                    id: sheetPanel
                    anchors.top: hud.bottom
                    x: window.sheet === "settings" ? parent.width - width - Theme.edgeMargin : Theme.edgeMargin
                    anchors.topMargin: 8
                    width: Math.round(260 * Theme.fontScale)
                    height: sheetCol.implicitHeight + 24
                    visible: window.sheet === "spin" || window.sheet === "capture" || window.sheet === "settings"

                    Column {
                        id: sheetCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 12
                        spacing: 8

                        Row {
                            visible: window.sheet === "settings"
                            spacing: 6
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "TEXT SIZE"
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                                font.letterSpacing: 1.2
                            }
                        }
                        Flow {
                            visible: window.sheet === "settings"
                            width: parent.width
                            spacing: 4
                            Repeater {
                                model: [
                                    { label: "Standard", scale: 1.0 },
                                    { label: "Large", scale: 1.15 },
                                    { label: "Largest", scale: 1.3 }
                                ]
                                StudioButton {
                                    required property var modelData
                                    implicitHeight: Math.round(26 * Theme.fontScale)
                                    text: modelData.label
                                    checked: Math.abs(viewer.fontScale - modelData.scale) < 0.01
                                    tip: "Set text size to " + modelData.label.toLowerCase()
                                    onClicked: viewer.fontScale = modelData.scale
                                }
                            }
                        }

                        Row {
                            visible: window.sheet === "spin"
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "turntable"; size: 12; color: Theme.textMuted }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "TURNTABLE " + (viewer.turntableEnabled ? "ON" : "OFF")
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                                font.letterSpacing: 1.2
                            }
                        }
                        StudioButton {
                            visible: window.sheet === "spin"
                            width: parent.width
                            text: viewer.turntableEnabled ? "Stop spin" : "Start spin"
                            variant: "accent"
                            onClicked: viewer.turntableEnabled = !viewer.turntableEnabled
                        }
                        StudioSlider {
                            visible: window.sheet === "spin"
                            width: parent.width
                            from: 5
                            to: 120
                            value: viewer.turntableSpeed
                            onMoved: (v) => viewer.turntableSpeed = v
                        }

                        Row {
                            visible: window.sheet === "capture"
                            spacing: 6
                            StudioIcon { anchors.verticalCenter: parent.verticalCenter; name: "capture"; size: 12; color: Theme.textMuted }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "CAPTURE VIEWPORT"
                                color: Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                                font.letterSpacing: 1.2
                            }
                        }
                        StudioButton {
                            visible: window.sheet === "capture"
                            width: parent.width
                            iconName: "alpha"
                            text: window.captureTransparentBg ? "Transparent BG: on" : "Transparent BG: off"
                            checked: window.captureTransparentBg
                            onClicked: window.captureTransparentBg = !window.captureTransparentBg
                        }
                        StudioButton {
                            visible: window.sheet === "capture"
                            width: parent.width
                            text: "Save PNG…"
                            iconName: "snapshot"
                            variant: "accent"
                            onClicked: {
                                window.sheet = ""
                                saveScreenshotDialog.open()
                            }
                        }
                        StudioButton {
                            visible: window.sheet === "capture"
                            width: parent.width
                            text: "Copy to clipboard"
                            iconName: "copy"
                            variant: "surface"
                            onClicked: {
                                window.sheet = ""
                                viewer.copyScreenshotToClipboard(window.captureTransparentBg)
                            }
                        }
                    }
                }
        }

        // Window-level overlay for open dropdown lists. Declared last so it
        // sits above the HUD and every panel. Its MouseArea only receives
        // presses that no open list handles, so it acts as outside-click
        // dismissal for every StudioComboBox.
        Item {
            id: comboOverlay
            anchors.fill: parent
            z: 100
            Component.onCompleted: ComboState.overlay = comboOverlay

            MouseArea {
                anchors.fill: parent
                enabled: ComboState.activeCombo !== null
                acceptedButtons: Qt.LeftButton | Qt.MiddleButton | Qt.RightButton
                onPressed: (mouse) => {
                    if (ComboState.activeCombo)
                        ComboState.activeCombo.open = false
                    mouse.accepted = true
                }
            }
        }
    }
}
