import QtQuick
import QtQuick.Layouts

Rectangle {
    id: toast
    property string message: ""
    signal dismissed()

    radius: Theme.radiusControl + 2
    color: Theme.dangerBg
    border.color: Theme.danger
    border.width: 1
    implicitHeight: Math.max(44, errLabel.implicitHeight + 20)
    visible: message.length > 0

    // Left accent strip
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: 1
        width: 4
        radius: 2
        color: Theme.danger
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 10
        spacing: 10

        Text {
            id: errLabel
            Layout.fillWidth: true
            text: toast.message
            color: Theme.dangerText
            font.family: Theme.fontFamily
            font.pixelSize: Theme.sizeBody
            wrapMode: Text.WordWrap
        }

        StudioButton {
            text: "Dismiss"
            variant: "surface"
            pill: true
            implicitHeight: 26
            horizontalPadding: 12
            onClicked: toast.dismissed()
        }
    }
}
