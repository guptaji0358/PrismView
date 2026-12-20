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
        Layout.fillWidth: true
        spacing: 6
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
        Layout.fillWidth: true
        spacing: 8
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
                color: parent.pressed ? Theme.accent : (parent.hovered ? Theme.borderStrong : "#3a455e")
            }
            background: Item {}
        }

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 12

            // Title badge
            RowLayout {
                Layout.fillWidth: true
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

            SectionHeader { title: "ASSET" }
            PropRow { label: "Name"; value: viewer.hasModel ? viewer.modelName : "—" }
            PropRow { label: "Format"; value: viewer.formatLabel; mono: true }
            PropRow { label: "File Size"; value: viewer.fileSizeFormatted; mono: true }

            SectionHeader { title: "STRUCTURE" }
            PropRow { label: "Meshes"; value: String(viewer.meshCount); mono: true }
            PropRow { label: "Materials"; value: String(viewer.materialCount); mono: true }
            PropRow { label: "Textures"; value: String(viewer.textureCount); mono: true }

            SectionHeader { title: "BOUNDS" }
            PropRow { label: "Min (XYZ)"; value: viewer.boundsMinText; mono: true }
            PropRow { label: "Max (XYZ)"; value: viewer.boundsMaxText; mono: true }
            PropRow { label: "Dimensions"; value: viewer.dimensionsText; mono: true }

            // Textures summary cards
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: viewer.textureSummaries.length > 0

                SectionHeader { title: "TEXTURES" }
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

                SectionHeader { title: "WARNINGS"; titleColor: Theme.warn }
                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: warnCol.implicitHeight + 14
                    radius: Theme.radiusControl
                    color: "#22f0b04c"
                    border.color: "#55f0b04c"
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

                SectionHeader { title: "RECENT FILES" }
                Repeater {
                    model: viewer.recentFiles
                    StudioButton {
                        Layout.fillWidth: true
                        implicitHeight: 26
                        variant: "ghost"
                        horizontalPadding: 8
                        tip: modelData
                        onClicked: viewer.openModel(modelData)
                        contentItem: Text {
                            text: modelData.split(/[\\/]/).pop()
                            color: parent.hovered ? "#ffffff" : "#b7d4ff"
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.sizeSmall
                            elide: Text.ElideMiddle
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignLeft
                        }
                    }
                }
            }

            Item { Layout.fillHeight: true }
        }
    }
}
