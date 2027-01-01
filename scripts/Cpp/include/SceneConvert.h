#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

namespace pv::convert_detail {

// True for the outputs written by convertScene: .obj .gltf .glb .fbx .dae .3ds .3mf .x3d
bool isSceneOutput(const std::string& lowerExt);

// Converts through Assimp, keeping materials, textures, skins and animation as far as the
// target format can store them. Files the input names are read only from its own folder.
// The output (and any .mtl, .bin or texture files) is built in a temporary folder first.
bool convertScene(const std::string& inputPath, const std::string& outputPath, size_t& vertexCount,
                  size_t& triangleCount, std::string& err);

// Moves every file built in `staging` into the folder of `target`, the model file last.
// A side file that is not named after the model never replaces a different existing file.
bool publishStaged(const std::filesystem::path& staging, const std::filesystem::path& target, std::string& err);

} // namespace pv::convert_detail
