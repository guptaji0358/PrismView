import QtQuick

// Corner orientation gizmo: a black monolith disc with six axis handles.
// Matches OrbitCamera's yaw/pitch convention:
//   Front (+Z): yaw=0, pitch=0     Back (-Z): yaw=180, pitch=0
//   Right (+X): yaw=90, pitch=0    Left (-X): yaw=-90, pitch=0
//   Top (+Y):   yaw=0, pitch=88.5  Bottom (-Y): yaw=0, pitch=-88.5
Item {
    id: gizmo
    property real yawDeg: 35.0
    property real pitchDeg: 24.0
    signal presetClicked(int presetIndex)

    width: 96
    height: 96

    readonly property var _axes: [
        { x:  1, y:  0, z:  0, label: "X",  color: "#ff5a5a", preset: 4 },
        { x: -1, y:  0, z:  0, label: "-X", color: "#7a3030", preset: 3 },
        { x:  0, y:  1, z:  0, label: "Y",  color: "#5aff7a", preset: 5 },
        { x:  0, y: -1, z:  0, label: "-Y", color: "#2a7a3a", preset: 6 },
        { x:  0, y:  0, z:  1, label: "Z",  color: "#5aa8ff", preset: 1 },
        { x:  0, y:  0, z: -1, label: "-Z", color: "#2a4f80", preset: 2 }
    ]

    // Projected handles, sorted back-to-front so near handles draw on top.
    readonly property var handles: {
        const yaw = gizmo.yawDeg * Math.PI / 180.0
        const pitch = gizmo.pitchDeg * Math.PI / 180.0
        const cosY = Math.cos(yaw), sinY = Math.sin(yaw)
        const cosP = Math.cos(pitch), sinP = Math.sin(pitch)
        const rx = cosY, ry = 0.0, rz = -sinY
        const ux = -sinP * sinY, uy = cosP, uz = -sinP * cosY
        const ex = cosP * sinY, ey = sinP, ez = cosP * cosY
        const cx = gizmo.width * 0.5, cy = gizmo.height * 0.5
        const radius = 34.0
        var items = []
        for (var i = 0; i < _axes.length; ++i) {
            const a = _axes[i]
            const px = a.x * rx + a.y * ry + a.z * rz
            const py = a.x * ux + a.y * uy + a.z * uz
            const pz = a.x * ex + a.y * ey + a.z * ez
            items.push({ sx: cx + px * radius, sy: cy - py * radius, depth: pz,
                         label: a.label, color: a.color, preset: a.preset })
        }
        items.sort(function(p, q) { return p.depth - q.depth })
        return items
    }

    // Disc body with hairline ring.
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: Theme.surfaceGlass
        border.color: Theme.border
        border.width: 1
    }

    Repeater {
        model: gizmo.handles
        delegate: Item {
            required property var modelData
            readonly property bool front: modelData.depth >= 0
            x: modelData.sx - 9
            y: modelData.sy - 9
            width: 18
            height: 18
            opacity: front ? 1.0 : 0.45

            Rectangle {
                anchors.fill: parent
                radius: 9
                color: modelData.color
                border.color: front ? Theme.text : "transparent"
                border.width: front ? 1 : 0
                scale: handleArea.pressed ? 0.85 : (handleArea.containsMouse ? 1.15 : 1.0)
                Behavior on scale {
                    SpringAnimation { spring: Theme.springStiffness; damping: Theme.springDamping; mass: Theme.springMass }
                }
            }
            Text {
                anchors.centerIn: parent
                text: modelData.label
                color: "#000000"
                font.family: Theme.fontMono
                font.pixelSize: Math.round(8 * Theme.fontScale)
                font.weight: Font.Bold
            }
            MouseArea {
                id: handleArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: gizmo.presetClicked(modelData.preset)
            }
        }
    }
}
