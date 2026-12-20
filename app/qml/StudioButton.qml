import QtQuick
import QtQuick.Controls

Button {
    id: control
    // variant: "ghost" | "surface" | "accent" | "danger"
    property string variant: "ghost"
    property bool pill: false
    property string tip: ""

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
        if (variant === "accent") return pressed ? "#4384eb" : (hovered ? Theme.accentHover : Theme.accent)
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
        if (variant === "accent") return "#ffffff"
        if (variant === "danger" && hovered) return "#ffffff"
        if (checked) return "#b7d4ff"
        return hovered ? "#ffffff" : Theme.text
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control._textColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight

        Behavior on color { ColorAnimation { duration: Theme.fastMs } }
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
