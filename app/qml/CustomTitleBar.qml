import QtQuick

// Obsidian title strip: heavy wordmark, mono model readout, square window keys.
Rectangle {
    id: bar
    required property var targetWindow
    property bool inspectorOpen: true

    signal openRequested()
    signal toggleInspector()

    implicitHeight: Theme.titleBarHeight
    color: Theme.bg

    // Drag anywhere on the empty strip to move the frameless window.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onPressed: bar.targetWindow.startSystemMove()
        onDoubleClicked: bar.targetWindow.visibility === Window.Maximized
            ? bar.targetWindow.showNormal() : bar.targetWindow.showMaximized()
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 14

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "PRISM"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(15 * Theme.fontScale)
            font.weight: Font.Black
            font.letterSpacing: 2
        }
        Rectangle { width: 1; height: 14; color: Theme.borderStrong; anchors.verticalCenter: parent.verticalCenter }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "VIEW"
            color: Theme.accent
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(15 * Theme.fontScale)
            font.weight: Font.Black
            font.letterSpacing: 2
        }
    }

    Row {
        anchors.centerIn: parent
        spacing: 8

        // Same icon Explorer shows for this file type (registered via DefaultIcon).
        Image {
            readonly property string ext: viewer.hasModel
                ? viewer.modelPath.split(".").pop().toLowerCase() : ""
            anchors.verticalCenter: parent.verticalCenter
            visible: ["obj", "stl", "gltf", "glb", "fbx", "blend"].indexOf(ext) >= 0
            source: visible ? "image://fileicon/" + ext : ""
            sourceSize.width: 36
            sourceSize.height: 36
            width: 18
            height: 18
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: viewer.hasModel ? viewer.modelName.toUpperCase() : "NO MODEL"
            color: viewer.hasModel ? Theme.textMuted : Theme.textDim
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 1.2
            elide: Text.ElideMiddle
            width: Math.min(implicitWidth, bar.width * 0.6)
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        // Brutalist key: square glyph, accent fill when active.
        component BarKey: Rectangle {
            id: key
            property string kind: "min"
            signal activated()
            width: 42
            height: bar.height - 8
            radius: Theme.radiusSmall
            color: kind === "close"
                   ? (ka.pressed ? Theme.danger : (ka.containsMouse ? Theme.danger : "transparent"))
                   : (ka.pressed ? Theme.surfacePressed : (ka.containsMouse ? Theme.surfaceHover : "transparent"))
            readonly property color glyph: (kind === "close" && ka.containsMouse) ? Theme.textOnAccent : Theme.text

            Rectangle { visible: key.kind === "min"; anchors.centerIn: parent; width: 10; height: 1.5; color: key.glyph }
            Rectangle { visible: key.kind === "max"; anchors.centerIn: parent; width: 9; height: 9; color: "transparent"; border.color: key.glyph; border.width: 1.2 }
            Rectangle { visible: key.kind === "close"; anchors.centerIn: parent; width: 12; height: 1.5; rotation: 45; color: key.glyph }
            Rectangle { visible: key.kind === "close"; anchors.centerIn: parent; width: 12; height: 1.5; rotation: -45; color: key.glyph }

            MouseArea {
                id: ka
                anchors.fill: parent
                hoverEnabled: true
                onClicked: key.activated()
            }
        }

        BarKey {
            kind: "min"
            onActivated: bar.targetWindow.showMinimized()
        }
        BarKey {
            kind: "max"
            onActivated: bar.targetWindow.visibility === Window.Maximized
                ? bar.targetWindow.showNormal() : bar.targetWindow.showMaximized()
        }
        BarKey {
            kind: "close"
            onActivated: Qt.quit()
        }
    }
}
