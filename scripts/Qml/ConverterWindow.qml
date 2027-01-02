import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PrismView 1.0
import "FileIcons.js" as FileIcons

// Mesh converter window, styled like the viewer.
// Input: drop a model or click the card (format is auto-detected). Output: next to the input by default;
// format chosen from chips (all listed). Convert writes the file.
Window {
    id: converterWindow
    width: 1010
    height: 660
    minimumWidth: 970
    minimumHeight: 640
    title: "Convert 3D Model"
    color: Theme.bg
    flags: Qt.Dialog | Qt.FramelessWindowHint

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

    StudioDialog {
        id: blenderAsk
        title: "Blender is needed for ." + (converter.blenderExts.indexOf(converterWindow.inputExt) >= 0
            ? converterWindow.inputExt : converterWindow.writeFormats[converterWindow.outputIndex].ext) + " files"
        acceptText: "Locate blender.exe"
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

    StudioDialog {
        id: replaceAsk
        property string files: ""
        title: "Replace existing file?"
        acceptText: "Replace"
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

    // Own title bar in place of the system one: drag to move, square close key.
    Item {
        id: titleStrip
        width: parent.width
        height: Theme.titleBarHeight

        MouseArea {
            anchors.fill: parent
            onPressed: converterWindow.startSystemMove()
        }
        Rectangle {
            id: titleMark
            x: Theme.spacingXl
            anchors.verticalCenter: parent.verticalCenter
            width: 4
            height: 18
            radius: 2
            color: Theme.accent
        }
        Label {
            anchors.left: titleMark.right
            anchors.leftMargin: Theme.spacingSm
            anchors.verticalCenter: parent.verticalCenter
            text: "CONVERT"
            color: Theme.text
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeTitle
            font.bold: true
            font.letterSpacing: 2
        }
        Rectangle {
            anchors.right: parent.right
            anchors.rightMargin: 6
            anchors.verticalCenter: parent.verticalCenter
            width: 42
            height: parent.height - 8
            radius: Theme.radiusSmall
            color: closeArea.containsMouse ? Theme.danger : "transparent"
            readonly property color glyph: closeArea.containsMouse ? Theme.textOnAccent : Theme.text
            Rectangle { anchors.centerIn: parent; width: 12; height: 1.5; rotation: 45; color: parent.glyph }
            Rectangle { anchors.centerIn: parent; width: 12; height: 1.5; rotation: -45; color: parent.glyph }
            MouseArea {
                id: closeArea
                anchors.fill: parent
                hoverEnabled: true
                onClicked: converterWindow.close()
            }
        }
        Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacingXl
        anchors.topMargin: titleStrip.height + Theme.spacingLg
        spacing: Theme.spacingLg

        // Input: one compact card that is both the drop target and the browse button.
        Rectangle {
            id: dropZone
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            enabled: !converter.busy
            radius: Theme.radiusPanel
            color: dropArea.containsDrag ? Theme.accentSoft
                : (inputArea.containsMouse ? Theme.surfaceHover : Theme.surfaceAlt)
            border.width: 1
            border.color: dropArea.containsDrag ? Theme.accent
                : (converterWindow.inputUrl !== "" && !converterWindow.inputSupported ? Theme.danger : Theme.border)
            Behavior on color { ColorAnimation { duration: Theme.fastMs } }

            DropArea {
                id: dropArea
                anchors.fill: parent
                onDropped: drop => {
                    if (drop.hasUrls && drop.urls.length > 0)
                        converterWindow.applyInput(drop.urls[0].toString())
                }
            }

            MouseArea {
                id: inputArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: inputDialog.open()
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: Theme.spacingLg
                anchors.rightMargin: Theme.spacingLg
                spacing: Theme.spacingMd

                // File-type icon: the same .ico registered for file associations.
                Image {
                    readonly property bool shown: converterWindow.inputSupported && converterWindow.hasIcon(converterWindow.inputExt)
                    visible: shown
                    source: shown ? "image://fileicon/" + converterWindow.inputExt : ""
                    sourceSize.width: 48
                    sourceSize.height: 48
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 48
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spacingXs
                    Label {
                        Layout.fillWidth: true
                        text: converterWindow.inputUrl === ""
                            ? "Drop a 3D model here"
                            : converterWindow.fileName(converterWindow.inputUrl)
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.sizeBody
                        elide: Text.ElideMiddle
                    }
                    Label {
                        Layout.fillWidth: true
                        text: converterWindow.inputUrl === ""
                            ? "or click to browse"
                            : (converterWindow.inputSupported
                                ? converterWindow.inputExt.toUpperCase() + " · click to change"
                                : "Not a supported format · click to change")
                        color: Theme.textMuted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.sizeMicro
                        elide: Text.ElideRight
                    }
                }
            }
        }

        // Format: one chip per writable format.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            enabled: !converter.busy
            spacing: Theme.spacingSm

            Label {
                text: "CONVERT TO"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeMicro
                font.letterSpacing: 1
            }

            ScrollView {
                id: chipScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                GridLayout {
                    // Leaves room for the scroll bar if the window is made short.
                    width: chipScroll.availableWidth - Theme.spacingMd
                    id: chipGrid
                    columns: 6
                    uniformCellWidths: true
                    columnSpacing: Theme.spacingSm
                    rowSpacing: Theme.spacingSm

                    Repeater {
                        model: converterWindow.writeFormats.length
                        delegate: StudioButton {
                            required property int index
                            Layout.fillWidth: true
                            implicitHeight: 32
                            variant: "surface"
                            horizontalPadding: 8
                            alignLeft: true
                            iconSize: 12
                            // No letter spacing, so IRRMESH and MD5MESH fit next to the icon.
                            font: Qt.font({ family: Theme.fontMono, pixelSize: Theme.sizeMicro })
                            text: converterWindow.writeFormats[index].label
                            // Same file-type icon as the input card.
                            imageSource: converterWindow.hasIcon(converterWindow.writeFormats[index].ext)
                                ? "image://fileicon/" + converterWindow.writeFormats[index].ext : ""
                            checked: !converterWindow.allFormats && converterWindow.outputIndex === index
                            onClicked: {
                                converterWindow.allFormats = false
                                converterWindow.chooseFormat(index)
                            }
                        }
                    }

                    // All formats: writes every format into "<name>-models/".
                    StudioButton {
                        Layout.fillWidth: true
                        // Fills the rest of the last format row.
                        Layout.columnSpan: chipGrid.columns - converterWindow.writeFormats.length % chipGrid.columns
                        implicitHeight: 32
                        variant: "surface"
                        text: "All formats"
                        checked: converterWindow.allFormats
                        onClicked: converterWindow.allFormats = true
                    }
                }
            }
        }

        // Output path
        RowLayout {
            Layout.fillWidth: true
            enabled: !converter.busy
            spacing: Theme.spacingSm
            Label {
                text: "SAVE TO"
                color: Theme.textMuted
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeMicro
                font.letterSpacing: 1
            }
            Label {
                Layout.fillWidth: true
                text: converterWindow.allFormats
                    ? (converterWindow.allFormatsFolder === "" ? "—" : converterWindow.allFormatsFolder + "/")
                    : (converterWindow.outputUrl === "" ? "—" : converterWindow.stripFileUrl(converterWindow.outputUrl))
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.sizeMicro
                elide: Text.ElideMiddle
            }
            StudioButton {
                text: "Change"
                variant: "surface"
                enabled: converterWindow.inputSupported
                onClicked: converterWindow.allFormats ? allFolderDialog.open() : outputDialog.open()
            }
        }

        // Result or error of the last run
        Label {
            Layout.fillWidth: true
            visible: !converter.busy && converterWindow.statusText !== ""
            text: converterWindow.statusText
            color: converterWindow.statusIsError ? Theme.danger : Theme.accentText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeMicro
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
        }

        StudioButton {
            Layout.fillWidth: true
            implicitHeight: 40
            visible: !converter.busy
            enabled: converterWindow.canConvert
            variant: "accent"
            text: converterWindow.allFormats
                ? "Convert to all formats"
                : "Convert to " + converterWindow.writeFormats[converterWindow.outputIndex].label
            onClicked: converterWindow.runConvert()
        }

        // Progress: takes the button's place while a conversion runs.
        ColumnLayout {
            Layout.fillWidth: true
            visible: converter.busy
            spacing: Theme.spacingSm

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spacingSm
                Label {
                    Layout.fillWidth: true
                    text: converter.stage
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.sizeMicro
                    elide: Text.ElideMiddle
                }
                Label {
                    text: converter.step + " / " + converter.stepCount
                    color: Theme.textMuted
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMicro
                }
                StudioButton {
                    text: converter.cancelling ? "Cancelling…" : "Cancel"
                    enabled: !converter.cancelling
                    variant: "surface"
                    tip: "Stops a Blender step at once, otherwise before the next format"
                    onClicked: converter.cancel()
                }
            }

            ProgressBar {
                id: convertProgress
                Layout.fillWidth: true
                padding: 0
                from: 0
                to: converter.stepCount
                value: Math.max(0, converter.step - 0.5)
                Behavior on value { NumberAnimation { duration: Theme.normalMs; easing.type: Easing.OutCubic } }
                background: Rectangle {
                    implicitHeight: 4
                    radius: 2
                    color: Theme.surfaceHover
                }
                contentItem: Item {
                    implicitHeight: 4
                    Rectangle {
                        width: convertProgress.visualPosition * parent.width
                        height: parent.height
                        radius: 2
                        color: Theme.accent
                        // Slow pulse: shows work is still running inside a long step.
                        SequentialAnimation on opacity {
                            running: converter.busy
                            loops: Animation.Infinite
                            NumberAnimation { from: 1; to: 0.55; duration: 700; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 0.55; to: 1; duration: 700; easing.type: Easing.InOutSine }
                        }
                    }
                }
            }
        }
    }

    // A frameless window has no system edges: border line plus a resize corner.
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 1
        border.color: Theme.borderStrong
    }
    MouseArea {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 14
        height: 14
        cursorShape: Qt.SizeFDiagCursor
        onPressed: converterWindow.startSystemResize(Qt.RightEdge | Qt.BottomEdge)
    }
}
