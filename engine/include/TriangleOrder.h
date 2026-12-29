#pragma once

#include "SceneData.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace pv {

// Reorders whole triangles so that neighbours are drawn close together and the
// GPU can reuse transformed vertices (Sander, Nehab and Barczak, "Fast Triangle
// Reordering for Vertex Locality and Reduced Overdraw", SIGGRAPH 2007).
// Vertices and each triangle's winding stay as they are.
void optimizeTriangleOrder(std::vector<uint32_t>& indices, size_t vertexCount);

// Applies it to every mesh whose picture does not depend on the draw order
// (alpha-blended meshes keep the order of the file).
void optimizeTriangleOrder(SceneModel& model);

} // namespace pv
