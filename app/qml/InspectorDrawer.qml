import QtQuick

// Right-edge inspector: a bento island that slides in/out with a spring.
// Fully off-screen (and hidden) when closed so nothing leaks into the viewport.
Item {
    id: drawer
    property bool open: true
    property real drawerWidth: Theme.inspectorWidth
    property real bottomInset: Theme.edgeMargin
    property real topInset: Theme.edgeMargin

    width: drawerWidth
    y: topInset
    height: parent ? parent.height - y - bottomInset : 0
    x: open ? parent.width - width - Theme.edgeMargin : parent.width + 8
    visible: x < parent.width

    Behavior on x {
        SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass }
    }

    // Shared row: muted label + mono value.
    component PropRow: Item {
        property string label: ""
        property string value: ""
        property string iconName: ""
        width: parent ? parent.width : 0
        height: Math.max(Math.round(18 * Theme.fontScale), valueText.implicitHeight)
        StudioIcon {
            visible: parent.iconName.length > 0
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            name: parent.iconName
            size: 12
            color: Theme.textMuted
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: parent.iconName.length > 0 ? 18 : 0
            anchors.verticalCenter: parent.verticalCenter
            text: parent.label.toUpperCase()
            color: Theme.textMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 0.8
        }
        Text {
            id: valueText
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.7
            horizontalAlignment: Text.AlignRight
            text: parent.value
            color: Theme.text
            // Stays on one line when it fits; wraps only when a value is too long.
            wrapMode: Text.WrapAnywhere
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeSmall
        }
    }

    component Section: Text {
        width: parent ? parent.width : 0
        color: Theme.textDim
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMicro
        font.letterSpacing: 1.4
    }

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusPanel
        color: Theme.surfaceGlass
        border.color: Theme.border
        border.width: 1
    }

    Flickable {
        anchors.fill: parent
        anchors.margins: 16
        clip: true
        contentHeight: body.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            width: parent.width
            spacing: 10

            Text {
                text: "INSPECTOR"
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.sizeHeading
                font.weight: Font.Black
                font.letterSpacing: 1.5
            }
            Rectangle { width: parent.width; height: 1; color: Theme.border }

            Section { text: "MODEL" }
            PropRow { label: "Name"; iconName: "tag"; value: viewer.hasModel ? viewer.modelName : "—" }
            PropRow { label: "Format"; iconName: "format"; value: viewer.formatLabel }
            PropRow { label: "File size"; iconName: "file"; value: viewer.fileSizeFormatted }
            PropRow { label: "Vertices"; iconName: "vertex"; value: viewer.vertexCount.toLocaleString() }
            PropRow { label: "Triangles"; iconName: "triangle"; value: viewer.triangleCount.toLocaleString() }
            PropRow { label: "Meshes"; iconName: "mesh"; value: String(viewer.meshCount) }
            PropRow { label: "Materials"; iconName: "material"; value: String(viewer.materialCount) }
            PropRow { label: "Textures"; iconName: "texture"; value: String(viewer.textureCount) }

            Section { text: "BOUNDS" }
            PropRow { label: "Min XYZ"; iconName: "view_bottom"; value: viewer.boundsMinText }
            PropRow { label: "Max XYZ"; iconName: "view_top"; value: viewer.boundsMaxText }
            PropRow { label: "Size"; iconName: "size"; value: viewer.dimensionsText }

            Section { text: "DISPLAY" }
            Row {
                spacing: 6
                StudioButton {
                    text: "Bounds box"
                    iconName: "cube"
                    checked: viewer.showBoundingBox
                    enabled: viewer.hasModel
                    onClicked: viewer.showBoundingBox = !viewer.showBoundingBox
                }
                StudioComboBox {
                    width: drawer.width - 32 - 130 - 6
                    implicitHeight: Math.round(26 * Theme.fontScale)
                    model: ["Meters", "Centimeters", "Millimeters"]
                    iconName: "size"
                    currentIndex: viewer.unitSystem
                    onActivated: (idx) => viewer.unitSystem = idx
                }
            }
            StudioComboBox {
                width: parent.width
                implicitHeight: Math.round(26 * Theme.fontScale)
                iconName: "shading"
                itemIcons: ["shading", "axes", "rough", "metal", "grid"]
                model: ["Standard Shading", "Normals", "Roughness", "Metallic", "UV Checker"]
                currentIndex: viewer.debugMode
                onActivated: (idx) => viewer.debugMode = idx
            }

            // Morph target sliders.
            Section { visible: viewer.hasMorphTargets; text: "MORPH TARGETS" }
            Repeater {
                model: viewer.hasMorphTargets ? viewer.morphTargets : []
                delegate: Column {
                    required property var modelData
                    width: body.width
                    spacing: 4
                    PropRow {
                        iconName: "morph"
                        label: modelData.name ? String(modelData.name) : ("Target " + modelData.targetIndex)
                        value: Number(modelData.weight).toFixed(2)
                    }
                    StudioSlider {
                        width: parent.width
                        from: 0
                        to: 1
                        value: modelData.weight
                        onMoved: (v) => viewer.setMorphWeightOverride(modelData.meshIndex, modelData.targetIndex, v)
                    }
                }
            }
            StudioButton {
                visible: viewer.hasMorphTargets
                text: "Reset morphs"
                iconName: "reset"
                iconSize: 11
                variant: "surface"
                onClicked: viewer.resetMorphWeights()
            }

            Section { visible: viewer.textureSummaries.length > 0; text: "TEXTURES" }
            Repeater {
                model: viewer.textureSummaries
                delegate: Text {
                    required property var modelData
                    width: body.width
                    text: String(modelData)
                    color: Theme.textMuted
                    wrapMode: Text.WrapAnywhere
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeSmall
                }
            }

            Section { visible: viewer.warnings.length > 0; text: "WARNINGS" }
            Repeater {
                model: viewer.warnings
                delegate: Text {
                    required property var modelData
                    width: body.width
                    text: String(modelData)
                    color: Theme.warnText
                    wrapMode: Text.WordWrap
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.sizeSmall
                }
            }

            Section { visible: viewer.recentFiles.length > 0; text: "RECENT" }
            StudioButton {
                visible: viewer.recentFiles.length > 0
                text: "Clear recent"
                variant: "ghost"
                onClicked: viewer.clearRecentFiles()
            }
            Repeater {
                model: viewer.recentFiles
                delegate: StudioButton {
                    required property var modelData
                    width: body.width
                    text: String(modelData).split(/[\\/]/).pop()
                    // Show the PrismView file-type icon when one exists for this extension, else the generic file glyph.
                    readonly property string recentExt: String(modelData).split(".").pop().toLowerCase()
                    readonly property bool recentHasIcon: ["obj", "stl", "gltf", "glb", "fbx", "blend"].indexOf(recentExt) >= 0
                    imageSource: recentHasIcon ? "image://fileicon/" + recentExt : ""
                    iconName: recentHasIcon ? "" : "file"
                    variant: "ghost"
                    onClicked: viewer.openModel(modelData)
                }
            }
        }
    }
}
