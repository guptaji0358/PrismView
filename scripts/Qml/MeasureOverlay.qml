import QtQuick
import PrismView 1.0

// Picked measure points, the line between them and the distance, drawn over the viewport.
// It takes no mouse input: the viewport's own MouseArea picks the points.
Item {
    id: overlay
    visible: viewer.measureActive
    property var points: []

    function refresh() {
        points = viewer.measureScreenPoints(width, height)
    }
    onWidthChanged: refresh()
    onHeightChanged: refresh()
    Connections {
        target: viewer
        function onMeasureChanged() { overlay.refresh() }
        function onCameraChanged() { overlay.refresh() }
        function onViewSettingsChanged() { overlay.refresh() }
    }

    readonly property bool hasLine: points.length === 2 && points[0].visible && points[1].visible

    Rectangle {
        visible: overlay.hasLine
        readonly property real dx: visible ? overlay.points[1].x - overlay.points[0].x : 0
        readonly property real dy: visible ? overlay.points[1].y - overlay.points[0].y : 0
        x: visible ? overlay.points[0].x : 0
        y: visible ? overlay.points[0].y - height / 2 : 0
        width: Math.sqrt(dx * dx + dy * dy)
        height: 2
        color: Theme.accent
        antialiasing: true
        transformOrigin: Item.Left
        rotation: Math.atan2(dy, dx) * 180 / Math.PI
    }
    Repeater {
        model: overlay.points
        delegate: Rectangle {
            required property var modelData
            visible: modelData.visible
            x: modelData.x - width / 2
            y: modelData.y - height / 2
            width: 10
            height: 10
            radius: 5
            color: Theme.accent
            border.width: 2
            border.color: Theme.bg
        }
    }
    // The distance sits on the middle of the line; the prompt sits near the bottom.
    Rectangle {
        x: overlay.hasLine ? (overlay.points[0].x + overlay.points[1].x) / 2 - width / 2 : (overlay.width - width) / 2
        y: overlay.hasLine ? (overlay.points[0].y + overlay.points[1].y) / 2 - height - 8 : overlay.height - height - 150
        width: label.implicitWidth + 20
        height: label.implicitHeight + 10
        radius: Theme.radiusControl
        color: Theme.surfaceGlass
        border.width: 1
        border.color: Theme.accent
        Text {
            id: label
            anchors.centerIn: parent
            text: viewer.measureText
            color: Theme.text
            font.family: Theme.fontMono
            font.pixelSize: Theme.sizeSmall
        }
    }
}
