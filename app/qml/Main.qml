import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PrismView 1.0

ApplicationWindow {
    id: window
    width: 1320
    height: 820
    minimumWidth: 920
    minimumHeight: 600
    visible: true
    title: viewer.hasModel
        ? "PrismView — " + viewer.modelName
        : "PrismView — 3D Model Viewer"
    color: "#0f1116"

    // Color palette
    readonly property color colBg: "#0f1116"
    readonly property color colPanel: "#161922"
    readonly property color colPanelAlt: "#1c202b"
    readonly property color colBorder: "#272c3a"
    readonly property color colText: "#e6e9f0"
    readonly property color colMuted: "#8d95a8"
    readonly property color colAccent: "#4c8bf5"
    readonly property color colDanger: "#e05a6d"
    readonly property color colWarn: "#e6a84c"

    property bool inspectorOpen: true

    // Keyboard shortcuts
    Shortcut { sequence: "Ctrl+O"; onActivated: openDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: viewer.closeModel() }
    Shortcut { sequence: "R"; onActivated: viewer.resetCamera() }
    Shortcut { sequence: "F"; onActivated: viewer.fitModel(viewport.width, viewport.height) }
    Shortcut { sequence: "G"; onActivated: viewer.showGrid = !viewer.showGrid }
    Shortcut { sequence: "Space"; onActivated: viewer.togglePlayPause() }
    Shortcut { sequence: "1"; onActivated: viewer.setCameraPreset(1) }
    Shortcut { sequence: "2"; onActivated: viewer.setCameraPreset(2) }
    Shortcut { sequence: "3"; onActivated: viewer.setCameraPreset(3) }
    Shortcut { sequence: "4"; onActivated: viewer.setCameraPreset(4) }
    Shortcut { sequence: "5"; onActivated: viewer.setCameraPreset(5) }
    Shortcut { sequence: "0"; onActivated: viewer.setCameraPreset(0) }

    FileDialog {
        id: openDialog
        title: "Open 3D Model"
        nameFilters: [
            "Supported 3D Models (*.glb *.gltf *.obj *.stl)",
            "glTF 2.0 (*.glb *.gltf)",
            "Wavefront OBJ (*.obj)",
            "STL Mesh (*.stl)",
            "All Files (*.*)"
        ]
        onAccepted: viewer.openModel(selectedFile.toString())
    }

    component ToolBtn: Button {
        id: tbtn
        implicitHeight: 30
        padding: 10
        font.pixelSize: 12
        contentItem: Text {
            text: tbtn.text
            font: tbtn.font
            color: !tbtn.enabled ? "#565d70" : (tbtn.checked ? "#ffffff" : colText)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 5
            color: tbtn.checked
                ? colAccent
                : (tbtn.hovered && tbtn.enabled ? "#252b3b" : "transparent")
            border.color: tbtn.checked ? colAccent : (tbtn.hovered && tbtn.enabled ? "#384056" : "transparent")
            border.width: 1
        }
    }

    component DarkCombo: ComboBox {
        id: dcombo
        implicitHeight: 28
        font.pixelSize: 12
        contentItem: Text {
            leftPadding: 8
            rightPadding: 22
            text: dcombo.displayText
            font: dcombo.font
            color: colText
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 5
            color: colPanelAlt
            border.color: dcombo.hovered ? "#3d465d" : colBorder
            border.width: 1
        }
        popup: Popup {
            y: dcombo.height + 2
            width: dcombo.width
            implicitHeight: contentItem.implicitHeight + 8
            padding: 4
            background: Rectangle {
                radius: 6
                color: colPanelAlt
                border.color: colBorder
                border.width: 1
            }
            contentItem: ListView {
                clip: true
                implicitHeight: contentHeight
                model: dcombo.popup.visible ? dcombo.delegateModel : null
            }
        }
        delegate: ItemDelegate {
            width: dcombo.width - 8
            height: 26
            contentItem: Text {
                text: modelData
                color: colText
                font.pixelSize: 12
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 4
                color: hovered ? "#2a3142" : "transparent"
            }
        }
    }

    component PropRow: RowLayout {
        property string label: ""
        property string value: ""
        Layout.fillWidth: true
        spacing: 8
        Text {
            text: label
            color: colMuted
            font.pixelSize: 11
            Layout.preferredWidth: 88
        }
        Text {
            text: value
            color: colText
            font.pixelSize: 11
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            horizontalAlignment: Text.AlignRight
        }
    }

    // Main layout
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Top Toolbar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: colPanel

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 6

                // Brand mark
                Rectangle {
                    width: 24
                    height: 24
                    radius: 6
                    color: colAccent
                    Text {
                        anchors.centerIn: parent
                        text: "P"
                        color: "#ffffff"
                        font.pixelSize: 13
                        font.bold: true
                    }
                }
                Text {
                    text: "PrismView"
                    color: colText
                    font.pixelSize: 14
                    font.bold: true
                    Layout.rightMargin: 10
                }

                Rectangle { width: 1; height: 22; color: colBorder; Layout.rightMargin: 4 }

                ToolBtn {
                    text: "Open..."
                    onClicked: openDialog.open()
                }
                ToolBtn {
                    text: "Sample Cube"
                    onClicked: viewer.loadReferenceCube()
                }
                ToolBtn {
                    text: "Close"
                    enabled: viewer.hasModel
                    onClicked: viewer.closeModel()
                }

                Rectangle { width: 1; height: 22; color: colBorder; Layout.leftMargin: 4; Layout.rightMargin: 4 }

                // Shading mode
                DarkCombo {
                    implicitWidth: 118
                    model: ["Material PBR", "Solid Clay", "Wireframe"]
                    currentIndex: viewer.shadingMode
                    onActivated: (idx) => viewer.shadingMode = idx
                }

                // Projection toggle
                ToolBtn {
                    text: viewer.orthographic ? "Ortho" : "Persp"
                    checked: viewer.orthographic
                    onClicked: viewer.orthographic = !viewer.orthographic
                }

                // Camera preset
                DarkCombo {
                    implicitWidth: 92
                    model: ["Iso", "Front", "Back", "Left", "Right", "Top"]
                    currentIndex: 0
                    onActivated: (idx) => viewer.setCameraPreset(idx)
                }

                ToolBtn {
                    text: "Fit"
                    onClicked: viewer.fitModel(viewport.width, viewport.height)
                }
                ToolBtn {
                    text: "Reset"
                    onClicked: viewer.resetCamera()
                }

                Rectangle { width: 1; height: 22; color: colBorder; Layout.leftMargin: 4; Layout.rightMargin: 4 }

                ToolBtn {
                    text: "Grid"
                    checked: viewer.showGrid
                    onClicked: viewer.showGrid = !viewer.showGrid
                }
                ToolBtn {
                    text: "Axes"
                    checked: viewer.showAxes
                    onClicked: viewer.showAxes = !viewer.showAxes
                }

                // Part visibility: hide rig/helper meshes (view-only)
                ToolBtn {
                    id: partsBtn
                    text: "Parts"
                    enabled: viewer.hasModel && viewer.nodeVisibility.length > 0
                    checked: partsPopup.visible
                    onClicked: partsPopup.visible ? partsPopup.close() : partsPopup.open()
                }
                Popup {
                    id: partsPopup
                    parent: partsBtn
                    x: 0
                    y: partsBtn.height + 4
                    width: 280
                    height: Math.min(420, partsColumn.implicitHeight + 16)
                    padding: 8
                    background: Rectangle { color: colPanel; border.color: colBorder; radius: 8 }
                    contentItem: ColumnLayout {
                        id: partsColumn
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Scene parts"; color: colText; font.bold: true; Layout.fillWidth: true }
                            ToolBtn { text: "Show all"; onClicked: viewer.showAllNodes() }
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(contentHeight, 340)
                            clip: true
                            model: viewer.nodeVisibility
                            delegate: Rectangle {
                                required property var modelData
                                width: ListView.view.width
                                height: 28
                                color: "transparent"
                                RowLayout {
                                    anchors.fill: parent
                                    spacing: 6
                                    Text {
                                        text: modelData.name
                                        color: modelData.hidden ? colMuted : colText
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    ToolBtn {
                                        text: modelData.hidden ? "Show" : "Hide"
                                        onClicked: viewer.setNodeHidden(modelData.index, !modelData.hidden)
                                    }
                                }
                            }
                        }
                    }
                }

                DarkCombo {
                    implicitWidth: 108
                    model: ["Dark Studio", "Slate", "Midnight", "Light Studio"]
                    currentIndex: viewer.backgroundPreset
                    onActivated: (idx) => viewer.backgroundPreset = idx
                }

                Item { Layout.fillWidth: true }

                ToolBtn {
                    text: inspectorOpen ? "Hide Inspector" : "Inspector"
                    checked: inspectorOpen
                    onClicked: inspectorOpen = !inspectorOpen
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: colBorder
            }
        }

        // Middle Area: Viewport + Collapsible Inspector
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Central 3D Viewport
            Item {
                id: viewportHost
                Layout.fillWidth: true
                Layout.fillHeight: true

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
                    }
                    onReleased: { dragging = false }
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
                    onDropped: (drop) => {
                        if (drop.hasUrls && drop.urls.length > 0) {
                            viewer.openModel(drop.urls[0].toString())
                        }
                    }
                }

                // Empty state overlay
                Rectangle {
                    anchors.centerIn: parent
                    width: 340
                    height: 168
                    radius: 10
                    color: "#cc161922"
                    border.color: colBorder
                    border.width: 1
                    visible: !viewer.hasModel && !viewer.isLoading && viewer.errorMessage.length === 0

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 10
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "No 3D Model Loaded"
                            color: colText
                            font.pixelSize: 16
                            font.bold: true
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Open or drag & drop a GLB, glTF, OBJ, or STL file."
                            color: colMuted
                            font.pixelSize: 12
                        }
                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 8
                            Button {
                                text: "Open File..."
                                implicitHeight: 32
                                onClicked: openDialog.open()
                                contentItem: Text {
                                    text: parent.text; color: "#fff"; font.pixelSize: 12
                                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                                    leftPadding: 14; rightPadding: 14
                                }
                                background: Rectangle { radius: 6; color: colAccent }
                            }
                            Button {
                                text: "Load Sample Cube"
                                implicitHeight: 32
                                onClicked: viewer.loadReferenceCube()
                                contentItem: Text {
                                    text: parent.text; color: colText; font.pixelSize: 12
                                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                                    leftPadding: 14; rightPadding: 14
                                }
                                background: Rectangle { radius: 6; color: colPanelAlt; border.color: colBorder; border.width: 1 }
                            }
                        }
                    }
                }

                // Loading overlay
                Rectangle {
                    anchors.centerIn: parent
                    width: 240
                    height: 82
                    radius: 10
                    color: "#e6161922"
                    border.color: colAccent
                    border.width: 1
                    visible: viewer.isLoading

                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 8
                        BusyIndicator {
                            Layout.alignment: Qt.AlignHCenter
                            running: viewer.isLoading
                            implicitWidth: 28
                            implicitHeight: 28
                        }
                        Text {
                            text: viewer.statusMessage
                            color: colText
                            font.pixelSize: 12
                        }
                    }
                }

                // Error banner
                Rectangle {
                    anchors.top: parent.top
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.topMargin: 12
                    width: Math.min(parent.width - 32, 560)
                    height: errText.implicitHeight + 20
                    radius: 7
                    color: "#ee2a171c"
                    border.color: colDanger
                    border.width: 1
                    visible: viewer.errorMessage.length > 0

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 8
                        spacing: 8
                        Text {
                            id: errText
                            Layout.fillWidth: true
                            text: viewer.errorMessage
                            color: "#ffd9de"
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                        ToolBtn {
                            text: "Dismiss"
                            onClicked: viewer.clearError()
                        }
                    }
                }

                // Subtle viewport hint
                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 10
                    radius: 5
                    color: "#99111318"
                    width: hintLabel.implicitWidth + 16
                    height: 24
                    Text {
                        id: hintLabel
                        anchors.centerIn: parent
                        text: "LMB: Orbit  •  RMB/Shift+LMB: Pan  •  Scroll: Zoom  •  F: Fit  •  R: Reset"
                        color: "#b7bfd1"
                        font.pixelSize: 10
                    }
                }
            }

            // Collapsible Right Inspector Panel
            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: inspectorOpen ? 290 : 0
                visible: inspectorOpen
                color: colPanel
                clip: true

                Rectangle {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: colBorder
                }

                ScrollView {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    anchors.topMargin: 12
                    anchors.bottomMargin: 12
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: parent.width
                        spacing: 12

                        Text {
                            text: "MODEL INSPECTOR"
                            color: colMuted
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.1
                        }

                        PropRow { label: "Name"; value: viewer.hasModel ? viewer.modelName : "—" }
                        PropRow { label: "Format"; value: viewer.formatLabel }
                        PropRow { label: "File Size"; value: viewer.fileSizeFormatted }

                        Rectangle { Layout.fillWidth: true; height: 1; color: colBorder }

                        Text {
                            text: "GEOMETRY (READ-ONLY)"
                            color: colMuted
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.1
                        }
                        PropRow { label: "Vertices"; value: viewer.vertexCount.toLocaleString() }
                        PropRow { label: "Triangles"; value: viewer.triangleCount.toLocaleString() }
                        PropRow { label: "Meshes"; value: String(viewer.meshCount) }
                        PropRow { label: "Materials"; value: String(viewer.materialCount) }
                        PropRow { label: "Textures"; value: String(viewer.textureCount) }

                        Rectangle { Layout.fillWidth: true; height: 1; color: colBorder }

                        Text {
                            text: "BOUNDS"
                            color: colMuted
                            font.pixelSize: 10
                            font.bold: true
                            font.letterSpacing: 1.1
                        }
                        PropRow { label: "Min (XYZ)"; value: viewer.boundsMinText }
                        PropRow { label: "Max (XYZ)"; value: viewer.boundsMaxText }
                        PropRow { label: "Dimensions"; value: viewer.dimensionsText }

                        // Textures list
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            visible: viewer.textureSummaries.length > 0
                            Rectangle { Layout.fillWidth: true; height: 1; color: colBorder }
                            Text {
                                text: "LOADED TEXTURES"
                                color: colMuted
                                font.pixelSize: 10
                                font.bold: true
                                font.letterSpacing: 1.1
                            }
                            Repeater {
                                model: viewer.textureSummaries
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData
                                    color: colText
                                    font.pixelSize: 11
                                    elide: Text.ElideMiddle
                                }
                            }
                        }

                        // Warnings list (e.g. missing textures)
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            visible: viewer.warnings.length > 0
                            Rectangle { Layout.fillWidth: true; height: 1; color: colBorder }
                            Text {
                                text: "WARNINGS"
                                color: colWarn
                                font.pixelSize: 10
                                font.bold: true
                                font.letterSpacing: 1.1
                            }
                            Repeater {
                                model: viewer.warnings
                                Text {
                                    Layout.fillWidth: true
                                    text: "• " + modelData
                                    color: "#f0cb8a"
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }

                        // Recent files
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 4
                            visible: viewer.recentFiles.length > 0
                            Rectangle { Layout.fillWidth: true; height: 1; color: colBorder }
                            Text {
                                text: "RECENT FILES"
                                color: colMuted
                                font.pixelSize: 10
                                font.bold: true
                                font.letterSpacing: 1.1
                            }
                            Repeater {
                                model: viewer.recentFiles
                                Button {
                                    Layout.fillWidth: true
                                    implicitHeight: 24
                                    onClicked: viewer.openModel(modelData)
                                    contentItem: Text {
                                        text: modelData.split(/[\\/]/).pop()
                                        color: "#b7c8e8"
                                        font.pixelSize: 11
                                        elide: Text.ElideMiddle
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    background: Rectangle {
                                        radius: 4
                                        color: parent.hovered ? "#232938" : "transparent"
                                    }
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }

        // Bottom Animation & Status Bar
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: colPanel

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: colBorder
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 8

                ToolBtn {
                    text: viewer.isPlaying ? "Pause" : "Play"
                    enabled: viewer.hasAnimations
                    onClicked: viewer.togglePlayPause()
                }
                ToolBtn {
                    text: "Stop"
                    enabled: viewer.hasAnimations
                    onClicked: viewer.stopAnimation()
                }

                DarkCombo {
                    implicitWidth: 130
                    enabled: viewer.hasAnimations
                    model: viewer.hasAnimations ? viewer.animationNames : ["No Animations"]
                    currentIndex: viewer.currentAnimationIndex
                    onActivated: (idx) => viewer.currentAnimationIndex = idx
                }

                Slider {
                    Layout.preferredWidth: 190
                    enabled: viewer.hasAnimations && viewer.animationDuration > 0
                    from: 0
                    to: Math.max(viewer.animationDuration, 0.01)
                    value: viewer.animationTime
                    onMoved: viewer.animationTime = value
                }

                Text {
                    text: viewer.hasAnimations
                        ? viewer.animationTime.toFixed(2) + "s / " + viewer.animationDuration.toFixed(2) + "s"
                        : "Static"
                    color: colMuted
                    font.pixelSize: 11
                }

                ToolBtn {
                    text: "Loop"
                    checked: viewer.loopPlayback
                    enabled: viewer.hasAnimations
                    onClicked: viewer.loopPlayback = !viewer.loopPlayback
                }

                DarkCombo {
                    implicitWidth: 70
                    enabled: viewer.hasAnimations
                    model: ["0.25x", "0.5x", "1.0x", "1.5x", "2.0x"]
                    currentIndex: 2
                    onActivated: (idx) => {
                        const speeds = [0.25, 0.5, 1.0, 1.5, 2.0]
                        viewer.playbackSpeed = speeds[idx]
                    }
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: viewer.statusMessage
                    color: colMuted
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    Layout.maximumWidth: 360
                }

                Rectangle { width: 1; height: 18; color: colBorder }

                Text {
                    text: "Core v" + viewer.coreVersion
                    color: "#6b7387"
                    font.pixelSize: 10
                }
            }
        }
    }
}
