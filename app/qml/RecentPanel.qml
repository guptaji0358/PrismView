import QtQuick

// Recently opened models, newest first: file name over its folder.
FloatingPanel {
    id: panel
    required property var files
    // Tallest the panel may grow before the list scrolls.
    property real maxHeight: 440
    signal fileChosen(string path)
    signal clearRequested()

    readonly property int rowHeight: Math.round(44 * Theme.fontScale)
    readonly property int headerHeight: Math.round(40 * Theme.fontScale)
    readonly property real listHeight: files.length === 0
        ? rowHeight : files.length * (rowHeight + list.spacing) - list.spacing

    color: Theme.surface
    border.color: Theme.borderStrong
    width: Math.round(400 * Theme.fontScale)
    height: Math.min(maxHeight, headerHeight + listHeight + 13)

    // Keeps clicks and the wheel from reaching the model underneath.
    MouseArea { anchors.fill: parent; onWheel: (wheel) => wheel.accepted = true }

    Item {
        id: header
        anchors { top: parent.top; left: parent.left; right: parent.right; leftMargin: 14; rightMargin: 8 }
        height: panel.headerHeight

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "RECENT FILES"
            color: Theme.textMuted
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeMicro
            font.letterSpacing: 1.2
        }
        StudioButton {
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            text: "Clear list"
            iconName: "trash"
            implicitHeight: Math.round(26 * Theme.fontScale)
            visible: panel.files.length > 0
            onClicked: panel.clearRequested()
        }
    }
    Rectangle {
        anchors { top: header.bottom; left: parent.left; right: parent.right; leftMargin: 1; rightMargin: 1 }
        height: 1
        color: Theme.border
    }

    Text {
        anchors { top: header.bottom; left: parent.left; leftMargin: 14; topMargin: 16 }
        visible: panel.files.length === 0
        text: "Nothing opened yet."
        color: Theme.textDim
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeSmall
    }

    ListView {
        id: list
        anchors {
            top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right
            topMargin: 7; bottomMargin: 6; leftMargin: 6; rightMargin: 6
        }
        clip: true
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        model: panel.files
        delegate: Rectangle {
            id: row
            required property string modelData
            readonly property int slash: Math.max(modelData.lastIndexOf("/"), modelData.lastIndexOf("\\"))

            width: ListView.view.width
            height: panel.rowHeight
            radius: Theme.radiusControl
            color: rowArea.pressed ? Theme.surfacePressed
                                   : (rowArea.containsMouse ? Theme.surfaceHover : "transparent")

            StudioIcon {
                id: fileIcon
                anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
                name: "file"
                size: 16
                color: rowArea.containsMouse ? Theme.text : Theme.textMuted
            }
            Column {
                anchors {
                    left: fileIcon.right; leftMargin: 10; right: parent.right; rightMargin: 10
                    verticalCenter: parent.verticalCenter
                }
                spacing: 2
                Text {
                    width: parent.width
                    text: row.modelData.slice(row.slash + 1)
                    color: Theme.text
                    elide: Text.ElideMiddle
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeSmall
                }
                Text {
                    width: parent.width
                    text: row.modelData.slice(0, Math.max(0, row.slash))
                    color: Theme.textMuted
                    elide: Text.ElideMiddle
                    font.family: Theme.fontMono
                    font.pixelSize: Theme.sizeMicro
                }
            }
            MouseArea {
                id: rowArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: panel.fileChosen(row.modelData)
            }
        }
    }
}
