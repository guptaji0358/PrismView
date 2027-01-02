#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace pv {

// Built-in mesh converter. Uses PrismView's own readers and writers.
// Blender is optional: it is needed only for .blend input, and only when a
// Blender executable is found (see findBlender). Without it, .blend input fails
// with a "Blender not found" error that the UI turns into a question to the user.
//
// Readable: .obj, .stl (ASCII and binary), .ply (ASCII and binary little-endian),
//           .gltf, .glb, .fbx (through ModelLoader); .blend (via installed Blender).
// Writable: .obj, .gltf, .glb, .fbx, .dae, .3ds, .3mf, .x3d (materials, textures and animation
//           are kept as far as the format stores them; see SceneConvert.h), .stl and .ply
//           (geometry only, flattened at the rest pose), and through Blender .usd .usda .usdc
//           .usdz .abc .blend. Blender also writes .fbx when it is installed.
//           Every other readable format is written too (ExportModel.h): shape, colour and diffuse
//           texture only; .hmp and .ter keep the top surface as a height map.
struct ConvertResult {
    bool ok = false;
    std::string error;
    bool blenderMissing = false; // .blend input and no Blender executable was found
    size_t vertexCount = 0;
    size_t triangleCount = 0;
};

class MeshConverter {
public:
    // Progress is reported in fixed steps: 1 = reading, 2 = preparing, 3 = writing.
    // `label` describes the step for display. Called on the converting thread.
    using ProgressFn = std::function<void(int step, int stepCount, const std::string& label)>;
    static constexpr int kProgressSteps = 3;

    static ConvertResult convert(const std::string& inputPath, const std::string& outputPath,
                                 const ProgressFn& progress = nullptr);
    // True when Blender writes this output (if one is installed).
    static bool writesWithBlender(const std::string& inputPath, const std::string& outputPath);
    // Writes several such outputs in one Blender run; results are in the order of `outputs`.
    // Needs an installed Blender and a readable input.
    static std::vector<ConvertResult> convertTogetherWithBlender(const std::string& inputPath,
                                                                 const std::vector<std::string>& outputs);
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
    // Stops a running Blender export. Stays set until cleared with false.
    static void setCancelRequested(bool cancel);
};

} // namespace pv
