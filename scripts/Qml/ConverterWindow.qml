import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PrismView 1.0
import "FileIcons.js" as FileIcons

// Mesh converter window, styled like the viewer: dark bento islands, lime accent, mono labels.
// Input: drop a model or click the zone (format is auto-detected). Output: next to the input by default;
// format chosen from chips. Convert writes the file.
Window {
    id: converterWindow
    width: 700
    height: 640
    minimumWidth: 620
    minimumHeight: 600
    title: "Convert 3D Model"
    color: Theme.bg
    flags: Qt.Dialog

    // Formats the built-in engine can read and write (see MeshConverter.h).
    readonly property var readableExts: converter.readableExts
    // .blend, USD and Alembic need a Blender install; only that case opens the ask dialog.
    readonly property bool needsBlender: !converter.blenderAvailable && (converter.blenderExts.indexOf(inputExt) >= 0
        || (!allFormats && writeFormats[outputIndex].blender === true))
    readonly property var writeFormats: [
        { label: "OBJ", ext: "obj", filter: "Wavefront OBJ (*.obj)" },
        { label: "STL", ext: "stl", filter: "Binary STL (*.stl)" },
        { label: "PLY", ext: "ply", filter: "Binary PLY (*.ply)" },
        { label: "GLB", ext: "glb", filter: "glTF Binary (*.glb)" },
        { label: "GLTF", ext: "gltf", filter: "glTF (*.gltf)" },
        { label: "FBX", ext: "fbx", filter: "Autodesk FBX (*.fbx)" },
        { label: "DAE", ext: "dae", filter: "Collada (*.dae)" },
        { label: "3DS", ext: "3ds", filter: "3D Studio (*.3ds)" },
        { label: "3MF", ext: "3mf", filter: "3D Manufacturing (*.3mf)" },
        { label: "X3D", ext: "x3d", filter: "X3D (*.x3d)" },
        { label: "X", ext: "x", filter: "X (*.x)" },
        { label: "OFF", ext: "off", filter: "OFF (*.off)" },
        { label: "AC", ext: "ac", filter: "AC (*.ac)" },
        { label: "AMF", ext: "amf", filter: "AMF (*.amf)" },
        { label: "ASE", ext: "ase", filter: "ASE (*.ase)" },
        { label: "B3D", ext: "b3d", filter: "B3D (*.b3d)" },
        { label: "COB", ext: "cob", filter: "COB (*.cob)" },
        { label: "DXF", ext: "dxf", filter: "DXF (*.dxf)" },
        { label: "HMP", ext: "hmp", filter: "HMP (*.hmp)" },
        { label: "IFC", ext: "ifc", filter: "IFC (*.ifc)" },
        { label: "IQM", ext: "iqm", filter: "IQM (*.iqm)" },
        { label: "IRR", ext: "irr", filter: "IRR (*.irr)" },
        { label: "IRRMESH", ext: "irrmesh", filter: "IRRMESH (*.irrmesh)" },
        { label: "LWO", ext: "lwo", filter: "LWO (*.lwo)" },
        { label: "LWS", ext: "lws", filter: "LWS (*.lws)" },
        { label: "MD2", ext: "md2", filter: "MD2 (*.md2)" },
        { label: "MD3", ext: "md3", filter: "MD3 (*.md3)" },
        { label: "MD5MESH", ext: "md5mesh", filter: "MD5MESH (*.md5mesh)" },
        { label: "MDC", ext: "mdc", filter: "MDC (*.mdc)" },
        { label: "MDL", ext: "mdl", filter: "MDL (*.mdl)" },
        { label: "MS3D", ext: "ms3d", filter: "MS3D (*.ms3d)" },
        { label: "NDO", ext: "ndo", filter: "NDO (*.ndo)" },
        { label: "NFF", ext: "nff", filter: "NFF (*.nff)" },
        { label: "PMX", ext: "pmx", filter: "PMX (*.pmx)" },
        { label: "Q3O", ext: "q3o", filter: "Q3O (*.q3o)" },
        { label: "Q3S", ext: "q3s", filter: "Q3S (*.q3s)" },
        { label: "SIB", ext: "sib", filter: "SIB (*.sib)" },
        { label: "SMD", ext: "smd", filter: "SMD (*.smd)" },
        { label: "TER", ext: "ter", filter: "TER (*.ter)" },
        { label: "XGL", ext: "xgl", filter: "XGL (*.xgl)" },
        { label: "ZGL", ext: "zgl", filter: "ZGL (*.zgl)" },
        { label: "USD", ext: "usd", filter: "USD (*.usd *.usda *.usdc)", blender: true },
        { label: "USDZ", ext: "usdz", filter: "USDZ (*.usdz)", blender: true },
        { label: "ABC", ext: "abc", filter: "Alembic (*.abc)", blender: true },
        { label: "BLEND", ext: "blend", filter: "Blender Scene (*.blend)", blender: true }
    ]

    property string inputUrl: ""
    property string outputUrl: ""
    property int outputIndex: 0
    property string statusText: ""
    property bool statusIsError: false

    readonly property string inputExt: extOf(inputUrl)
    readonly property bool inputSupported: inputUrl !== "" && readableExts.indexOf(inputExt) >= 0
    // "ALL" chip: write every format into "<name>-models/" next to the input.
    property bool allFormats: false
    readonly property bool canConvert: inputSupported && (allFormats || outputUrl !== "")
    // Parent folder chosen with CHANGE in ALL mode; empty means next to the input.
    property string allFormatsDir: ""
    readonly property string allFormatsFolder: inputUrl === "" ? ""
        : (allFormatsDir !== "" ? stripFileUrl(allFormatsDir) : stripFileUrl(inputUrl).replace(/[\/\\][^\/\\]*$/, ""))
            + "/" + fileName(inputUrl).replace(/\.[^.\/\\]*$/, "") + "-models"

    function extOf(path) {
        const m = path.match(/\.([^.\/\\]+)$/)
        return m ? m[1].toLowerCase() : ""
    }

    // Text for display only. A URL keeps "#" and "%" encoded; a plain path is left as it is.
    function stripFileUrl(u) {
        return u.startsWith("file:") ? decodeURIComponent(u.replace(/^file:\/\/\//, "")) : u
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
            setStatus("Unsupported format ." + inputExt + ". See the file dialog for the supported formats.", true)
            return
        }
        outputUrl = outputWithFormat(url, outputIndex)
        setStatus("", false)
    }

    // Runs the conversion, or asks for Blender first when a .blend needs it.
    // Runs the conversion on a worker thread; the result arrives in converter.finished.
    function runConvert(replace) {
        if (converter.busy)
            return
        if (needsBlender) {
            blenderAsk.open()
            return
        }
        if (replace !== true) {
            const existing = converter.existingOutputs(inputUrl, allFormats ? allFormatsDir : outputUrl, allFormats)
            if (existing.length > 0) {
                replaceAsk.files = existing.join(", ")
                replaceAsk.open()
                return
            }
        }
        const err = allFormats ? converter.startConvertAll(inputUrl, allFormatsDir) : converter.startConvert(inputUrl, outputUrl)
        if (err !== "")
            setStatus(err, true)
        else
            setStatus("Converting…", false)
    }

    Connections {
        target: converter
        function onFinished(error, outputPath) {
            if (error === "")
                converterWindow.setStatus("Saved: " + converterWindow.stripFileUrl(outputPath), false)
            else
                converterWindow.setStatus(error, true)
        }
    }

    function hasIcon(ext) {
        return FileIcons.has(ext)
    }

    function chooseFormat(index) {
        outputIndex = index
        if (outputUrl !== "")
            outputUrl = outputWithFormat(outputUrl, index)
    }

    FileDialog {
        id: inputDialog
        title: "Choose model to convert"
        nameFilters: converter.openNameFilters
        onAccepted: converterWindow.applyInput(selectedFile.toString())
    }

    // ALL mode: CHANGE picks the folder that receives the "<name>-models" folder.
    FolderDialog {
        id: allFolderDialog
        title: "Choose folder for all formats"
        onAccepted: {
            // Kept as a URL: the converter decodes it, so folders with "#" or "%" stay correct.
            converterWindow.allFormatsDir = selectedFolder.toString()
            converterWindow.setStatus("", false)
        }
    }

    // Asks the user for blender.exe when a .blend is chosen and Blender is not found.
    FileDialog {
        id: blenderDialog
        title: "Locate blender.exe"
        nameFilters: ["Blender executable (blender.exe)", "All Files (*.*)"]
        onAccepted: {
            const reason = converter.setBlenderPath(selectedFile.toString())
            if (reason !== "") {
                converterWindow.setStatus(reason, true)
                return
            }
            converterWindow.runConvert()
        }
    }

    Dialog {
        id: blenderAsk
        parent: Overlay.overlay
        width: 400
        modal: true
        title: "Blender is needed for ." + (converter.blenderExts.indexOf(converterWindow.inputExt) >= 0
            ? converterWindow.inputExt : converterWindow.writeFormats[converterWindow.outputIndex].ext) + " files"
        standardButtons: Dialog.Ok | Dialog.Cancel
        Component.onCompleted: standardButton(Dialog.Ok).text = "Locate blender.exe"
        onAccepted: blenderDialog.open()
        Label {
            width: 360
            wrapMode: Text.WordWrap
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            text: "PrismView needs Blender only for .blend, USD and Alembic. For this conversion, "
                + "point PrismView at a Blender install, or cancel and convert a different format."
        }
    }

    Dialog {
        id: replaceAsk
        property string files: ""
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: 400
        modal: true
        title: "Replace existing file?"
        standardButtons: Dialog.Yes | Dialog.Cancel
        Component.onCompleted: standardButton(Dialog.Yes).text = "Replace"
        onAccepted: converterWindow.runConvert(true)
        Label {
            width: 360
            wrapMode: Text.WordWrap
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            text: "Already there: " + replaceAsk.files
        }
    }

    FileDialog {
        id: outputDialog
        title: "Save converted model as"
        fileMode: FileDialog.SaveFile
        nameFilters: converterWindow.writeFormats.map(f => f.filter)
        onAccepted: {
            const picked = selectedFile.toString()
            let ext = converterWindow.extOf(picked)
            // .usda and .usdc belong to the USD chip and keep the typed name.
            if (ext === "usda" || ext === "usdc") {
                converterWindow.outputIndex = converterWindow.writeFormats.findIndex(f => f.ext === "usd")
                converterWindow.outputUrl = picked
                converterWindow.setStatus("", false)
                return
            }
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

                // File-type icon: the same .ico registered for file associations.
                Image {
                    Layout.alignment: Qt.AlignHCenter
                    visible: converterWindow.inputSupported && converterWindow.hasIcon(converterWindow.inputExt)
                    source: visible ? "image://fileicon/" + converterWindow.inputExt : ""
                    sourceSize.width: 72
                    sourceSize.height: 72
                    width: 72
                    height: 72
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    asynchronous: true
                }

                // Format badge: shows the detected format once a file is chosen.
                Rectangle {
                    Layout.alignment: Qt.AlignHCenter
                    visible: converterWindow.inputExt !== ""
                    width: badgeRow.implicitWidth + 20
                    height: 30
                    radius: Theme.radiusPill
                    color: converterWindow.inputSupported ? Theme.accent : Theme.dangerBg
                    Row {
                        id: badgeRow
                        anchors.centerIn: parent
                        spacing: 6
                        Image {
                            visible: converterWindow.inputSupported && converterWindow.hasIcon(converterWindow.inputExt)
                            source: visible ? "image://fileicon/" + converterWindow.inputExt : ""
                            sourceSize.width: 24
                            sourceSize.height: 24
                            width: 24
                            height: 24
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Label {
                            id: badgeText
                            text: converterWindow.inputExt.toUpperCase()
                            color: converterWindow.inputSupported ? Theme.textOnAccent : Theme.dangerText
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.sizeMicro
                            font.bold: true
                        }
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
                        ? "or click to browse · OBJ · STL · glTF · FBX · BLEND and more"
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
                        text: converterWindow.allFormats
                            ? (converterWindow.allFormatsFolder === "" ? "—" : converterWindow.allFormatsFolder + "/  (all formats)")
                            : (converterWindow.outputUrl === "" ? "—" : converterWindow.stripFileUrl(converterWindow.outputUrl))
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
                            onClicked: converterWindow.allFormats ? allFolderDialog.open() : outputDialog.open()
                        }
                    }
                }

                // Format chips; there are more than fit, so the grid scrolls.
                ScrollView {
                    id: chipScroll
                    Layout.fillWidth: true
                    Layout.preferredHeight: 154
                    clip: true
                    contentWidth: availableWidth
                    ScrollBar.vertical.policy: ScrollBar.AlwaysOn
                GridLayout {
                    width: chipScroll.availableWidth
                    columns: 5
                    columnSpacing: 6
                    rowSpacing: 6
                    Repeater {
                        model: converterWindow.writeFormats
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            readonly property bool selected: !converterWindow.allFormats && converterWindow.outputIndex === index
                            Layout.fillWidth: true
                            Layout.preferredHeight: 34
                            radius: Theme.radiusControl
                            color: selected ? Theme.accent : (chipArea.containsMouse ? Theme.surfaceHover : Theme.surfaceAlt)
                            border.width: 1
                            border.color: selected ? Theme.accent : Theme.border
                            Behavior on color { ColorAnimation { duration: Theme.fastMs } }

                            Row {
                                anchors.centerIn: parent
                                spacing: 6
                                Image {
                                    visible: converterWindow.hasIcon(modelData.ext)
                                    source: visible ? "image://fileicon/" + modelData.ext : ""
                                    sourceSize.width: 32
                                    sourceSize.height: 32
                                    width: 32
                                    height: 32
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Label {
                                    text: modelData.label
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: selected ? Theme.textOnAccent : Theme.textMuted
                                    font.family: Theme.fontMono
                                    font.pixelSize: Theme.sizeMicro
                                    font.bold: selected
                                    font.letterSpacing: 1
                                }
                            }
                            MouseArea {
                                id: chipArea
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    converterWindow.allFormats = false
                                    converterWindow.chooseFormat(index)
                                }
                            }
                        }
                    }

                    // All formats: writes every format into "<name>-models/".
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 34
                        radius: Theme.radiusControl
                        readonly property bool selected: converterWindow.allFormats
                        color: selected ? Theme.accent : (allArea.containsMouse ? Theme.surfaceHover : Theme.surfaceAlt)
                        border.width: 1
                        border.color: selected ? Theme.accent : Theme.border
                        Behavior on color { ColorAnimation { duration: Theme.fastMs } }
                        Label {
                            anchors.centerIn: parent
                            text: "ALL"
                            color: parent.selected ? Theme.textOnAccent : Theme.textMuted
                            font.family: Theme.fontMono
                            font.pixelSize: Theme.sizeMicro
                            font.bold: parent.selected
                            font.letterSpacing: 1
                        }
                        MouseArea {
                            id: allArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: converterWindow.allFormats = true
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
                visible: !converter.busy
                text: converterWindow.allFormats
                    ? "CONVERT TO ALL FORMATS"
                    : "CONVERT TO " + converterWindow.writeFormats[converterWindow.outputIndex].label
                color: converterWindow.canConvert ? Theme.textOnAccent : Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeSmall
                font.bold: true
                font.letterSpacing: 1.5
            }

            // Progress while converting: stage text and a bar over the step count.
            ColumnLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 6
                anchors.bottomMargin: 6
                visible: converter.busy
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: "STEP " + converter.step + " OF " + converter.stepCount + " · " + converter.stage
                    color: Theme.textOnAccent
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMicro
                    font.bold: true
                    elide: Text.ElideMiddle
                }
                ProgressBar {
                    id: convertProgress
                    Layout.fillWidth: true
                    from: 0
                    to: converter.stepCount
                    value: converter.step - 0.5
                    Behavior on value { NumberAnimation { duration: Theme.normalMs; easing.type: Easing.OutCubic } }
                    background: Rectangle {
                        implicitHeight: 6
                        radius: 3
                        color: Theme.textOnAccent
                        opacity: 0.25
                    }
                    contentItem: Item {
                        implicitHeight: 6
                        clip: true
                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            radius: 3
                            color: Theme.textOnAccent
                            width: convertProgress.visualPosition * parent.width
                        }
                        // Moving highlight: shows work is still running inside a long step.
                        Rectangle {
                            id: sheen
                            width: parent.width * 0.25
                            height: parent.height
                            radius: 3
                            color: Theme.surfaceGlass
                            opacity: 0.45
                            y: 0
                            x: -width
                            SequentialAnimation on x {
                                running: converter.busy
                                loops: Animation.Infinite
                                NumberAnimation { from: -sheen.width; to: convertProgress.width; duration: 1300; easing.type: Easing.InOutQuad }
                            }
                        }
                    }
                }
            }

            MouseArea {
                id: convertArea
                anchors.fill: parent
                hoverEnabled: true
                enabled: converterWindow.canConvert && !converter.busy
                cursorShape: Qt.PointingHandCursor
                onClicked: converterWindow.runConvert()
            }
        }

        StudioButton {
            Layout.alignment: Qt.AlignHCenter
            visible: converter.busy
            variant: "surface"
            text: "CANCEL"
            tip: "Stops a Blender step at once, otherwise before the next format"
            onClicked: converter.cancel()
        }
    }
}
