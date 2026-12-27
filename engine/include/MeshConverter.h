#pragma once

#include <cstddef>
#include <string>

namespace pv {

// Built-in mesh converter. Uses PrismView's own readers and writers.
// Blender is optional: it is needed only for .blend input, and only when a
// Blender executable is found (see findBlender). Without it, .blend input fails
// with a "Blender not found" error that the UI turns into a question to the user.
//
// Readable: .obj, .stl (ASCII and binary), .ply (ASCII and binary little-endian),
//           .gltf, .glb, .fbx (through ModelLoader); .blend (via installed Blender).
// Writable: .obj, .stl (binary), .ply (binary little-endian), .glb.
//
// Scene graph data (node transforms, materials, skins, animation) is flattened
// to a single triangle mesh in world space at the rest pose.
struct ConvertResult {
    bool ok = false;
    std::string error;
    bool blenderMissing = false; // .blend input and no Blender executable was found
    size_t vertexCount = 0;
    size_t triangleCount = 0;
};

class MeshConverter {
public:
    static ConvertResult convert(const std::string& inputPath, const std::string& outputPath);
    static bool isReadableExtension(const std::string& path);
    static bool isWritableExtension(const std::string& path);
    static bool isBlendExtension(const std::string& path);
    static std::string supportedFormatsText();

    // Blender lookup, in order: setBlenderOverride(), the PV_BLENDER_PATH environment
    // variable, blender on PATH, then the default Blender Foundation install folders.
    // Returns "" when none is found.
    static std::string findBlender();
    // Empty string clears the override.
    static void setBlenderOverride(const std::string& exePath);
    static std::string blenderOverride();
};

} // namespace pv
