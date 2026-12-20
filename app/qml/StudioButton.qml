import QtQuick
import QtQuick.Controls

Button {
    id: control
    // variant: "ghost" | "surface" | "accent" | "danger"
    property string variant: "ghost"
    property bool pill: false
    property string tip: ""
    // Optional icon name (see StudioIcon.qml); shown before the label
    property string iconName: ""
    property real iconSize: 14

    implicitHeight: 28
    padding: 0
    horizontalPadding: 10
    font.family: Theme.fontFamily
    font.pixelSize: Theme.sizeBody
    font.weight: (variant === "accent" || checked) ? Font.DemiBold : Font.Normal
    hoverEnabled: true

    ToolTip.visible: tip.length > 0 && hovered
    ToolTip.delay: 450
    ToolTip.text: tip
    ToolTip.timeout: 3500

    readonly property color _baseBg: {
        if (checked) return Theme.accentSoft
        if (variant === "accent") return pressed ? Theme.accentPressed : (hovered ? Theme.accentHover : Theme.accent)
        if (variant === "surface") return pressed ? Theme.surfacePressed : (hovered ? Theme.surfaceHover : Theme.surfaceAlt)
        if (variant === "danger") return hovered ? Theme.windowCloseHover : "transparent"
        return pressed ? Theme.surfacePressed : (hovered ? Theme.surfaceHover : "transparent")
    }

    readonly property color _baseBorder: {
        if (checked) return Theme.accent
        if (variant === "accent") return hovered ? Theme.accentHover : Theme.accent
        if (variant === "surface") return hovered ? Theme.borderStrong : Theme.border
        if (variant === "danger" && hovered) return Theme.windowCloseHover
        return hovered && enabled ? Theme.border : "transparent"
    }

    readonly property color _textColor: {
        if (!enabled) return Theme.textDim
        if (variant === "accent") return Theme.textOnAccent
        if (variant === "danger" && hovered) return Theme.textOnAccent
        if (checked) return Theme.accentText
        return hovered ? Theme.textOnAccent : Theme.text
    }

    contentItem: Item {
        implicitWidth: contentRow.implicitWidth
        implicitHeight: Math.max(contentRow.implicitHeight, 16)

        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: control.text.length > 0 && control.iconName.length > 0 ? 6 : 0

            StudioIcon {
                visible: control.iconName.length > 0
                anchors.verticalCenter: parent.verticalCenter
                name: control.iconName
                size: control.iconSize
                color: control._textColor
            }

            Text {
                visible: control.text.length > 0
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font: control.font
                color: control._textColor
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight

                Behavior on color { ColorAnimation { duration: Theme.fastMs } }
            }
        }
    }

    background: Rectangle {
        radius: control.pill ? Math.min(height / 2, Theme.radiusPill) : Theme.radiusControl
        color: control._baseBg
        border.color: control._baseBorder
        border.width: 1
        scale: control.pressed && control.enabled ? 0.97 : 1.0

        Behavior on color { ColorAnimation { duration: Theme.fastMs } }
        Behavior on border.color { ColorAnimation { duration: Theme.fastMs } }
        Behavior on scale { NumberAnimation { duration: 80; easing.type: Easing.OutQuad } }
    }
}
