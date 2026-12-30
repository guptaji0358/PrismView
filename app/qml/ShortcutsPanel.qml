import QtQuick

// Lists every keyboard shortcut as [keys, what it does].
FloatingPanel {
    id: panel
    required property var rows

    width: Math.round(380 * Theme.fontScale)

    // Keeps clicks and the wheel from reaching the model underneath.
    MouseArea { anchors.fill: parent; onWheel: (wheel) => wheel.accepted = true }

    Text {
        id: heading
        anchors { top: parent.top; left: parent.left; margins: 12 }
        text: "KEYBOARD SHORTCUTS"
        color: Theme.textMuted
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMicro
        font.letterSpacing: 1.2
    }
    ListView {
        anchors {
            top: heading.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
            margins: 12; topMargin: 8
        }
        clip: true
        spacing: 3
        boundsBehavior: Flickable.StopAtBounds
        model: panel.rows
        delegate: Row {
            required property var modelData
            width: ListView.view.width
            spacing: 8
            Text {
                width: Math.round(104 * Theme.fontScale)
                text: modelData[0]
                color: Theme.text
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeSmall
                font.weight: Font.Bold
            }
            Text {
                width: parent.width - Math.round(104 * Theme.fontScale) - 8
                text: modelData[1]
                color: Theme.textMuted
                elide: Text.ElideRight
                font.family: Theme.fontMono
                font.pixelSize: Theme.sizeSmall
            }
        }
    }
}
