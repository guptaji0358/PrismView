#pragma once

#include <cstddef>
#include <string>

namespace pv {

// Built-in mesh converter. Uses PrismView's own readers and writers only
// (no external Blender install is needed).
//
// Readable: .obj, .stl (ASCII and binary), .ply (ASCII and binary little-endian),
//           .gltf, .glb, .fbx (through ModelLoader).
// Writable: .obj, .stl (binary), .ply (binary little-endian), .glb.
//
// Scene graph data (node transforms, materials, skins, animation) is flattened
// to a single triangle mesh in world space at the rest pose.
struct ConvertResult {
    bool ok = false;
    std::string error;
    size_t vertexCount = 0;
    size_t triangleCount = 0;
};

class MeshConverter {
public:
    static ConvertResult convert(const std::string& inputPath, const std::string& outputPath);
    static bool isReadableExtension(const std::string& path);
    static bool isWritableExtension(const std::string& path);
    static std::string supportedFormatsText();
};

} // namespace pv
