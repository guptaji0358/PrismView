// EdgeDrawer: a glass panel that slides in from the LEFT edge of its parent.
// The parent owns the gesture strip (an EdgeHandle on the left edge) and
// forwards it to beginDrag() / dragBy(delta) / endDrag(). Release snaps the
// drawer open or closed with a SpringAnimation. The drawer's own right-edge
// EdgeHandle closes it by dragging outward.
//
// The parent must clip (clip: true) so the closed drawer stays off-screen.
//
// Usage:
//   EdgeDrawer {
//       id: drawer
//       anchors.top: parent.top; anchors.bottom: parent.bottom
//       Text { text: "content" }
//   }
//   EdgeHandle { side: "left"; onDragStarted: drawer.beginDrag()
//       onDragged: (d) => drawer.dragBy(d); onDragFinished: drawer.endDrag() }
import QtQuick
import PrismViewApp

Item {
    id: root

    property bool open: false
    property real drawerWidth: 260
    // Position while the pointer drags: 0 = fully open, -drawerWidth = closed.
    property real dragX: 0
    property bool dragging: false
    readonly property real restX: open ? 0 : -drawerWidth

    // Children are placed inside the glass body.
    default property alias content: body.content

    width: drawerWidth
    x: dragging ? dragX : restX

    Behavior on x {
        enabled: !root.dragging
        SpringAnimation {
            spring: Theme.springStiffness
            damping: Theme.springDamping
            mass: Theme.springMass
        }
    }

    function beginDrag() {
        dragX = x
        dragging = true
    }

    // delta in pixels, positive moves the drawer toward open.
    function dragBy(delta) {
        dragX = Math.max(-drawerWidth, Math.min(0, dragX + delta))
    }

    function endDrag() {
        open = dragX > -drawerWidth / 2
        dragging = false
    }

    GlassPanel {
        id: body
        anchors.fill: parent
        glow: false
    }

    // Close gesture: drag this right edge outward (toward the left).
    EdgeHandle {
        side: "right"
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        onDragStarted: root.beginDrag()
        // EdgeHandle reports positive for inward (leftward) motion, which is
        // the direction that closes the drawer, so subtract it.
        onDragged: (d) => root.dragBy(-d)
        onDragFinished: root.endDrag()
    }
}
