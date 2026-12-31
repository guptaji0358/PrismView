import QtQuick

// Error strip: square danger block with a mono label; click the glyph to dismiss.
Rectangle {
    id: toast
    property string message: ""
    signal dismissed()

    visible: message.length > 0
    implicitHeight: 40
    radius: Theme.radiusControl
    color: Theme.dangerBg
    border.color: Theme.danger
    border.width: 1

    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 4
        color: Theme.danger
    }

    Text {
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.right: dismissKey.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        text: toast.message
        color: Theme.dangerText
        elide: Text.ElideRight
        font.family: Theme.fontMono
        font.pixelSize: Theme.sizeSmall
    }

    Rectangle {
        id: dismissKey
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: 26
        height: 26
        radius: Theme.radiusSmall
        color: dismissArea.containsMouse ? Theme.danger : "transparent"
        Text {
            anchors.centerIn: parent
            text: "\u00D7"
            color: dismissArea.containsMouse ? Theme.textOnAccent : Theme.dangerText
            font.pixelSize: Math.round(16 * Theme.fontScale)
        }
        MouseArea {
            id: dismissArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: toast.dismissed()
        }
    }
}
