// SpringButton: custom Rectangle + MouseArea button. No QtQuick.Controls.
// Press feedback is a spring scale (SpringAnimation); colour changes ease
// with Easing.OutExpo.
//
// Usage:
//   SpringButton { text: "Open"; onClicked: ... }
//   SpringButton { accentStyle: true; text: "Run" }
import QtQuick
import PrismViewApp

Item {
    id: root

    property string text: ""
    property bool checked: false
    // Accent-filled variant for the primary action.
    property bool accentStyle: false
    property int fontSize: Theme.sizeBody
    property color textColor: accentStyle ? Theme.textOnAccent : Theme.text

    signal clicked()

    implicitWidth: Math.max(label.implicitWidth + Theme.spacingLg * 2, 44)
    implicitHeight: 34
    opacity: enabled ? 1 : 0.4
    scale: mouse.pressed ? 0.96 : 1.0

    Behavior on scale {
        SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass }
    }

    Rectangle {
        id: body
        anchors.fill: parent
        radius: Theme.radiusControl
        color: root.accentStyle
               ? (mouse.pressed ? Theme.accentPressed : (mouse.containsMouse ? Theme.accentHover : Theme.accent))
               : (mouse.pressed ? Theme.surfacePressed : (mouse.containsMouse || root.checked ? Theme.surfaceHover : Theme.surfaceAlt))
        border.color: root.checked || root.accentStyle ? Theme.accent : Theme.border
        border.width: 1

        Behavior on color { ColorAnimation { duration: Theme.fastMs; easing.type: Easing.OutExpo } }
        Behavior on border.color { ColorAnimation { duration: Theme.fastMs; easing.type: Easing.OutExpo } }
    }

    Text {
        id: label
        anchors.centerIn: parent
        text: root.text
        color: root.textColor
        font.family: Theme.fontFamily
        font.pixelSize: root.fontSize
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        enabled: root.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}
