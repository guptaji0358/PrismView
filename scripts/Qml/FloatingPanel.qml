import QtQuick

// Bento island: a near-black translucent module with a hairline border.
Rectangle {
    id: panel
    property bool topHighlight: true
    property real bgOpacity: 1.0

    radius: Theme.radiusPanel
    color: Theme.surfaceGlass
    border.color: Theme.border
    border.width: 1
    opacity: bgOpacity

    Rectangle {
        visible: panel.topHighlight
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 1
        anchors.leftMargin: panel.radius
        anchors.rightMargin: panel.radius
        height: 1
        color: Theme.borderHighlight
    }
}
