#pragma once

#include "SceneData.h"

#include <string>

namespace pv {

// Fills `model` from any format in formats::kAssimp. Files the model refers to are only read
// from the model's own folder. Loads meshes, materials, textures, nodes, skins and node
// animation; vertex (morph) animation and vertex colours are not read.
bool loadWithAssimp(const std::string& utf8Path, SceneModel& model, std::string& error);

// Implemented in ModelLoader.cpp, next to the stb_image implementation.
bool decodeImageFromMemory(const uint8_t* data, size_t size, const std::string& name, bool srgb, TextureData& out);

} // namespace pv
