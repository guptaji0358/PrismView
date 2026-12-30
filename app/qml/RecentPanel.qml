import QtQuick

// Recently opened models, newest first.
FloatingPanel {
    id: panel
    required property var files
    signal fileChosen(string path)
    signal clearRequested()

    width: Math.round(300 * Theme.fontScale)
    height: Math.min(380, heading.height + clearButton.height + Math.max(20, list.contentHeight) + 44)

    // Keeps clicks and the wheel from reaching the model underneath.
    MouseArea { anchors.fill: parent; onWheel: (wheel) => wheel.accepted = true }

    Text {
        id: heading
        anchors { top: parent.top; left: parent.left; margins: 12 }
        text: "RECENT FILES"
        color: Theme.textMuted
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeMicro
        font.letterSpacing: 1.2
    }
    Text {
        anchors { top: heading.bottom; left: parent.left; topMargin: 8; leftMargin: 12 }
        visible: panel.files.length === 0
        text: "Nothing opened yet."
        color: Theme.textDim
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeSmall
    }
    ListView {
        id: list
        anchors {
            top: heading.bottom; bottom: clearButton.top; left: parent.left; right: parent.right
            margins: 12; topMargin: 8; bottomMargin: 8
        }
        clip: true
        spacing: 4
        boundsBehavior: Flickable.StopAtBounds
        model: panel.files
        delegate: StudioButton {
            required property string modelData
            width: ListView.view.width
            text: modelData.split(/[\\/]/).slice(-2).reverse().join("  ·  ")
            iconName: "file"
            variant: "surface"
            onClicked: panel.fileChosen(modelData)
        }
    }
    StudioButton {
        id: clearButton
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right; margins: 12 }
        text: "Clear list"
        iconName: "trash"
        enabled: panel.files.length > 0
        onClicked: panel.clearRequested()
    }
}
