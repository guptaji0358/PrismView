#pragma once

#include <string>

namespace pv::formats {

// Lower-case extensions without the dot. scripts/Rust/src/lib.rs keeps the same lists for probing;
// test_engine.cpp checks that every entry here is accepted there.

// Read by PrismView's own loaders.
inline constexpr const char* kNative[] = {"glb", "gltf", "fbx", "obj", "stl", "ply"};

// Read through Assimp (AssimpLoader.cpp).
inline constexpr const char* kAssimp[] = {
    "3ds", "3mf", "ac", "amf", "ase", "b3d", "cob", "dae", "dxf", "hmp", "ifc", "iqm", "irr", "irrmesh",
    "lwo", "lws", "md2", "md3", "md5mesh", "mdc", "mdl", "ms3d", "ndo", "nff", "off", "pmx", "q3o", "q3s",
    "sib", "smd", "ter", "x", "x3d", "xgl", "zgl"};

// Exported to GLB by an installed Blender first (BlenderExport.cpp).
inline constexpr const char* kBlender[] = {"blend", "usd", "usda", "usdc", "usdz", "abc"};

template <size_t N>
inline bool contains(const char* const (&list)[N], const std::string& ext) {
    for (const char* item : list) {
        if (ext == item) return true;
    }
    return false;
}

inline bool isBlenderInput(const std::string& ext) { return contains(kBlender, ext); }

} // namespace pv::formats
