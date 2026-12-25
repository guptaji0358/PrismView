import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

FloatingPanel {
    id: drawer
    property bool open: true

    width: Theme.inspectorWidth
    opacity: open ? 1.0 : 0.0
    enabled: open
    visible: opacity > 0.01

    Behavior on opacity { NumberAnimation { duration: Theme.panelMs; easing.type: Easing.OutCubic } }

    component SectionHeader: RowLayout {
        property string title: ""
        property color titleColor: Theme.textMuted
        property string iconName: ""
        Layout.fillWidth: true
        spacing: 6
        StudioIcon {
            visible: iconName.length > 0
            name: iconName
            size: 12
            color: titleColor
        }
        Text {
            text: title
            color: titleColor
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeMicro
            font.weight: Font.Bold
            font.letterSpacing: 1.2
        }
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Theme.border
            opacity: 0.7
        }
    }

    component PropRow: RowLayout {
        property string label: ""
        property string value: ""
        property bool mono: false
        property string iconName: ""
        Layout.fillWidth: true
        spacing: 8
        StudioIcon {
            visible: iconName.length > 0
            name: iconName
            size: 12
            color: Theme.textMuted
        }
        Text {
            text: label
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeSmall
            Layout.preferredWidth: 86
        }
        Text {
            text: value
            color: Theme.text
            font.family: mono ? Theme.fontMono : Theme.fontFamily
            font.pixelSize: Theme.sizeSmall
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            horizontalAlignment: Text.AlignRight
        }
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        anchors.margins: 14
        contentWidth: availableWidth
        clip: true

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            width: 5
            contentItem: Rectangle {
                radius: 3
                color: parent.pressed ? Theme.accent : (parent.hovered ? Theme.borderStrong : Theme.scrollThumb)
            }
            background: Item {}
        }

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 12

            // Title badge
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                StudioIcon {
                    name: "inspector"
                    size: 18
                    color: Theme.accentText
                }
                Text {
                    text: "Inspector"
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.sizeTitle
                    font.weight: Font.DemiBold
                }
                Item { Layout.fillWidth: true }
                Rectangle {
                    height: 18
                    radius: Theme.radiusPill
                    color: Theme.surfaceAlt
                    border.color: Theme.border
                    border.width: 1
                    implicitWidth: roText.implicitWidth + 12
                    Text {
                        id: roText
                        anchors.centerIn: parent
                        text: "READ-ONLY"
                        color: Theme.textMuted
                        font.family: Theme.fontMono
                        font.pixelSize: 9
                        font.letterSpacing: 0.6
                    }
                }
            }

            // Stat pills for quick glance when a model is loaded
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 8
                rowSpacing: 8
                visible: viewer.hasModel

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 52
                    radius: Theme.radiusControl
                    color: Theme.surfaceAlt
                    border.color: Theme.border
                    border.width: 1
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2
                        StudioIcon { Layout.alignment: Qt.AlignHCenter; name: "vertex"; size: 12; color: Theme.textMuted }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: viewer.vertexCount.toLocaleString()
                            color: Theme.text
                            font.family: Theme.fontMono
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "VERTICES"
                            color: Theme.textMuted
                            font.pixelSize: 9
                            font.letterSpacing: 0.9
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: 52
                    radius: Theme.radiusControl
                    color: Theme.surfaceAlt
                    border.color: Theme.border
                    border.width: 1
                    ColumnLayout {
                        anchors.centerIn: parent
                        spacing: 2
                        StudioIcon { Layout.alignment: Qt.AlignHCenter; name: "triangle"; size: 12; color: Theme.textMuted }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: viewer.triangleCount.toLocaleString()
                            color: Theme.text
                            font.family: Theme.fontMono
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "TRIANGLES"
                            color: Theme.textMuted
                            font.pixelSize: 9
                            font.letterSpacing: 0.9
                        }
                    }
                }
            }

            SectionHeader { title: "DISPLAY CHANNELS"; iconName: "channels" }
            StudioComboBox {
                Layout.fillWidth: true
                implicitHeight: 26
                iconName: "channels"
                itemIcons: ["shading", "axes", "rough", "metal", "grid"]
                model: ["Standard Shading", "Normals", "Roughness", "Metallic", "UV Checker"]
                currentIndex: viewer.debugMode
                onActivated: (idx) => viewer.debugMode = idx
            }

            SectionHeader { title: "ASSET"; iconName: "file" }
            PropRow { label: "Name"; iconName: "tag"; value: viewer.hasModel ? viewer.modelName : "—" }
            PropRow { label: "Format"; iconName: "format"; value: viewer.formatLabel; mono: true }
            PropRow { label: "File Size"; iconName: "file"; value: viewer.fileSizeFormatted; mono: true }

            SectionHeader { title: "STRUCTURE"; iconName: "parts" }
            PropRow { label: "Meshes"; iconName: "mesh"; value: String(viewer.meshCount); mono: true }
            PropRow { label: "Materials"; iconName: "material"; value: String(viewer.materialCount); mono: true }
            PropRow { label: "Textures"; iconName: "texture"; value: String(viewer.textureCount); mono: true }

            SectionHeader { title: "BOUNDS"; iconName: "fit" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                StudioButton {
                    Layout.fillWidth: true
                    text: viewer.showBoundingBox ? "BBox Overlay: On" : "BBox Overlay: Off"
                    iconName: "cube"
                    variant: viewer.showBoundingBox ? "surface" : "ghost"
                    checked: viewer.showBoundingBox
                    pill: true
                    implicitHeight: 24
                    enabled: viewer.hasModel
                    tip: "Toggle 3D wireframe bounding box"
                    onClicked: viewer.showBoundingBox = !viewer.showBoundingBox
                }
                StudioComboBox {
                    implicitWidth: 74
                    implicitHeight: 24
                    model: ["m", "cm", "mm"]
                    iconName: "size"
                    currentIndex: viewer.unitSystem
                    onActivated: (idx) => viewer.unitSystem = idx
                }
            }
            PropRow { label: "Min (XYZ)"; iconName: "view_bottom"; value: viewer.boundsMinText; mono: true }
            PropRow { label: "Max (XYZ)"; iconName: "view_top"; value: viewer.boundsMaxText; mono: true }
            PropRow { label: "Dimensions"; iconName: "size"; value: viewer.dimensionsText; mono: true }

            // Morph targets (view-only playback / slider preview)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: viewer.hasMorphTargets

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    SectionHeader { title: "MORPH TARGETS"; iconName: "morph"; Layout.fillWidth: true }
                    StudioButton {
                        text: "Reset"
                        iconName: "reset"
                        iconSize: 11
                        variant: "ghost"
                        pill: true
                        implicitHeight: 20
                        horizontalPadding: 8
                        font.pixelSize: Theme.sizeMicro
                        onClicked: viewer.resetMorphWeights()
                    }
                }
                Repeater {
                    model: viewer.morphTargets
                    ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 2
                        RowLayout {
                            Layout.fillWidth: true
                            StudioIcon { name: "morph"; size: 12; color: Theme.textMuted }
                            Text {
                                text: modelData.label
                                color: Theme.textMuted
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeSmall
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                            Text {
                                text: Number(modelData.weight).toFixed(2)
                                color: Theme.text
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                            }
                        }
                        StudioSlider {
                            Layout.fillWidth: true
                            from: 0.0
                            to: 1.0
                            value: modelData.weight
                            onMoved: viewer.setMorphWeightOverride(modelData.meshIndex, modelData.targetIndex, value)
                        }
                    }
                }
            }

            // Textures summary cards
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: viewer.textureSummaries.length > 0

                SectionHeader { title: "TEXTURES"; iconName: "background" }
                Repeater {
                    model: viewer.textureSummaries
                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 28
                        radius: Theme.radiusSmall
                        color: Theme.surfaceAlt
                        border.color: Theme.border
                        border.width: 1
                        Text {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            text: modelData
                            color: Theme.text
                            font.family: Theme.fontMono
                            font.pixelSize: 10
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideMiddle
                        }
                    }
                }
            }

            // Warnings
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: viewer.warnings.length > 0

                SectionHeader { title: "WARNINGS"; titleColor: Theme.warn; iconName: "alert" }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: warnCol.implicitHeight + 14
                    radius: Theme.radiusControl
                    color: Theme.warnSoft
                    border.color: Theme.warnBorder
                    border.width: 1
                    ColumnLayout {
                        id: warnCol
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4
                        Repeater {
                            model: viewer.warnings
                            Text {
                                Layout.fillWidth: true
                                text: "• " + modelData
                                color: Theme.warnText
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeSmall
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }

            // Recent files
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                visible: viewer.recentFiles.length > 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    SectionHeader { title: "RECENT FILES"; iconName: "open"; Layout.fillWidth: true }
                    StudioButton {
                        text: "Clear"
                        iconName: "trash"
                        variant: "ghost"
                        pill: true
                        implicitHeight: 20
                        horizontalPadding: 8
                        font.pixelSize: Theme.sizeMicro
                        tip: "Clear recent files list"
                        onClicked: viewer.clearRecentFiles()
                    }
                }
                Repeater {
                    model: viewer.recentFiles
                    StudioButton {
                        Layout.fillWidth: true
                        implicitHeight: 26
                        variant: "ghost"
                        horizontalPadding: 8
                        tip: modelData
                        onClicked: viewer.openModel(modelData)
                        contentItem: Item {
                            StudioIcon {
                                id: recentIcon
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                name: "file"
                                size: 13
                                color: parent.parent.hovered ? Theme.textOnAccent : Theme.accentText
                            }
                            Text {
                                anchors.left: recentIcon.right
                                anchors.leftMargin: 6
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: modelData.split(/[\\/]/).pop()
                                color: parent.parent.hovered ? Theme.textOnAccent : Theme.accentText
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.sizeSmall
                                elide: Text.ElideMiddle
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignLeft
                            }
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }
    }
}
