import QtQuick

Rectangle {
    id: panel
    property bool topHighlight: true
    property real bgOpacity: 1.0

    radius: Theme.radiusPanel
    color: Theme.surfaceGlass
    border.color: Theme.border
    border.width: 1
    opacity: bgOpacity

    // Subtle top specular hairline for glass depth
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
