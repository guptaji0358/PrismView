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
    // The slide amount is animated, not x, so a window resize never drags the
    // closed drawer across the viewport.
    property real slide: open ? 1 : 0
    x: parent.width + 8 - slide * (width + Theme.edgeMargin + 8)
    visible: x < parent.width

    Behavior on slide {
        SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass; epsilon: 0.001 }
    }

    // Shared row: muted label + mono value. The value sits beside the label when it
    // fits, otherwise on its own line underneath, so the two never overlap.
    component PropRow: Item {
        id: prop
        property string label: ""
        property string value: ""
        property string iconName: ""
        readonly property real labelX: iconName.length > 0 ? 18 : 0
        readonly property real lineHeight: Math.round(18 * Theme.fontScale)
        readonly property bool stacked: labelX + labelText.implicitWidth + 8 + valueText.implicitWidth > width
        width: parent ? parent.width : 0
        height: stacked ? lineHeight + valueText.implicitHeight : lineHeight
        StudioIcon {
            visible: prop.iconName.length > 0
            anchors.left: parent.left
            y: (prop.lineHeight - height) / 2
            name: prop.iconName
            size: 12
            color: Theme.textMuted
        }
        Text {
            id: labelText
            x: prop.labelX
            width: Math.min(implicitWidth, prop.width - x)
            height: prop.lineHeight
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            text: prop.label.toUpperCase()
            color: Theme.textMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 0.8
        }
        Text {
            id: valueText
            anchors.right: parent.right
            y: prop.stacked ? prop.lineHeight : (prop.lineHeight - height) / 2
            width: prop.stacked ? prop.width - prop.labelX : implicitWidth
            horizontalAlignment: Text.AlignRight
            text: prop.value
            color: Theme.text
            // Breaks at spaces first, mid-word only for long unbroken names.
            wrapMode: Text.Wrap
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
            PropRow { label: "Vertices"; iconName: "vertex"; value: Number(viewer.vertexCount).toLocaleString(Qt.locale(), "f", 0) }
            PropRow { label: "Triangles"; iconName: "triangle"; value: Number(viewer.triangleCount).toLocaleString(Qt.locale(), "f", 0) }
            PropRow { label: "Meshes"; iconName: "mesh"; value: String(viewer.meshCount) }
            PropRow { label: "Materials"; iconName: "material"; value: String(viewer.materialCount) }
            PropRow { label: "Textures"; iconName: "texture"; value: String(viewer.textureCount) }

            Section { text: "BOUNDS" }
            PropRow { label: "Min XYZ"; iconName: "view_bottom"; value: viewer.boundsMinText }
            PropRow { label: "Max XYZ"; iconName: "view_top"; value: viewer.boundsMaxText }
            PropRow { label: "Size"; iconName: "size"; value: viewer.dimensionsText }

            Section { text: "DISPLAY" }
            // The units list drops to its own line when its longest name would not fit.
            Flow {
                width: parent.width
                spacing: 6
                TextMetrics {
                    id: unitMetrics
                    text: "MILLIMETERS"
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMicro
                    font.letterSpacing: 0.8
                }
                StudioButton {
                    id: boundsButton
                    implicitHeight: Math.round(26 * Theme.fontScale)
                    text: "Bounds box"
                    iconName: "cube"
                    checked: viewer.showBoundingBox
                    enabled: viewer.hasModel
                    onClicked: viewer.showBoundingBox = !viewer.showBoundingBox
                }
                StudioComboBox {
                    readonly property real beside: body.width - boundsButton.width - 6
                    // 51 = the dropdown's icon, arrow and margins.
                    width: beside >= unitMetrics.advanceWidth + 51 ? beside : body.width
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

            StudioButton {
                width: parent.width
                text: viewer.autoReload ? "Auto-reload: on" : "Auto-reload: off"
                iconName: "rotate"
                checked: viewer.autoReload
                onClicked: viewer.autoReload = !viewer.autoReload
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
                    wrapMode: Text.Wrap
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
                    wrapMode: Text.Wrap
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
