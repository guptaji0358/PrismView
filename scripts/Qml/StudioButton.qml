import QtQuick

// Brutalist control built from Rectangle + MouseArea (no Controls styling).
// variant: "ghost" | "surface" | "accent" | "danger". pill: rounded capsule.
Item {
    id: control
    property string variant: "ghost"
    property bool pill: false
    property bool checked: false
    property string tip: ""
    property string text: ""
    property string iconName: ""
    property string imageSource: ""
    property real iconSize: 14
    property int horizontalPadding: 12
    // Pins the icon to the left edge, so icons line up across a grid of equal-width buttons.
    property bool alignLeft: false
    property font font: Qt.font({ family: Theme.fontMono, pixelSize: Theme.sizeMicro, letterSpacing: 0.8 })
    readonly property bool hovered: area.containsMouse
    readonly property bool pressed: area.pressed

    signal clicked()

    implicitHeight: 28
    // Space taken by the icon or picture and its gap; the label gets the rest and elides.
    readonly property real _leading: (imageSource.length > 0 ? iconSize + 6 : (iconName.length > 0 ? iconSize : 0))
                                     + row.spacing
    implicitWidth: _leading + (text.length > 0 ? label.implicitWidth : 0) + horizontalPadding * 2
    opacity: enabled ? 1 : 0.35
    scale: pressed && enabled ? 0.96 : 1.0

    Behavior on scale {
        SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass }
    }

    readonly property color _bg: {
        if (checked) return Theme.accent
        if (variant === "accent") return pressed ? Theme.accentPressed : (hovered ? Theme.accentHover : Theme.accent)
        if (variant === "surface") return pressed ? Theme.surfacePressed : (hovered ? Theme.surfaceHover : Theme.surfaceAlt)
        if (variant === "danger") return hovered ? Theme.danger : "transparent"
        return pressed ? Theme.surfacePressed : (hovered ? Theme.surfaceHover : "transparent")
    }
    readonly property color _edge: {
        if (checked || variant === "accent") return Theme.accent
        if (variant === "surface") return hovered ? Theme.borderStrong : Theme.border
        if (hovered) return Theme.borderStrong
        return "transparent"
    }
    readonly property color _fg: {
        if (checked || variant === "accent") return Theme.textOnAccent
        if (variant === "danger" && hovered) return Theme.textOnAccent
        return hovered ? Theme.text : Theme.textMuted
    }

    Rectangle {
        anchors.fill: parent
        radius: control.pill ? Math.min(height / 2, Theme.radiusPill) : Theme.radiusControl
        color: control._bg
        border.color: control._edge
        border.width: 1
        Behavior on color { ColorAnimation { duration: Theme.fastMs; easing.type: Easing.OutExpo } }
        Behavior on border.color { ColorAnimation { duration: Theme.fastMs; easing.type: Easing.OutExpo } }
    }

    Row {
        id: row
        x: control.alignLeft ? control.horizontalPadding : Math.round((control.width - width) / 2)
        anchors.verticalCenter: parent.verticalCenter
        spacing: control.text.length > 0 && (control.iconName.length > 0 || control.imageSource.length > 0) ? 6 : 0

        StudioIcon {
            visible: control.iconName.length > 0 && control.imageSource.length === 0
            anchors.verticalCenter: parent.verticalCenter
            name: control.iconName
            size: control.iconSize
            color: control._fg
        }
        // Optional picture icon (for example a file-type icon); takes the place of iconName.
        Image {
            visible: control.imageSource.length > 0
            source: control.imageSource
            anchors.verticalCenter: parent.verticalCenter
            width: control.iconSize + 6
            height: control.iconSize + 6
            sourceSize.width: control.iconSize + 6
            sourceSize.height: control.iconSize + 6
            fillMode: Image.PreserveAspectFit
            smooth: true
            asynchronous: true
        }
        Text {
            id: label
            visible: control.text.length > 0
            width: Math.min(implicitWidth, Math.max(0, control.width - control._leading - Math.min(16, control.horizontalPadding * 2)))
            elide: Text.ElideRight
            anchors.verticalCenter: parent.verticalCenter
            text: control.text.toUpperCase()
            color: control._fg
            font.family: control.font.family
            font.pixelSize: control.font.pixelSize
            font.weight: control.checked ? Font.Bold : Font.Medium
            font.letterSpacing: control.font.letterSpacing
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        enabled: control.enabled
        cursorShape: Qt.PointingHandCursor
        onClicked: control.clicked()
    }
}
