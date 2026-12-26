// EdgeHandle: thin glowing strip along one window edge. Dragging it emits
// dragStarted, dragged(delta) and dragFinished. delta is in pixels and is
// positive when the pointer moves inward from the edge (so drawers can grow).
//
// side: "left" | "right" | "top" | "bottom"
//
// Usage:
//   EdgeHandle { side: "right"; onDragged: (d) => drawer.width -= d }
import QtQuick
import PrismViewApp

Item {
    id: root

    property string side: "left"
    property int thickness: 3
    readonly property bool vertical: side === "left" || side === "right"

    // Emitted once when a drag begins.
    signal dragStarted()
    // Emitted while dragging; delta is the movement since the last event,
    // in pixels, positive when the pointer moves inward from this edge.
    signal dragged(real delta)
    // Emitted when the drag ends.
    signal dragFinished()

    implicitWidth: vertical ? thickness + 8 : 0
    implicitHeight: vertical ? 0 : thickness + 8

    // Visible glowing strip.
    Rectangle {
        id: strip
        anchors.centerIn: parent
        width: root.vertical ? root.thickness : parent.width
        height: root.vertical ? parent.height : root.thickness
        radius: root.thickness
        color: Theme.accent
        opacity: mouse.pressed ? 0.95 : (mouse.containsMouse ? 0.7 : 0.35)

        Behavior on opacity { NumberAnimation { duration: Theme.fastMs; easing.type: Easing.OutExpo } }
    }

    // Soft halo around the strip.
    Rectangle {
        anchors.centerIn: strip
        width: root.vertical ? strip.width * 3 : strip.width
        height: root.vertical ? strip.height : strip.height * 3
        radius: width / 2
        color: Theme.accentSoft
        opacity: mouse.pressed ? 1 : (mouse.containsMouse ? 0.8 : 0.3)
        z: -1

        Behavior on opacity { NumberAnimation { duration: Theme.normalMs; easing.type: Easing.OutExpo } }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.vertical ? Qt.SizeHorCursor : Qt.SizeVerCursor

        property real lastPos: 0

        onPressed: (event) => {
            lastPos = root.vertical ? event.x : event.y
            root.dragStarted()
        }
        onPositionChanged: (event) => {
            if (!pressed)
                return
            const now = root.vertical ? event.x : event.y
            let delta = now - lastPos
            lastPos = now
            // Left/top edges move inward with positive delta; right/bottom
            // edges move inward with negative delta.
            if (root.side === "right" || root.side === "bottom")
                delta = -delta
            root.dragged(delta)
        }
        onReleased: root.dragFinished()
    }
}
