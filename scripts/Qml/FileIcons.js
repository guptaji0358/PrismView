.pragma library

// Formats with a PrismView file-type icon (scripts/Resources/filetypes).
var extensions = [
    "3ds", "3mf", "abc", "ac", "amf", "ase", "b3d", "blend", "cob", "dae",
    "dxf", "fbx", "glb", "gltf", "hmp", "ifc", "iqm", "irr", "irrmesh", "lwo",
    "lws", "md2", "md3", "md5mesh", "mdc", "mdl", "ms3d", "ndo", "nff", "obj",
    "off", "ply", "pmx", "q3o", "q3s", "sib", "smd", "stl", "ter", "usd",
    "usda", "usdc", "usdz", "x", "x3d", "xgl", "zgl"
]

function has(ext) {
    return extensions.indexOf(ext) >= 0
}
