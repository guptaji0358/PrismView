#pragma once

#include "SceneData.h"

#include <string>

struct aiScene;

namespace pv::assimp_detail {

// Appends one MaterialData per scene material (at least one), with their textures.
void readMaterials(const aiScene& scene, const std::string& baseDir, SceneModel& model);

} // namespace pv::assimp_detail
