import QtQuick

// Obsidian title strip: heavy wordmark, mono model readout, square window keys.
Rectangle {
    id: bar
    required property var targetWindow
    required property var actions
    required property var actionHost

    signal actionTriggered(string actionId)

    function confirm(actionId) { titleActions.confirm(actionId) }

    implicitHeight: Theme.titleBarHeight
    color: Theme.bg

    // Drag anywhere on the empty strip to move the frameless window.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onPressed: if (bar.targetWindow.visibility !== Window.FullScreen) bar.targetWindow.startSystemMove()
        onDoubleClicked: {
            if (bar.targetWindow.visibility === Window.FullScreen) return
            if (bar.targetWindow.visibility === Window.Maximized) bar.targetWindow.showNormal()
            else bar.targetWindow.showMaximized()
        }
    }

    // Keeps presses on a disabled action button from moving the window.
    MouseArea { anchors.fill: leftRow }

    Row {
        id: leftRow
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
        TitleActions {
            id: titleActions
            anchors.verticalCenter: parent.verticalCenter
            actions: bar.actions
            host: bar.actionHost
            onTriggered: (actionId) => bar.actionTriggered(actionId)
        }
    }

    // Centred on the window, but never over the buttons on either side.
    Row {
        id: nameRow
        readonly property real minX: leftRow.x + leftRow.width + 12
        readonly property real maxRight: windowKeys.x - 12
        x: Math.max(minX, Math.min((bar.width - width) / 2, maxRight - width))
        anchors.verticalCenter: parent.verticalCenter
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
            width: Math.max(0, Math.min(implicitWidth, nameRow.maxRight - nameRow.minX - 26))
        }
    }

    Row {
        id: windowKeys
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

    // Hover label for the action buttons; drawn just below the bar.
    Rectangle {
        readonly property Item target: titleActions.hoveredButton
        visible: target !== null
        x: {
            if (!target) return 0
            const centre = target.mapToItem(bar, target.width / 2, 0).x
            return Math.max(6, Math.min(centre - width / 2, bar.width - width - 6))
        }
        y: bar.height + 2
        width: tipText.implicitWidth + 16
        height: tipText.implicitHeight + 10
        radius: Theme.radiusSmall
        color: Theme.surfaceAlt
        border.color: Theme.borderStrong
        Text {
            id: tipText
            anchors.centerIn: parent
            text: titleActions.hoveredTip
            color: Theme.text
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
        }
    }
}
