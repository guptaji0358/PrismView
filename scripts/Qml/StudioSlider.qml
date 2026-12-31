import QtQuick

// Hairline track with an acid-accent fill and a square-ish thumb.
// Drag or click; emits moved(newValue). The slider never assigns `value`,
// so the caller's binding keeps driving the thumb.
Item {
    id: slider
    property real from: 0
    property real to: 1
    property real value: 0
    readonly property real visualPosition: to === from ? 0 : (value - from) / (to - from)

    readonly property bool pressed: area.pressed

    signal moved(real newValue)

    implicitWidth: 180
    implicitHeight: 18

    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        x: 0
        width: parent.width
        height: 2
        color: Theme.border
        opacity: slider.enabled ? 1 : 0.35

        Rectangle {
            width: slider.visualPosition * parent.width
            height: parent.height
            color: Theme.accent
        }
    }

    Rectangle {
        id: thumb
        width: 8
        height: 14
        radius: Theme.radiusSmall
        anchors.verticalCenter: parent.verticalCenter
        x: Math.max(0, Math.min(slider.width - width, slider.visualPosition * slider.width - width / 2))
        color: slider.enabled ? Theme.accent : Theme.textDim
        scale: area.pressed ? 1.25 : 1.0
        Behavior on scale { SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass } }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        enabled: slider.enabled
        cursorShape: Qt.PointingHandCursor
        function setFrom(mx) {
            const f = Math.max(0, Math.min(1, mx / slider.width))
            slider.moved(slider.from + f * (slider.to - slider.from))
        }
        onPressed: (m) => setFrom(m.x)
        onPositionChanged: (m) => { if (pressed) setFrom(m.x) }
    }
}
