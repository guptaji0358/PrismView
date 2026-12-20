pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

// Reusable line/solid icon. Paths are authored on a 24x24 grid (stroke-based,
// round caps) and scaled to `size`. Colour comes from Theme unless overridden.
Item {
    id: icon
    property string name: ""
    property real size: 16
    property color color: Theme.text
    property real strokeWidth: 1.8

    implicitWidth: size
    implicitHeight: size
    width: size
    height: size

    // name -> { d: [path strings], fill: bool }
    readonly property var _icons: ({
        "open":       { d: ["M3 6.5A2 2 0 0 1 5 4.5h4l2 2h8a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"], fill: false },
        "open_file":  { d: ["M12 15V4", "M7.5 8.5 12 4l4.5 4.5", "M4 14v4.5a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V14"], fill: false },
        "cube":       { d: ["M12 2.8 20.2 7.4v9.2L12 21.2 3.8 16.6V7.4z", "M3.8 7.4 12 12l8.2-4.6", "M12 12v9.2"], fill: false },
        "close_model":{ d: ["M6 6l12 12", "M18 6 6 18"], fill: false },
        "inspector":  { d: ["M4 4h16v16H4z", "M15 4v16"], fill: false },
        "minimize":   { d: ["M5 12.5h14"], fill: false },
        "maximize":   { d: ["M5 5h14v14H5z"], fill: false },
        "restore":    { d: ["M8 4.5h11.5V16", "M4.5 8H16v11.5H4.5z"], fill: false },
        "window_close": { d: ["M6 6l12 12", "M18 6 6 18"], fill: false },
        "shading":    { d: ["M12 3a9 9 0 1 0 0 18z", "M12 3a9 9 0 0 1 0 18"], fill: false },
        "persp":      { d: ["M4 19 8.5 6h7L20 19z"], fill: false },
        "ortho":      { d: ["M5 6.5h14v11H5z", "M5 6.5 9 12.5 M19 6.5 15 12.5"], fill: false },
        "camera":     { d: ["M3.5 8h3.8L9 5.5h6L16.7 8h3.8v11H3.5z", "M12 10.5a3 3 0 1 0 0 6 3 3 0 0 0 0-6z"], fill: false },
        "fit":        { d: ["M4 9V4.5h5", "M20 9V4.5h-5", "M4 15v4.5h5", "M20 15v4.5h-5"], fill: false },
        "reset":      { d: ["M3.5 12a8.5 8.5 0 1 0 2.5-6", "M3.5 3.5V8.5H8.5"], fill: false },
        "grid":       { d: ["M4 4h16v16H4z", "M4 9.33h16", "M4 14.67h16", "M9.33 4v16", "M14.67 4v16"], fill: false },
        "axes":       { d: ["M5 19 19 5", "M11 5h8v8"], fill: false },
        "parts":      { d: ["M12 3.5 20.5 8 12 12.5 3.5 8z", "M3.5 12.5 12 17l8.5-4.5", "M3.5 16.5 12 21l8.5-4.5"], fill: false },
        "background": { d: ["M4 4h16v16H4z", "M4 16l5-5 4 4 3-3 4 4", "M15 8.5h.01"], fill: false },
        "play":       { d: ["M7.5 5.2v13.6L18.5 12z"], fill: true },
        "pause":      { d: ["M8.5 5.5v13", "M15.5 5.5v13"], fill: false, sw: 2.6 },
        "stop":       { d: ["M6.5 6.5h11v11h-11z"], fill: true },
        "loop":       { d: ["M17 2.8 21 6.8 17 10.8", "M3 11V9.2a3 3 0 0 1 3-3h15", "M7 21.2 3 17.2 7 13.2", "M21 13v1.8a3 3 0 0 1-3 3H3"], fill: false },
        "speed":      { d: ["M3.5 17a8.5 8.5 0 1 1 17 0", "M12 14.5 16 9.5"], fill: false },
        "check":      { d: ["M4.5 12.5 9.5 17.5 19.5 6.5"], fill: false },
        "alert":      { d: ["M12 3.5 21.5 20h-19z", "M12 10v4.5", "M12 17.2v.6"], fill: false },
        "file":       { d: ["M6 3h8l4.5 4.5V19.5a1.5 1.5 0 0 1-1.5 1.5H6A1.5 1.5 0 0 1 4.5 19.5v-15A1.5 1.5 0 0 1 6 3z", "M14 3v4.5h4.5"], fill: false },
        "eye":        { d: ["M2.5 12S6 5.5 12 5.5 21.5 12 21.5 12 18 18.5 12 18.5 2.5 12 2.5 12z", "M12 14.8a2.8 2.8 0 1 0 0-5.6 2.8 2.8 0 0 0 0 5.6z"], fill: false },
        "eye_off":    { d: ["M3 3l18 18", "M10.6 6.2A9.6 9.6 0 0 1 12 6c6 0 9.5 6 9.5 6a16.5 16.5 0 0 1-2.6 3.3", "M6.5 6.7A16.6 16.6 0 0 0 2.5 12s3.5 6 9.5 6a9.4 9.4 0 0 0 4.6-1.2"], fill: false }
    })

    readonly property var _spec: _icons[name] !== undefined ? _icons[name] : null

    Item {
        width: 24
        height: 24
        transformOrigin: Item.TopLeft
        scale: icon.size / 24

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            visible: icon._spec !== null

            // Fixed slots (max 4 sub-paths per icon) instead of a Repeater
            ShapePath {
                strokeColor: icon.color
                strokeWidth: (icon._spec && icon._spec.sw) ? icon._spec.sw : icon.strokeWidth
                fillColor: (icon._spec && icon._spec.fill) ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: icon._spec && icon._spec.d.length > 0 ? icon._spec.d[0] : "" }
            }
            ShapePath {
                strokeColor: icon.color
                strokeWidth: (icon._spec && icon._spec.sw) ? icon._spec.sw : icon.strokeWidth
                fillColor: (icon._spec && icon._spec.fill) ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: icon._spec && icon._spec.d.length > 1 ? icon._spec.d[1] : "" }
            }
            ShapePath {
                strokeColor: icon.color
                strokeWidth: (icon._spec && icon._spec.sw) ? icon._spec.sw : icon.strokeWidth
                fillColor: (icon._spec && icon._spec.fill) ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: icon._spec && icon._spec.d.length > 2 ? icon._spec.d[2] : "" }
            }
            ShapePath {
                strokeColor: icon.color
                strokeWidth: (icon._spec && icon._spec.sw) ? icon._spec.sw : icon.strokeWidth
                fillColor: (icon._spec && icon._spec.fill) ? icon.color : "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: icon._spec && icon._spec.d.length > 3 ? icon._spec.d[3] : "" }
            }
        }
    }
}
