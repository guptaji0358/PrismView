import QtQuick
import QtQuick.Controls

Slider {
    id: slider
    implicitWidth: 180
    implicitHeight: 22
    hoverEnabled: true

    background: Item {
        x: slider.leftPadding
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: slider.availableWidth
        height: 4

        Rectangle {
            anchors.fill: parent
            radius: 2
            color: Theme.surfaceHover
            border.color: Theme.border
            border.width: 0.5
        }

        Rectangle {
            width: slider.visualPosition * parent.width
            height: parent.height
            radius: 2
            opacity: slider.enabled ? 1.0 : 0.35
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Theme.accent }
                GradientStop { position: 1.0; color: Theme.accentSecondary }
            }
        }
    }

    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: slider.pressed ? 14 : (slider.hovered ? 13 : 11)
        height: width
        radius: width / 2
        color: slider.enabled ? Theme.textOnAccent : Theme.textDim
        border.color: slider.enabled ? Theme.accent : Theme.border
        border.width: 2
        visible: slider.enabled

        Behavior on width { NumberAnimation { duration: 80; easing.type: Easing.OutQuad } }
    }
}
