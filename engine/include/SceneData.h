#pragma once

#include "MathTypes.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace pv {

struct Vertex {
    Vec3 position;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    Vec2 uv{0.0f, 0.0f};
    Vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f};
    uint16_t joints[4]{0, 0, 0, 0}; // JOINTS_0 (indices into the mesh's skin)
    float weights[4]{1.0f, 0.0f, 0.0f, 0.0f}; // WEIGHTS_0
};

// Upper bound on joints per skin the renderer uploads as one uniform array.
constexpr size_t kMaxSkinJoints = 64;

struct TextureData {
    std::string name;
    int width = 0;
    int height = 0;
    int channels = 4; // Always decoded to RGBA8
    bool srgb = false;
    std::vector<uint8_t> pixels;
};

// glTF 2.0 alphaMode. Opaque ignores base-colour alpha entirely (the spec default),
// Mask discards fragments below alphaCutoff, Blend uses base-colour alpha.
enum class AlphaMode : uint8_t { Opaque = 0, Mask = 1, Blend = 2 };

struct MaterialData {
    std::string name = "Default";
    Vec4 baseColorFactor{0.78f, 0.80f, 0.84f, 1.0f};
    float metallicFactor = 0.08f;
    float roughnessFactor = 0.45f;
    Vec3 emissiveFactor{0.0f, 0.0f, 0.0f};
    bool doubleSided = false;
    AlphaMode alphaMode = AlphaMode::Opaque;
    float alphaCutoff = 0.5f;

    int baseColorTexture = -1;
    int normalTexture = -1;
    int metallicRoughnessTexture = -1;
};

struct MeshData {
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    int materialIndex = -1;
    int nodeIndex = -1;
    int skinIndex = -1; // -1 = rigid mesh placed by its node transform
    AABB bounds;
};

// glTF skin: joint node indices and inverse bind matrices (one per joint).
struct SkinData {
    std::vector<int> joints;
    std::vector<Mat4> inverseBind;
};

struct SceneNode {
    std::string name;
    int parent = -1;
    Vec3 translation{0.0f, 0.0f, 0.0f};
    Quat rotation{0.0f, 0.0f, 0.0f, 1.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};
    Mat4 localMatrix = Mat4::identity();
    bool hasMatrix = false;
};

enum class AnimTargetPath {
    Translation,
    Rotation,
    Scale
};

struct AnimationChannel {
    int nodeIndex = -1;
    AnimTargetPath path = AnimTargetPath::Translation;
    std::vector<float> times;
    std::vector<Vec4> values; // Vec3 stored in xyz for T/S; Quat in xyzw for R
};

struct AnimationClip {
    std::string name;
    float duration = 0.0f;
    std::vector<AnimationChannel> channels;
};

struct SceneStats {
    size_t vertexCount = 0;
    size_t triangleCount = 0;
    size_t meshCount = 0;
    size_t materialCount = 0;
    size_t textureCount = 0;
    size_t animationCount = 0;
};

namespace detail {

// Resolves node world matrices for arbitrary node order (glTF allows parents
// to appear after children). Each node is resolved once; parent chains are
// walked up to a resolved ancestor and filled back down. Cycles and invalid
// parent indices are treated as roots so no transform is silently dropped.
inline std::vector<Mat4> resolveWorldMatrices(const std::vector<SceneNode>& nodes,
                                              const std::vector<Mat4>& locals) {
    const size_t n = nodes.size();
    std::vector<Mat4> world(n, Mat4::identity());
    std::vector<unsigned char> state(n, 0); // 0 = unvisited, 1 = on current chain, 2 = resolved
    std::vector<size_t> chain;

    for (size_t start = 0; start < n; ++start) {
        if (state[start] == 2) continue;

        chain.clear();
        size_t cur = start;
        while (state[cur] == 0) {
            state[cur] = 1;
            chain.push_back(cur);
            const int p = nodes[cur].parent;
            if (p < 0 || static_cast<size_t>(p) >= n) break;
            cur = static_cast<size_t>(p);
        }

        // Fill from the top of the chain downwards. A parent is used only if it
        // is already resolved, so a cycle back onto the chain is cut here.
        for (size_t k = chain.size(); k-- > 0;) {
            const size_t x = chain[k];
            const int p = nodes[x].parent;
            const bool parentReady = p >= 0 && static_cast<size_t>(p) < n && state[static_cast<size_t>(p)] == 2;
            world[x] = parentReady ? Mat4::multiply(world[static_cast<size_t>(p)], locals[x]) : locals[x];
            state[x] = 2;
        }
    }
    return world;
}

} // namespace detail

struct SceneModel {
    std::string filePath;
    std::string fileName;
    std::string formatLabel;
    uint64_t fileSizeBytes = 0;

    std::vector<MeshData> meshes;
    std::vector<MaterialData> materials;
    std::vector<TextureData> textures;
    std::vector<SceneNode> nodes;
    std::vector<AnimationClip> animations;
    std::vector<SkinData> skins;
    std::vector<std::string> warnings;

    AABB bounds;
    SceneStats stats;

    // True when the node or one of its ancestors is marked hidden (indexed by node).
    bool isNodeHidden(int nodeIndex, const std::vector<bool>& hiddenNodes) const {
        int n = nodeIndex;
        for (size_t guard = 0; n >= 0 && static_cast<size_t>(n) < nodes.size() && guard <= nodes.size(); ++guard) {
            if (static_cast<size_t>(n) < hiddenNodes.size() && hiddenNodes[static_cast<size_t>(n)]) return true;
            n = nodes[static_cast<size_t>(n)].parent;
        }
        return false;
    }

