#include "TriangleOrder.h"

namespace pv {

namespace {
// Smaller than the post-transform cache of any current GPU, so the order suits all of them.
constexpr uint32_t kCacheSize = 16;
} // namespace

void optimizeTriangleOrder(std::vector<uint32_t>& indices, size_t vertexCount) {
    const size_t triCount = indices.size() / 3;
    if (triCount < 2 || indices.size() % 3 != 0 || vertexCount == 0) return;
    for (const uint32_t i : indices) {
        if (i >= vertexCount) return;
    }

    // Triangles around each vertex, as one flat list with offsets.
    std::vector<uint32_t> live(vertexCount, 0); // triangles not yet written
    for (const uint32_t i : indices) ++live[i];
    std::vector<uint32_t> offset(vertexCount + 1, 0);
    for (size_t v = 0; v < vertexCount; ++v) offset[v + 1] = offset[v] + live[v];
    std::vector<uint32_t> around(indices.size());
    std::vector<uint32_t> fill(offset.begin(), offset.end() - 1);
    for (size_t k = 0; k < indices.size(); ++k) {
        around[fill[indices[k]]++] = static_cast<uint32_t>(k / 3);
    }

    std::vector<uint32_t> entered(vertexCount, 0); // time the vertex entered the cache
    std::vector<bool> written(triCount, false);
    std::vector<uint32_t> out;
    out.reserve(indices.size());
    std::vector<uint32_t> recent; // fall-back vertices when the fan runs out
    std::vector<uint32_t> ring;
    uint32_t time = kCacheSize + 1;
    size_t cursor = 0;
    size_t fan = indices[0];

    while (fan != vertexCount) {
        ring.clear();
        for (uint32_t a = offset[fan]; a < offset[fan + 1]; ++a) {
            const uint32_t t = around[a];
            if (written[t]) continue;
            written[t] = true;
            for (int c = 0; c < 3; ++c) {
                const uint32_t v = indices[size_t(t) * 3 + c];
                out.push_back(v);
                recent.push_back(v);
                ring.push_back(v);
                --live[v];
                if (time - entered[v] > kCacheSize) entered[v] = time++;
            }
        }

        // Next fan: the vertex that will still be cached after its triangles are drawn.
        fan = vertexCount;
        int64_t best = -1;
        for (const uint32_t v : ring) {
            if (live[v] == 0) continue;
            const uint32_t age = time - entered[v];
            const int64_t priority = (age + 2 * live[v] <= kCacheSize) ? age : 0;
            if (priority > best) {
                best = priority;
                fan = v;
            }
        }
        while (fan == vertexCount && !recent.empty()) {
            if (live[recent.back()] > 0) fan = recent.back();
            recent.pop_back();
        }
        while (fan == vertexCount && cursor < vertexCount) {
            if (live[cursor] > 0) fan = cursor;
            ++cursor;
        }
    }

    if (out.size() == indices.size()) indices.swap(out);
}

void optimizeTriangleOrder(SceneModel& model) {
    for (auto& mesh : model.meshes) {
        const int m = mesh.materialIndex;
        if (m >= 0 && static_cast<size_t>(m) < model.materials.size() &&
            model.materials[m].alphaMode == AlphaMode::Blend) {
            continue;
        }
        optimizeTriangleOrder(mesh.indices, mesh.vertices.size());
    }
}

} // namespace pv
