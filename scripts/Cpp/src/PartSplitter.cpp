#include "PartSplitter.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <unordered_map>
#include <vector>

namespace pv {

namespace {

struct PositionKey {
    uint32_t x = 0, y = 0, z = 0;
    bool operator==(const PositionKey& o) const { return x == o.x && y == o.y && z == o.z; }
};

struct PositionHash {
    size_t operator()(const PositionKey& k) const {
        uint64_t h = k.x;
        h = h * 0x9E3779B97F4A7C15ULL + k.y;
        h = h * 0x9E3779B97F4A7C15ULL + k.z;
        return static_cast<size_t>(h ^ (h >> 32));
    }
};

uint32_t floatBits(float f) {
    f += 0.0f; // -0 and +0 are the same point
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

uint32_t findRoot(std::vector<uint32_t>& parent, uint32_t i) {
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

} // namespace

int addPartNode(SceneModel& model, const std::string& name) {
    SceneNode node;
    node.name = name;
    model.nodes.push_back(std::move(node));
    return static_cast<int>(model.nodes.size()) - 1;
}

void addConnectedParts(SceneModel& model, MeshData&& soup, const std::string& name) {
    const size_t triCount = soup.vertices.size() / 3;

    // Weld identical positions, joining the three corners of every triangle.
    std::unordered_map<PositionKey, uint32_t, PositionHash> welded;
    welded.reserve(triCount);
    std::vector<uint32_t> parent;
    std::vector<uint32_t> triPoint(triCount);
    for (size_t t = 0; t < triCount; ++t) {
        uint32_t ids[3];
        for (size_t k = 0; k < 3; ++k) {
            const Vec3& p = soup.vertices[t * 3 + k].position;
            const PositionKey key{floatBits(p.x), floatBits(p.y), floatBits(p.z)};
            const auto ins = welded.emplace(key, static_cast<uint32_t>(parent.size()));
            if (ins.second) parent.push_back(ins.first->second);
            ids[k] = ins.first->second;
        }
        triPoint[t] = ids[0];
        parent[findRoot(parent, ids[1])] = findRoot(parent, ids[0]);
        parent[findRoot(parent, ids[2])] = findRoot(parent, ids[0]);
    }

    // Number the pieces in the order they appear in the file.
    std::vector<int> pieceOfRoot(parent.size(), -1);
    std::vector<size_t> pieceTris;
    std::vector<int> triPiece(triCount);
    for (size_t t = 0; t < triCount; ++t) {
        int& piece = pieceOfRoot[findRoot(parent, triPoint[t])];
        if (piece < 0) {
            piece = static_cast<int>(pieceTris.size());
            pieceTris.push_back(0);
        }
        triPiece[t] = piece;
        ++pieceTris[static_cast<size_t>(piece)];
    }

    if (pieceTris.size() <= 1 || pieceTris.size() > kMaxSplitParts) {
        if (pieceTris.size() > kMaxSplitParts) {
            model.warnings.push_back("Model has " + std::to_string(pieceTris.size()) +
                                     " separate pieces; shown as one part.");
        }
        soup.nodeIndex = addPartNode(model, name);
        model.meshes.push_back(std::move(soup));
        return;
    }

    std::vector<size_t> order(pieceTris.size());
    std::iota(order.begin(), order.end(), size_t{0});
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return pieceTris[a] > pieceTris[b]; });

    const size_t first = model.meshes.size();
    std::vector<size_t> meshOfPiece(pieceTris.size());
    for (size_t rank = 0; rank < order.size(); ++rank) {
        MeshData mesh;
        mesh.name = "Part " + std::to_string(rank + 1);
        mesh.materialIndex = soup.materialIndex;
        mesh.nodeIndex = addPartNode(model, mesh.name);
        mesh.vertices.reserve(pieceTris[order[rank]] * 3);
        mesh.indices.reserve(pieceTris[order[rank]] * 3);
        meshOfPiece[order[rank]] = first + rank;
        model.meshes.push_back(std::move(mesh));
    }
    for (size_t t = 0; t < triCount; ++t) {
        MeshData& mesh = model.meshes[meshOfPiece[static_cast<size_t>(triPiece[t])]];
        for (size_t k = 0; k < 3; ++k) {
            mesh.indices.push_back(static_cast<uint32_t>(mesh.vertices.size()));
            mesh.vertices.push_back(soup.vertices[t * 3 + k]);
        }
    }
}

} // namespace pv
