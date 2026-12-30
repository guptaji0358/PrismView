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
        "fit":        { d: ["M4 8V4.5h3.5 M20 8V4.5h-3.5", "M4 16v3.5h3.5 M20 16v3.5h-3.5", "M8.5 8.5h7v7h-7z"], fill: false },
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
        "eye_off":    { d: ["M3 3l18 18", "M10.6 6.2A9.6 9.6 0 0 1 12 6c6 0 9.5 6 9.5 6a16.5 16.5 0 0 1-2.6 3.3", "M6.5 6.7A16.6 16.6 0 0 0 2.5 12s3.5 6 9.5 6a9.4 9.4 0 0 0 4.6-1.2"], fill: false },
        "wireframe":  { d: ["M12 3 20 7.5v9L12 21 4 16.5v-9z", "M4 7.5 12 12l8-4.5", "M12 12v9", "M8 5.2 16 14.2"], fill: false },
        "turntable":  { d: ["M4 12a8 8 0 1 1 2.4 5.7", "M4 19v-5h5", "M12 12m-1.5 0a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0"], fill: false },
        "snapshot":   { d: ["M4 8h3l1.8-2.5h6.4L17 8h3a1.5 1.5 0 0 1 1.5 1.5v8.5A1.5 1.5 0 0 1 20 19.5H4A1.5 1.5 0 0 1 2.5 18V9.5A1.5 1.5 0 0 1 4 8z", "M12 10.8a3.2 3.2 0 1 0 0 6.4 3.2 3.2 0 0 0 0-6.4z"], fill: false },
        "theme":      { d: ["M12 3a9 9 0 1 0 9 9 3 3 0 0 1-3 3h-2a2 2 0 0 0-2 2v1a2 2 0 0 1-2 2", "M7.5 10.5h.01", "M10.5 7.5h.01", "M14.5 7.5h.01"], fill: false },
        "copy":       { d: ["M9 9h10v11H9z", "M5 15V4h10"], fill: false },
        "trash":      { d: ["M4 7h16", "M9 4h6v3H9z", "M6 7l1 13h10l1-13"], fill: false },
        "moon":       { d: ["M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z"], fill: false },
        "sun":        { d: ["M12 8.2a3.8 3.8 0 1 0 0 7.6 3.8 3.8 0 0 0 0-7.6z M12 2.5v2.2 M12 19.3v2.2 M2.5 12h2.2 M19.3 12h2.2 M5.3 5.3l1.6 1.6 M17.1 17.1l1.6 1.6 M5.3 18.7l1.6-1.6 M17.1 6.9l1.6-1.6"], fill: false },
        "stars":      { d: ["M12 3.5l1.9 4.6 4.9.4-3.7 3.2 1.1 4.8L12 14.1l-4.2 2.4 1.1-4.8L5.2 8.5l4.9-.4z"], fill: false },
        "swatch":     { d: ["M4.5 4.5h15v15h-15z"], fill: true },
        "view_front": { d: ["M4.5 4.5h15v15h-15z", "M9 9h6v6H9z"], fill: false },
        "view_back":  { d: ["M4.5 4.5h15v15h-15z", "M9.5 14.5l5-5"], fill: false },
        "view_left":  { d: ["M19 12H5", "M10 7l-5 5 5 5"], fill: false },
        "view_right": { d: ["M5 12h14", "M14 7l5 5-5 5"], fill: false },
        "view_top":   { d: ["M12 19V5", "M7 10l5-5 5 5"], fill: false },
        "view_bottom":{ d: ["M12 5v14", "M7 14l5 5 5-5"], fill: false },
        "clip":       { d: ["M4 4.5h16v15H4z", "M8 4.5v15", "M16 4.5v15", "M10.5 9.5 14.5 12l-4 2.5z"], fill: false },
        "channels":   { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M12 3v18", "M12 8h8", "M12 14h8"], fill: false },
        "prev_frame": { d: ["M7 6v12", "M17.5 6.5v11L9.5 12z"], fill: false },
        "next_frame": { d: ["M17 6v12", "M6.5 6.5v11L14.5 12z"], fill: false },
        "morph":      { d: ["M4 17c3-10 13-10 16 0", "M7 7h10", "M12 4v6"], fill: false },
        // Inspector / light / capture / animation additions (original geometry,
        // drawn for PrismView; no third-party icon set is imported).
        "vertex":     { d: ["M5.5 6.5h.01", "M18.5 9.5h.01", "M11 18h.01", "M5.5 6.5 18.5 9.5 11 18z"], fill: false },
        "triangle":   { d: ["M12 4 20 19H4z"], fill: false },
        "lock":       { d: ["M6 11h12v9H6z", "M8.5 11V8a3.5 3.5 0 0 1 7 0v3"], fill: false },
        "tag":        { d: ["M3.5 12.5V4.5a1 1 0 0 1 1-1h8l8.5 8.5-9 9z", "M8 7.5h.01"], fill: false },
        "format":     { d: ["M4 6h16", "M4 12h10", "M4 18h13"], fill: false },
        "size":       { d: ["M4 17.5 17.5 4l2.5 2.5L6.5 20z", "M8 13l2 2", "M11 10l2 2", "M14 7l2 2"], fill: false },
        "mesh":       { d: ["M3.5 18.5 12 4.5l8.5 14z", "M12 4.5l-4.2 7 4.2 7 4.2-7z"], fill: false },
        "material":   { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M8 8.5a4 4 0 0 1 3-2"], fill: false },
        "texture":    { d: ["M4 4h7v7H4z", "M13 4h7v7h-7z", "M4 13h7v7H4z", "M13 13h7v7h-7z"], fill: false },
        "exposure":   { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M12 3a9 9 0 0 1 9 9h-9z"], fill: false },
        "azimuth":    { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M15.5 8.5 13 13l-4.5 2.5L11 11z"], fill: false },
        "elevation":  { d: ["M3 19h18", "M5 19 19 7", "M10 19a7 7 0 0 0-2.3-5.2"], fill: false },
        "intensity":  { d: ["M13 3 5.5 13h5.5L10 21l8.5-10.5H13z"], fill: false },
        "rotate":     { d: ["M20 12a8 8 0 1 1-2.3-5.6", "M20 4v4.5h-4.5"], fill: false },
        "hdr":        { d: ["M3.5 4.5h17v15h-17z", "M3.5 16 9 10.5l4 4 2.5-2.5 5 4", "M15.5 8.5h.01"], fill: false },
        "ground":     { d: ["M3 16.5h18", "M6 19.5h12"], fill: false },
        "alpha":      { d: ["M4 4h16v16H4z", "M4 12h8v8", "M12 4v8h8"], fill: false },
        "capture":    { d: ["M4 8V5.5A1.5 1.5 0 0 1 5.5 4H8", "M16 4h2.5A1.5 1.5 0 0 1 20 5.5V8", "M20 16v2.5a1.5 1.5 0 0 1-1.5 1.5H16", "M8 20H5.5A1.5 1.5 0 0 1 4 18.5V16"], fill: false },
        "spot":       { d: ["M9 4h6l1 5H8z", "M8 9 4.5 20", "M16 9l3.5 11", "M12 14v7"], fill: false },
        "rough":      { d: ["M3 9c2-2.5 4-2.5 6 0s4 2.5 6 0 4-2.5 6 0", "M3 15c2-2.5 4-2.5 6 0s4 2.5 6 0 4-2.5 6 0"], fill: false },
        "metal":      { d: ["M12 3 21 12 12 21 3 12z", "M3 12h18"], fill: false },
        "recent":     { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M12 7v5l3.5 2"], fill: false },
        "chevron_left":  { d: ["M15 5l-7 7 7 7"], fill: false },
        "chevron_right": { d: ["M9 5l7 7-7 7"], fill: false },
        "reveal":     { d: ["M19 13v6H5V5h6", "M14 4h6v6", "M20 4l-9 9"], fill: false },
        "link":       { d: ["M9.5 14.5 14.5 9.5", "M11 7l2-2a4.2 4.2 0 0 1 6 6l-2 2", "M13 17l-2 2a4.2 4.2 0 0 1-6-6l2-2"], fill: false },
        "save":       { d: ["M12 4v11", "M7.5 10.5 12 15l4.5-4.5", "M4 20h16"], fill: false },
        "fullscreen": { d: ["M4 9V4h5", "M15 4h5v5", "M20 15v5h-5", "M9 20H4v-5"], fill: false },
        "exit_fullscreen": { d: ["M9 4v5H4", "M20 9h-5V4", "M15 20v-5h5", "M4 15h5v5"], fill: false },
        "help":       { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M9.3 9.3a2.8 2.8 0 1 1 3.9 2.6c-.8.4-1.2 1-1.2 1.9v.4", "M12 17.3h.01"], fill: false },
        "settings":   { d: ["M4 7h9 M17 7h3", "M4 17h3 M11 17h9", "M15 5v4", "M9 15v4"], fill: false },
        "convert":    { d: ["M4 8h15", "M15 4l4 4-4 4", "M20 16H5", "M9 12l-4 4 4 4"], fill: false },
        "none":       { d: ["M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z", "M5.6 5.6l12.8 12.8"], fill: false }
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
