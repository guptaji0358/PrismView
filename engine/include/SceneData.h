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

struct MorphTarget {
    std::string name;
    std::vector<Vec3> positionDeltas;
    std::vector<Vec3> normalDeltas;
};

struct MeshData {
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    int materialIndex = -1;
    int nodeIndex = -1;
    int skinIndex = -1; // -1 = rigid mesh placed by its node transform
    std::vector<MorphTarget> morphTargets;
    std::vector<float> defaultMorphWeights;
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
    Scale,
    Weights
};

struct AnimationChannel {
    int nodeIndex = -1;
    AnimTargetPath path = AnimTargetPath::Translation;
    std::vector<float> times;
    std::vector<Vec4> values;        // Vec3 stored in xyz for T/S; Quat in xyzw for R
    std::vector<float> weightValues; // Flattened weights (times.size() * weightCount) for Weights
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

    bool hasMorphTargets() const {
        for (const auto& mesh : meshes) {
            if (!mesh.morphTargets.empty()) return true;
        }
        return false;
    }

    // Evaluates effective morph weights for one mesh (animation curve + optional overrides).
    // Overrides use NaN to mean "no override; keep default/animated weight".
    std::vector<float> evaluateMorphWeights(
        int meshIndex,
        int animationIndex,
        float timeSec,
        const std::vector<std::vector<float>>& overrides) const {
        if (meshIndex < 0 || static_cast<size_t>(meshIndex) >= meshes.size()) return {};
        const MeshData& mesh = meshes[static_cast<size_t>(meshIndex)];
        const size_t tCount = mesh.morphTargets.size();
        if (tCount == 0) return {};

        std::vector<float> weights(tCount, 0.0f);
        for (size_t i = 0; i < tCount && i < mesh.defaultMorphWeights.size(); ++i) {
            weights[i] = mesh.defaultMorphWeights[i];
        }

        if (mesh.nodeIndex >= 0 && animationIndex >= 0 && static_cast<size_t>(animationIndex) < animations.size()) {
            const auto& clip = animations[static_cast<size_t>(animationIndex)];
            for (const auto& ch : clip.channels) {
                if (ch.path != AnimTargetPath::Weights || ch.nodeIndex != mesh.nodeIndex) continue;
                const size_t keyCount = ch.times.size();
                if (keyCount == 0 || ch.weightValues.empty()) continue;
                const size_t stride = ch.weightValues.size() / keyCount;
                if (stride == 0) continue;

                size_t i0 = 0, i1 = 0;
                float alpha = 0.0f;
                if (timeSec <= ch.times[0] || keyCount == 1) {
                    i0 = i1 = 0;
                } else if (timeSec >= ch.times[keyCount - 1]) {
                    i0 = i1 = keyCount - 1;
                } else {
                    for (size_t k = 0; k + 1 < keyCount; ++k) {
                        if (timeSec >= ch.times[k] && timeSec <= ch.times[k + 1]) {
                            i0 = k;
                            i1 = k + 1;
                            const float denom = ch.times[i1] - ch.times[i0];
                            alpha = (denom > 1e-6f) ? ((timeSec - ch.times[i0]) / denom) : 0.0f;
                            break;
                        }
                    }
                }
                const size_t applyCount = std::min(tCount, stride);
                for (size_t w = 0; w < applyCount; ++w) {
                    const float w0 = ch.weightValues[i0 * stride + w];
                    const float w1 = ch.weightValues[i1 * stride + w];
                    weights[w] = w0 + (w1 - w0) * alpha;
                }
            }
        }

        if (static_cast<size_t>(meshIndex) < overrides.size()) {
            const auto& ov = overrides[static_cast<size_t>(meshIndex)];
            for (size_t i = 0; i < tCount && i < ov.size(); ++i) {
                if (!std::isnan(ov[i])) {
                    weights[i] = std::clamp(ov[i], -1.0f, 2.0f);
                }
            }
        }
        return weights;
    }

    std::vector<Vertex> evaluateMorphedVertices(int meshIndex, const std::vector<float>& weights) const {
        if (meshIndex < 0 || static_cast<size_t>(meshIndex) >= meshes.size()) return {};
        const MeshData& mesh = meshes[static_cast<size_t>(meshIndex)];
        std::vector<Vertex> out = mesh.vertices;
        const size_t tCount = std::min(mesh.morphTargets.size(), weights.size());
        bool anyNormalDelta = false;
        for (size_t t = 0; t < tCount; ++t) {
            const float w = weights[t];
            if (std::fabs(w) < 1e-6f) continue;
            const MorphTarget& mt = mesh.morphTargets[t];
            const size_t pCount = std::min(out.size(), mt.positionDeltas.size());
            for (size_t v = 0; v < pCount; ++v) {
                out[v].position += mt.positionDeltas[v] * w;
            }
            const size_t nCount = std::min(out.size(), mt.normalDeltas.size());
            if (nCount > 0) {
                anyNormalDelta = true;
                for (size_t v = 0; v < nCount; ++v) {
                    out[v].normal += mt.normalDeltas[v] * w;
                }
            }
        }
        if (anyNormalDelta) {
            for (auto& v : out) {
                v.normal = v.normal.normalized();
            }
        }
        return out;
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
        skins.clear();
        warnings.clear();
        bounds = AABB{};
        stats = SceneStats{};
    }
};

} // namespace pv