    // Joint palette for one skin, in mesh space: jointWorld * inverseBind.
    // worldMatrices must come from evaluateNodeWorldMatrices (indexed by node).
    std::vector<Mat4> evaluateSkinJointMatrices(int skinIndex, const std::vector<Mat4>& worldMatrices) const {
        std::vector<Mat4> palette;
        if (skinIndex < 0 || static_cast<size_t>(skinIndex) >= skins.size()) return palette;
        const SkinData& skin = skins[static_cast<size_t>(skinIndex)];
        palette.reserve(skin.joints.size());
        for (size_t j = 0; j < skin.joints.size(); ++j) {
            const int node = skin.joints[j];
            const Mat4 world = (node >= 0 && static_cast<size_t>(node) < worldMatrices.size())
                ? worldMatrices[static_cast<size_t>(node)]
                : Mat4::identity();
            palette.push_back(Mat4::multiply(world, skin.inverseBind[j]));
        }
        return palette;
    }

    void recomputeStatsAndBounds() {
        stats = SceneStats{};
        bounds = AABB{};

        std::vector<Mat4> locals(nodes.size(), Mat4::identity());
        for (size_t i = 0; i < nodes.size(); ++i) {
            const SceneNode& n = nodes[i];
            locals[i] = n.hasMatrix ? n.localMatrix : Mat4::fromTRS(n.translation, n.rotation, n.scale);
        }
        const std::vector<Mat4> world = detail::resolveWorldMatrices(nodes, locals);

        for (auto& mesh : meshes) {
            mesh.bounds = AABB{};
            // Skinned vertices are already in skeleton space; glTF ignores the node transform for them.
            const Mat4 xform = (mesh.skinIndex < 0 && mesh.nodeIndex >= 0 && static_cast<size_t>(mesh.nodeIndex) < world.size())
                ? world[mesh.nodeIndex]
                : Mat4::identity();
            for (const auto& v : mesh.vertices) {
                mesh.bounds.expand(v.position);
                bounds.expand(xform.transformPoint(v.position));
            }
            stats.vertexCount += mesh.vertices.size();
            stats.triangleCount += mesh.indices.size() / 3;
        }
        stats.meshCount = meshes.size();
        stats.materialCount = materials.size();
        stats.textureCount = textures.size();
        stats.animationCount = animations.size();
    }

    std::vector<Mat4> evaluateNodeWorldMatrices(int animationIndex, float timeSec) const {
        const size_t nCount = nodes.size();
        if (nCount == 0) return {};

        std::vector<Vec3> t(nCount);
        std::vector<Quat> r(nCount);
        std::vector<Vec3> s(nCount);
        std::vector<bool> animated(nCount, false);

        for (size_t i = 0; i < nCount; ++i) {
            t[i] = nodes[i].translation;
            r[i] = nodes[i].rotation;
            s[i] = nodes[i].scale;
        }

        if (animationIndex >= 0 && static_cast<size_t>(animationIndex) < animations.size()) {
            const auto& clip = animations[animationIndex];
            for (const auto& ch : clip.channels) {
                if (ch.nodeIndex < 0 || static_cast<size_t>(ch.nodeIndex) >= nCount) continue;
                if (ch.times.empty() || ch.values.empty()) continue;
                animated[ch.nodeIndex] = true;

                const size_t count = std::min(ch.times.size(), ch.values.size());
                size_t i0 = 0;
                size_t i1 = 0;
                float alpha = 0.0f;

                if (timeSec <= ch.times[0] || count == 1) {
                    i0 = i1 = 0;
                } else if (timeSec >= ch.times[count - 1]) {
                    i0 = i1 = count - 1;
                } else {
                    for (size_t k = 0; k + 1 < count; ++k) {
                        if (timeSec >= ch.times[k] && timeSec <= ch.times[k + 1]) {
                            i0 = k;
                            i1 = k + 1;
                            const float denom = ch.times[i1] - ch.times[i0];
                            alpha = (denom > 1e-6f) ? ((timeSec - ch.times[i0]) / denom) : 0.0f;
                            break;
                        }
                    }
                }

                const Vec4& v0 = ch.values[i0];
                const Vec4& v1 = ch.values[i1];
                if (ch.path == AnimTargetPath::Translation) {
                    t[ch.nodeIndex] = {
                        v0.x + (v1.x - v0.x) * alpha,
                        v0.y + (v1.y - v0.y) * alpha,
                        v0.z + (v1.z - v0.z) * alpha
                    };
                } else if (ch.path == AnimTargetPath::Scale) {
                    s[ch.nodeIndex] = {
                        v0.x + (v1.x - v0.x) * alpha,
                        v0.y + (v1.y - v0.y) * alpha,
                        v0.z + (v1.z - v0.z) * alpha
                    };
                } else if (ch.path == AnimTargetPath::Rotation) {
                    r[ch.nodeIndex] = Quat::slerp({v0.x, v0.y, v0.z, v0.w}, {v1.x, v1.y, v1.z, v1.w}, alpha);
                }
            }
        }

        std::vector<Mat4> locals(nCount, Mat4::identity());
        for (size_t i = 0; i < nCount; ++i) {
            locals[i] = (nodes[i].hasMatrix && !animated[i])
                ? nodes[i].localMatrix
                : Mat4::fromTRS(t[i], r[i], s[i]);
        }
        return detail::resolveWorldMatrices(nodes, locals);
    }

    void clear() {
        filePath.clear();
        fileName.clear();
        formatLabel.clear();
        fileSizeBytes = 0;
        meshes.clear();
        materials.clear();
        textures.clear();
        nodes.clear();
        animations.clear();
        warnings.clear();
        bounds = AABB{};
        stats = SceneStats{};
    }
};

} // namespace pv
