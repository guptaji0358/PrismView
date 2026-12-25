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
        width: parent ? parent.width : 0
        height: 18
        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: parent.label.toUpperCase()
            color: Theme.textMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 0.8
        }
        Text {
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width * 0.58
            horizontalAlignment: Text.AlignRight
            text: parent.value
            color: Theme.text
            elide: Text.ElideLeft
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
            PropRow { label: "Name"; value: viewer.hasModel ? viewer.modelName : "—" }
            PropRow { label: "Format"; value: viewer.formatLabel }
            PropRow { label: "File size"; value: viewer.fileSizeFormatted }
            PropRow { label: "Vertices"; value: viewer.vertexCount.toLocaleString() }
            PropRow { label: "Triangles"; value: viewer.triangleCount.toLocaleString() }
            PropRow { label: "Meshes"; value: String(viewer.meshCount) }
            PropRow { label: "Materials"; value: String(viewer.materialCount) }
            PropRow { label: "Textures"; value: String(viewer.textureCount) }

            Section { text: "BOUNDS" }
            PropRow { label: "Min XYZ"; value: viewer.boundsMinText }
            PropRow { label: "Max XYZ"; value: viewer.boundsMaxText }
            PropRow { label: "Size"; value: viewer.dimensionsText }

            Section { text: "DISPLAY" }
            Row {
                spacing: 6
                StudioButton {
                    text: "Bounds box"
                    checked: viewer.showBoundingBox
                    enabled: viewer.hasModel
                    onClicked: viewer.showBoundingBox = !viewer.showBoundingBox
                }
                StudioComboBox {
                    width: drawer.width - 32 - 130 - 6
                    implicitHeight: 26
                    model: ["Meters", "Centimeters", "Millimeters"]
                    currentIndex: viewer.unitSystem
                    onActivated: (idx) => viewer.unitSystem = idx
                }
            }
            StudioComboBox {
                width: parent.width
                implicitHeight: 26
                iconName: "shading"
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
                        label: modelData.name ? String(modelData.name) : ("Target " + modelData.targetIndex)
                        value: Number(modelData.weight).toFixed(2)
                    }
                    StudioSlider {
                        width: parent.width
                        from: 0
                        to: 1
                        value: modelData.weight
                        onMoved: viewer.setMorphWeightOverride(modelData.meshIndex, modelData.targetIndex, value)
                    }
                }
            }
            StudioButton {
                visible: viewer.hasMorphTargets
                text: "Reset morphs"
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
                    elide: Text.ElideMiddle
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
                    iconName: "file"
                    variant: "ghost"
                    onClicked: viewer.openModel(modelData)
                }
            }
        }
    }
}
