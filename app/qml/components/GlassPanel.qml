// GlassPanel: translucent OLED-dark surface with a hairline border and an
// optional soft accent glow. Plain Rectangle, no Controls styling.
//
// Usage:
//   GlassPanel { glow: true; anchors.fill: parent; Text { ... } }
//
// Children are placed inside the panel (default property `content`).
import QtQuick
import PrismViewApp

Rectangle {
    id: root

    // When true, draws a soft accent halo behind the border.
    property bool glow: false
    // Glow strength, 0..1.
    property real glowStrength: 0.35
    // Hairline colour; defaults to the theme border.
    property color edgeColor: Theme.border
    // Children are reparented into the panel.
    default property alias content: inner.data

    color: Theme.surfaceGlass
    radius: Theme.radiusPanel
    border.color: root.edgeColor
    border.width: 1
    clip: false

    // Accent halo: a slightly larger rounded rect behind the panel.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -2
        z: -1
        radius: root.radius + 2
        color: "transparent"
        border.width: 2
        border.color: Theme.accent
        opacity: root.glow ? root.glowStrength * 0.5 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.normalMs; easing.type: Easing.OutExpo } }
    }

    // Top highlight line gives the glass feel without gradients.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: root.radius
        anchors.rightMargin: root.radius
        height: 1
        color: Theme.borderHighlight
    }

    Item {
        id: inner
        anchors.fill: parent
    }
}
