import QtQuick

// Empty state: a monolith card with a neon wire emblem and two square actions.
Rectangle {
    id: card
    property bool dragActive: false
    signal openRequested()

    width: 390
    // Grows with the text size: content height plus top/bottom insets and the button row.
    height: Math.max(262, stack.implicitHeight + 110)
    radius: Theme.radiusPanel
    color: dragActive ? Theme.scrimActive : Theme.overlayScrim
    border.color: dragActive ? Theme.accent : Theme.borderStrong
    border.width: dragActive ? 2 : 1

    Column {
        id: stack
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 28
        spacing: 12
        width: parent.width - 56

        // Neon diamond emblem: outlined square rotated 45 degrees.
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 56
            height: 56
            Rectangle {
                anchors.centerIn: parent
                width: 30
                height: 30
                rotation: 45
                color: "transparent"
                border.color: Theme.accent
                border.width: 2
            }
            Rectangle { anchors.centerIn: parent; width: 6; height: 6; color: Theme.accent }
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "DROP A MODEL"
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeHeading
            font.weight: Font.Black
            font.letterSpacing: 1.5
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "GLB · glTF 2.0 · FBX · OBJ · STL · PLY\nRead-only studio inspection with PBR lighting and animation."
            color: Theme.textMuted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeSmall
            lineHeight: 1.3
        }
    }

    Row {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 26
        spacing: 8

        StudioButton {
            text: "Open model"
            iconName: "open"
            variant: "accent"
            implicitHeight: 32
            onClicked: card.openRequested()
        }
        StudioButton {
            text: "Sample cube"
            iconName: "cube"
            variant: "surface"
            implicitHeight: 32
            onClicked: viewer.loadReferenceCube()
        }
    }
}
