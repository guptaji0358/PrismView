import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PrismView 1.0

// Mesh converter window, styled like the viewer: dark bento islands, lime accent, mono labels.
// Input: drop a model or click the zone (format is auto-detected). Output: next to the input by default;
// format chosen from chips. Convert writes the file.
Window {
    id: converterWindow
    width: 560
    height: 400
    minimumWidth: 480
    minimumHeight: 360
    title: "Convert 3D Model"
    color: Theme.bg
    flags: Qt.Dialog

    // Formats the built-in engine can read and write (see MeshConverter.h).
    readonly property var readableExts: ["obj", "stl", "ply", "gltf", "glb", "fbx"]
    readonly property var writeFormats: [
        { label: "OBJ", ext: "obj", filter: "Wavefront OBJ (*.obj)" },
        { label: "STL", ext: "stl", filter: "Binary STL (*.stl)" },
        { label: "PLY", ext: "ply", filter: "Binary PLY (*.ply)" },
        { label: "GLB", ext: "glb", filter: "glTF Binary (*.glb)" }
    ]

    property string inputUrl: ""
    property string outputUrl: ""
    property int outputIndex: 0
    property string statusText: ""
    property bool statusIsError: false

    readonly property string inputExt: extOf(inputUrl)
    readonly property bool inputSupported: inputUrl !== "" && readableExts.indexOf(inputExt) >= 0
    readonly property bool canConvert: inputSupported && outputUrl !== ""

    function extOf(path) {
        const m = path.match(/\.([^.\/\\]+)$/)
        return m ? m[1].toLowerCase() : ""
    }

    function stripFileUrl(u) {
        return u.replace(/^file:\/\/\//, "")
    }

    function fileName(u) {
        const p = stripFileUrl(u)
        return p.substring(p.lastIndexOf("/") + 1)
    }

    function setStatus(msg, isError) {
        statusText = msg
        statusIsError = isError
    }

    function outputWithFormat(path, index) {
        return path.replace(/\.[^.\/\\]*$/, "") + "." + writeFormats[index].ext
    }

    // Input chosen (picked or dropped): detect format, default the output next to it.
    function applyInput(url) {
        inputUrl = url
        if (!inputSupported) {
            outputUrl = ""
            setStatus("Unsupported format ." + inputExt + ". Use OBJ, STL, PLY, glTF/GLB or FBX.", true)
            return
        }
        outputUrl = outputWithFormat(url, outputIndex)
        setStatus("", false)
    }

    function chooseFormat(index) {
        outputIndex = index
        if (outputUrl !== "")
            outputUrl = outputWithFormat(outputUrl, index)
    }

    FileDialog {
        id: inputDialog
        title: "Choose model to convert"
        nameFilters: [
            "Supported 3D Models (*.obj *.stl *.ply *.gltf *.glb *.fbx)",
            "Wavefront OBJ (*.obj)",
            "STL Mesh (*.stl)",
            "PLY Mesh (*.ply)",
            "glTF 2.0 (*.glb *.gltf)",
            "Autodesk FBX (*.fbx)",
            "All Files (*.*)"
        ]
        onAccepted: converterWindow.applyInput(selectedFile.toString())
    }

    FileDialog {
        id: outputDialog
        title: "Save converted model as"
        fileMode: FileDialog.SaveFile
        nameFilters: converterWindow.writeFormats.map(f => f.filter)
        onAccepted: {
            const picked = selectedFile.toString()
            const ext = converterWindow.extOf(picked)
            for (let i = 0; i < converterWindow.writeFormats.length; ++i) {
                if (converterWindow.writeFormats[i].ext === ext)
                    converterWindow.outputIndex = i
            }
            converterWindow.outputUrl = converterWindow.outputWithFormat(picked, converterWindow.outputIndex)
            converterWindow.setStatus("", false)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacingLg
        spacing: Theme.spacingMd

        // Header
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacingSm
            Rectangle {
                width: 6
                height: 22
                radius: 3
                color: Theme.accent
            }
            Label {
                text: "CONVERT"
                color: Theme.text
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeTitle
                font.bold: true
                font.letterSpacing: 2
            }
            Label {
                Layout.fillWidth: true
                text: "3D model formats"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeMicro
                elide: Text.ElideRight
            }
        }

        // Input drop zone: the main, most prominent element.
        Rectangle {
            id: dropZone
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 130
            radius: Theme.radiusPanel
            color: dropArea.containsDrag ? Theme.accentSoft : Theme.surfaceGlass
            border.width: 1
            border.color: dropArea.containsDrag || converterWindow.inputSupported ? Theme.accent : Theme.border

            Behavior on border.color { ColorAnimation { duration: Theme.normalMs } }
            Behavior on color { ColorAnimation { duration: Theme.normalMs } }

            DropArea {
                id: dropArea
                anchors.fill: parent
                onDropped: drop => {
                    if (drop.hasUrls && drop.urls.length > 0)
                        converterWindow.applyInput(drop.urls[0].toString())
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: inputDialog.open()
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - 40
                spacing: Theme.spacingSm

                // Format badge: shows the detected format once a file is chosen.
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    visible: converterWindow.inputExt !== ""
                    width: badgeText.implicitWidth + 20
                    height: 26
                    radius: Theme.radiusPill
                    color: converterWindow.inputSupported ? Theme.accent : Theme.dangerBg
                    Label {
                        id: badgeText
                        anchors.centerIn: parent
                        text: converterWindow.inputExt.toUpperCase()
                        color: converterWindow.inputSupported ? Theme.textOnAccent : Theme.dangerText
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMicro
                        font.bold: true
                    }
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: converterWindow.inputUrl === ""
                        ? "Drop a 3D model here"
                        : converterWindow.fileName(converterWindow.inputUrl)
                    color: converterWindow.inputUrl === "" ? Theme.text : Theme.text
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeBody
                    elide: Text.ElideMiddle
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: converterWindow.inputUrl === ""
                        ? "or click to browse · OBJ · STL · PLY · glTF · GLB · FBX"
                        : "click to choose another file"
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMicro
                    elide: Text.ElideRight
                }
            }
        }

        // Output island: folder/name plus format chips.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: outputCol.implicitHeight + 2 * Theme.spacingMd
            radius: Theme.radiusPanel
            color: Theme.surfaceGlass
            border.width: 1
            border.color: Theme.border

            ColumnLayout {
                id: outputCol
                anchors.fill: parent
                anchors.margins: Theme.spacingMd
                spacing: Theme.spacingSm

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingSm
                    Label {
                        text: "OUTPUT"
                        color: Theme.textDim
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMicro
                        font.letterSpacing: 1
                    }
                    Label {
                        Layout.fillWidth: true
                        text: converterWindow.outputUrl === "" ? "—" : converterWindow.stripFileUrl(converterWindow.outputUrl)
                        color: Theme.text
                        font.family: Theme.fontMono
                        font.pixelSize: Theme.sizeMicro
                        elide: Text.ElideMiddle
                    }
                    Rectangle {
                        width: browseLabel.implicitWidth + 18
                        height: 24
                        radius: Theme.radiusControl
                        color: browseArea.containsMouse ? Theme.surfaceHover : "transparent"
                        border.width: 1
                        border.color: browseArea.containsMouse ? Theme.borderStrong : Theme.border
                        Label {
                            id: browseLabel
                            anchors.centerIn: parent
                            text: "CHANGE"
                            color: Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.sizeMicro
                        }
                        MouseArea {
                            id: browseArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: outputDialog.open()
                        }
                    }
                }

                // Format chips
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: converterWindow.writeFormats
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            readonly property bool selected: converterWindow.outputIndex === index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            radius: Theme.radiusControl
                            color: selected ? Theme.accent : (chipArea.containsMouse ? Theme.surfaceHover : Theme.surfaceAlt)
                            border.width: 1
                            border.color: selected ? Theme.accent : Theme.border
                            Behavior on color { ColorAnimation { duration: Theme.fastMs } }

                            Label {
                                anchors.centerIn: parent
                                text: modelData.label
                                color: selected ? Theme.textOnAccent : Theme.textMuted
                                font.family: Theme.fontMono
                                font.pixelSize: Theme.sizeMicro
                                font.bold: selected
                                font.letterSpacing: 1
                            }
                            MouseArea {
                                id: chipArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: converterWindow.chooseFormat(index)
                            }
                        }
                    }
                }
            }
        }

        // Status line
        Label {
            Layout.fillWidth: true
            text: converterWindow.statusText !== "" ? converterWindow.statusText : converter.formatsText
            color: converterWindow.statusText === "" ? Theme.textDim : (converterWindow.statusIsError ? Theme.danger : Theme.accent)
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            wrapMode: Text.WordWrap
        }

        // Convert action
        Rectangle {
            id: convertBtn
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            radius: Theme.radiusControl
            color: !converterWindow.canConvert ? Theme.surfaceAlt
                : (convertArea.pressed ? Theme.accentPressed : (convertArea.containsMouse ? Theme.accentHover : Theme.accent))
            opacity: converterWindow.canConvert ? 1 : 0.4
            Behavior on color { ColorAnimation { duration: Theme.fastMs } }

            Label {
                anchors.centerIn: parent
                text: "CONVERT TO " + converterWindow.writeFormats[converterWindow.outputIndex].label
                color: converterWindow.canConvert ? Theme.textOnAccent : Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeSmall
                font.bold: true
                font.letterSpacing: 1.5
            }
            MouseArea {
                id: convertArea
                anchors.fill: parent
                hoverEnabled: true
                enabled: converterWindow.canConvert
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    const err = converter.convert(converterWindow.inputUrl, converterWindow.outputUrl)
                    if (err === "")
                        converterWindow.setStatus("Saved: " + converterWindow.stripFileUrl(converterWindow.outputUrl), false)
                    else
                        converterWindow.setStatus(err, true)
                }
            }
        }
    }
}
