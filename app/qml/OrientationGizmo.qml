import QtQuick

// Interactive corner orientation gizmo (mini axes / view cube).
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

    property int hoveredPreset: -1
    property var _projectedHandles: []

    readonly property var _axes: [
        { x:  1, y:  0, z:  0, label: "X",  color: "#e64747", preset: 4, primary: true },
        { x: -1, y:  0, z:  0, label: "-X", color: "#9e3838", preset: 3, primary: false },
        { x:  0, y:  1, z:  0, label: "Y",  color: "#4cd95c", preset: 5, primary: true },
        { x:  0, y: -1, z:  0, label: "-Y", color: "#348f40", preset: 6, primary: false },
        { x:  0, y:  0, z:  1, label: "Z",  color: "#478ff5", preset: 1, primary: true },
        { x:  0, y:  0, z: -1, label: "-Z", color: "#3061a6", preset: 2, primary: false }
    ]

    function projectAll() {
        const yaw = gizmo.yawDeg * Math.PI / 180.0
        const pitch = gizmo.pitchDeg * Math.PI / 180.0
        const cosY = Math.cos(yaw), sinY = Math.sin(yaw)
        const cosP = Math.cos(pitch), sinP = Math.sin(pitch)

        // Camera basis vectors matching OrbitCamera::lookAt
        const rx = cosY, ry = 0.0, rz = -sinY
        const ux = -sinP * sinY, uy = cosP, uz = -sinP * cosY
        const ex = cosP * sinY, ey = sinP, ez = cosP * cosY

        const cx = gizmo.width * 0.5
        const cy = gizmo.height * 0.5
        const radius = 31.0

        var items = []
        for (var i = 0; i < _axes.length; ++i) {
            const a = _axes[i]
            const px = a.x * rx + a.y * ry + a.z * rz
            const py = a.x * ux + a.y * uy + a.z * uz
            const pz = a.x * ex + a.y * ey + a.z * ez
            items.push({
                sx: cx + px * radius,
                sy: cy - py * radius,
                depth: pz,
                label: a.label,
                color: a.color,
                preset: a.preset,
                primary: a.primary
            })
        }
        items.sort(function(a, b) { return a.depth - b.depth })
        gizmo._projectedHandles = items
        return items
    }

    onYawDegChanged: canvas.requestPaint()
    onPitchDegChanged: canvas.requestPaint()
    onHoveredPresetChanged: canvas.requestPaint()

    Rectangle {
        anchors.fill: parent
        radius: width * 0.5
        color: Theme.hintBg
        border.color: gizmo.hoveredPreset >= 0 ? Theme.borderStrong : Theme.border
        border.width: 1
        Behavior on border.color { ColorAnimation { duration: Theme.fastMs } }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            const cx = width * 0.5
            const cy = height * 0.5
            const handles = gizmo.projectAll()

            // Subtle center ring
            ctx.beginPath()
            ctx.arc(cx, cy, 2.5, 0, Math.PI * 2)
            ctx.fillStyle = Theme.textMuted
            ctx.fill()

            // Draw back-to-front axis stems + clickable face badges
            for (var i = 0; i < handles.length; ++i) {
                const h = handles[i]
                const isHovered = (h.preset === gizmo.hoveredPreset)
                const alpha = h.depth >= -0.05 ? 1.0 : 0.42

                ctx.save()
                ctx.globalAlpha = alpha

                // Stem line
                ctx.beginPath()
                ctx.moveTo(cx, cy)
                ctx.lineTo(h.sx, h.sy)
                ctx.strokeStyle = h.color
                ctx.lineWidth = h.primary ? 2.2 : 1.2
                ctx.lineCap = "round"
                ctx.stroke()

                // Endpoint circle
                const r = isHovered ? 11.5 : (h.primary ? 9.5 : 6.8)
                ctx.beginPath()
                ctx.arc(h.sx, h.sy, r, 0, Math.PI * 2)
                ctx.fillStyle = h.primary ? h.color : Theme.surfaceAlt
                ctx.fill()
                ctx.strokeStyle = isHovered ? Theme.textOnAccent : h.color
                ctx.lineWidth = isHovered ? 2.0 : 1.2
                ctx.stroke()

                // Label
                if (h.primary || isHovered) {
                    ctx.fillStyle = h.primary ? "#ffffff" : Theme.text
                    ctx.font = (h.primary ? "bold 10px \"" : "bold 8px \"") + Theme.fontFamily + "\""
                    ctx.textAlign = "center"
                    ctx.textBaseline = "middle"
                    ctx.fillText(h.label, h.sx, h.sy + 0.5)
                }

                ctx.restore()
            }
        }

        Connections {
            target: Theme
            function onActiveThemeIdChanged() { canvas.requestPaint() }
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: gizmo.hoveredPreset >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor

        function hitTest(mx, my) {
            const handles = gizmo._projectedHandles
            // Search front-to-back so the closest visible handle wins
            for (var i = handles.length - 1; i >= 0; --i) {
                const h = handles[i]
                const dx = mx - h.sx
                const dy = my - h.sy
                const r = h.primary ? 13.0 : 11.0
                if (dx * dx + dy * dy <= r * r) {
                    return h.preset
                }
            }
            return -1
        }

        onPositionChanged: (mouse) => {
            gizmo.hoveredPreset = hitTest(mouse.x, mouse.y)
        }
        onExited: gizmo.hoveredPreset = -1
        onClicked: (mouse) => {
            const preset = hitTest(mouse.x, mouse.y)
            if (preset >= 0) {
                gizmo.presetClicked(preset)
            }
        }
    }
}
