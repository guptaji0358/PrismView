#pragma once

#include "SceneData.h"

#include <string>

namespace pv {

// Above this many separate pieces (usually an unwelded "triangle soup") the mesh stays whole.
constexpr size_t kMaxSplitParts = 1000;

// Adds a root node named `name` for a part and returns its index.
int addPartNode(SceneModel& model, const std::string& name);

// STL has no part names: each set of triangles that shares no vertex position with the rest
// becomes its own part ("Part 1" is the largest). Appends the meshes and nodes to `model`.
// `soup` must hold three consecutive vertices per triangle.
void addConnectedParts(SceneModel& model, MeshData&& soup, const std::string& name);

} // namespace pv
