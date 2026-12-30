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
    int emissiveTexture = -1;
    int occlusionTexture = -1;
    float occlusionStrength = 1.0f;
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

// glTF 2.0 sampler interpolation. FBX clips are baked, so they stay Linear.
enum class AnimInterpolation {
    Linear,
    Step,
    CubicSpline
};

struct AnimationChannel {
    int nodeIndex = -1;
    AnimTargetPath path = AnimTargetPath::Translation;
    std::vector<float> times;
    std::vector<Vec4> values;        // Vec3 stored in xyz for T/S; Quat in xyzw for R
    std::vector<float> weightValues; // Flattened weights (times.size() * weightCount) for Weights
    AnimInterpolation interpolation = AnimInterpolation::Linear;
    // CubicSpline only: one tangent per value, in the same layout as values / weightValues.
    std::vector<Vec4> inTangents;
    std::vector<Vec4> outTangents;
    std::vector<float> weightInTangents;
    std::vector<float> weightOutTangents;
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
    uint64_t estimatedCpuMemoryBytes = 0;
};

// Computes orthogonalized, handedness-preserving vertex tangents (MikkTSpace-compatible
// triangle UV-derivative accumulation + Gram-Schmidt orthonormalization).
inline void computeMeshTangents(MeshData& mesh) {
    const size_t vCount = mesh.vertices.size();
    const size_t iCount = mesh.indices.size();
    if (vCount == 0 || iCount < 3) return;

    std::vector<Vec3> tan1(vCount, {0.0f, 0.0f, 0.0f});
    std::vector<Vec3> tan2(vCount, {0.0f, 0.0f, 0.0f});

    for (size_t i = 0; i + 2 < iCount; i += 3) {
        const uint32_t i0 = mesh.indices[i];
        const uint32_t i1 = mesh.indices[i + 1];
        const uint32_t i2 = mesh.indices[i + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) continue;

        const Vertex& v0 = mesh.vertices[i0];
        const Vertex& v1 = mesh.vertices[i1];
        const Vertex& v2 = mesh.vertices[i2];

        const Vec3 e1 = v1.position - v0.position;
        const Vec3 e2 = v2.position - v0.position;
        const float du1 = v1.uv.x - v0.uv.x;
        const float dv1 = v1.uv.y - v0.uv.y;
        const float du2 = v2.uv.x - v0.uv.x;
        const float dv2 = v2.uv.y - v0.uv.y;

        const float det = du1 * dv2 - du2 * dv1;
        if (std::fabs(det) < 1e-12f) continue;
        const float invDet = 1.0f / det;

        const Vec3 sdir{
            (dv2 * e1.x - dv1 * e2.x) * invDet,
            (dv2 * e1.y - dv1 * e2.y) * invDet,
            (dv2 * e1.z - dv1 * e2.z) * invDet
        };
        const Vec3 tdir{
            (du1 * e2.x - du2 * e1.x) * invDet,
            (du1 * e2.y - du2 * e1.y) * invDet,
            (du1 * e2.z - du2 * e1.z) * invDet
        };

        tan1[i0] += sdir; tan1[i1] += sdir; tan1[i2] += sdir;
        tan2[i0] += tdir; tan2[i1] += tdir; tan2[i2] += tdir;
    }

    for (size_t i = 0; i < vCount; ++i) {
        const Vec3 n = mesh.vertices[i].normal.normalized();
        const Vec3& t = tan1[i];
        // Gram-Schmidt orthogonalize T against N
        Vec3 ortho = t - n * Vec3::dot(n, t);
        const float lenSq = ortho.lengthSquared();
        if (lenSq < 1e-10f) {
            // Degenerate UV / tangent: fall back to a deterministic orthonormal tangent
            const Vec3 up = (std::fabs(n.y) < 0.99f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
            ortho = Vec3::cross(up, n).normalized();
            mesh.vertices[i].tangent = {ortho.x, ortho.y, ortho.z, 1.0f};
        } else {
            ortho = ortho / std::sqrt(lenSq);
            const float handedness = (Vec3::dot(Vec3::cross(n, ortho), tan2[i]) < 0.0f) ? -1.0f : 1.0f;
            mesh.vertices[i].tangent = {ortho.x, ortho.y, ortho.z, handedness};
        }
    }
}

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

// The two keys around a time. Step collapses to one key (alpha 0).
struct KeySpan {
    size_t i0 = 0;
    size_t i1 = 0;
    float alpha = 0.0f;
    float duration = 0.0f; // seconds between the two keys
};

inline KeySpan findKeySpan(const AnimationChannel& ch, size_t count, float timeSec) {
    KeySpan span;
    if (count <= 1 || timeSec <= ch.times[0]) return span;
    if (timeSec >= ch.times[count - 1]) {
        span.i0 = span.i1 = count - 1;
        return span;
    }
    for (size_t k = 0; k + 1 < count; ++k) {
        if (timeSec >= ch.times[k] && timeSec <= ch.times[k + 1]) {
            span.i0 = k;
            span.i1 = k + 1;
            span.duration = ch.times[k + 1] - ch.times[k];
            span.alpha = (span.duration > 1e-6f) ? ((timeSec - ch.times[k]) / span.duration) : 0.0f;
            break;
        }
    }
    if (ch.interpolation == AnimInterpolation::Step) {
        if (span.alpha >= 1.0f) span.i0 = span.i1;
        else span.i1 = span.i0;
        span.alpha = 0.0f;
    }
    return span;
}

inline bool isCubic(const AnimationChannel& ch) {
    return ch.interpolation == AnimInterpolation::CubicSpline;
}

// glTF cubic spline: tangents are per second, so they are scaled by the key spacing.
inline float hermite(float p0, float outTangent0, float p1, float inTangent1, const KeySpan& span) {
    const float a = span.alpha;
    const float a2 = a * a;
    const float a3 = a2 * a;
    return (2.0f * a3 - 3.0f * a2 + 1.0f) * p0 + span.duration * (a3 - 2.0f * a2 + a) * outTangent0 +
           (-2.0f * a3 + 3.0f * a2) * p1 + span.duration * (a3 - a2) * inTangent1;
}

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

        // Evaluate initial pose (clip 0 t=0 if animated, else rest TRS) so skinned
        // meshes with parent coordinate-system transforms (e.g. Z_UP) frame accurately.
        const std::vector<Mat4> world = evaluateNodeWorldMatrices(animations.empty() ? -1 : 0, 0.0f);

        for (auto& mesh : meshes) {
            mesh.bounds = AABB{};
            const std::vector<Mat4> palette = (mesh.skinIndex >= 0)
                ? evaluateSkinJointMatrices(mesh.skinIndex, world)
                : std::vector<Mat4>{};
            const bool useSkin = !palette.empty();
            // Skinned vertices are already in skeleton space; glTF ignores the node transform for them.
            const Mat4 xform = (!useSkin && mesh.skinIndex < 0 && mesh.nodeIndex >= 0 && static_cast<size_t>(mesh.nodeIndex) < world.size())
                ? world[mesh.nodeIndex]
                : Mat4::identity();
            for (const auto& v : mesh.vertices) {
                mesh.bounds.expand(v.position);
                if (useSkin) {
                    const float wSum = v.weights[0] + v.weights[1] + v.weights[2] + v.weights[3];
                    if (wSum > 1e-6f) {
                        Vec3 skinned{0.0f, 0.0f, 0.0f};
                        for (int k = 0; k < 4; ++k) {
                            if (v.weights[k] <= 0.0f) continue;
                            const size_t j = std::min<size_t>(v.joints[k], palette.size() - 1);
                            skinned += palette[j].transformPoint(v.position) * v.weights[k];
                        }
                        bounds.expand(skinned);
                    } else {
                        bounds.expand(v.position);
                    }
                } else {
                    bounds.expand(xform.transformPoint(v.position));
                }
            }
            stats.vertexCount += mesh.vertices.size();
            stats.triangleCount += mesh.indices.size() / 3;
        }
        stats.meshCount = meshes.size();
        stats.materialCount = materials.size();
        stats.textureCount = textures.size();
        stats.animationCount = animations.size();

        uint64_t cpuBytes = 0;
        for (const auto& mesh : meshes) {
            cpuBytes += static_cast<uint64_t>(mesh.vertices.size()) * sizeof(Vertex);
            cpuBytes += static_cast<uint64_t>(mesh.indices.size()) * sizeof(uint32_t);
            for (const auto& mt : mesh.morphTargets) {
                cpuBytes += static_cast<uint64_t>(mt.positionDeltas.size() + mt.normalDeltas.size()) * sizeof(Vec3);
            }
        }
        for (const auto& tex : textures) {
            cpuBytes += static_cast<uint64_t>(tex.pixels.size());
        }
        for (const auto& anim : animations) {
            for (const auto& ch : anim.channels) {
                cpuBytes += static_cast<uint64_t>(ch.times.size()) * sizeof(float);
                cpuBytes += static_cast<uint64_t>(ch.values.size()) * sizeof(Vec4);
                cpuBytes += static_cast<uint64_t>(ch.weightValues.size()) * sizeof(float);
                cpuBytes += static_cast<uint64_t>(ch.inTangents.size() + ch.outTangents.size()) * sizeof(Vec4);
                cpuBytes += static_cast<uint64_t>(ch.weightInTangents.size() + ch.weightOutTangents.size()) * sizeof(float);
            }
        }
        stats.estimatedCpuMemoryBytes = cpuBytes;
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
                const KeySpan span = findKeySpan(ch, count, timeSec);
                const Vec4 v0 = ch.values[span.i0];
                const Vec4 v1 = ch.values[span.i1];
                const bool cubic = isCubic(ch) && span.i0 != span.i1 &&
                                   ch.inTangents.size() >= count && ch.outTangents.size() >= count;
                Vec4 v{v0.x + (v1.x - v0.x) * span.alpha,
                       v0.y + (v1.y - v0.y) * span.alpha,
                       v0.z + (v1.z - v0.z) * span.alpha,
                       v0.w + (v1.w - v0.w) * span.alpha};
                if (cubic) {
                    const Vec4 m0 = ch.outTangents[span.i0];
                    const Vec4 m1 = ch.inTangents[span.i1];
                    v = {hermite(v0.x, m0.x, v1.x, m1.x, span), hermite(v0.y, m0.y, v1.y, m1.y, span),
                         hermite(v0.z, m0.z, v1.z, m1.z, span), hermite(v0.w, m0.w, v1.w, m1.w, span)};
                }
                if (ch.path == AnimTargetPath::Translation) {
                    t[ch.nodeIndex] = {v.x, v.y, v.z};
                } else if (ch.path == AnimTargetPath::Scale) {
                    s[ch.nodeIndex] = {v.x, v.y, v.z};
                } else if (ch.path == AnimTargetPath::Rotation) {
                    r[ch.nodeIndex] = cubic
                        ? Quat{v.x, v.y, v.z, v.w}.normalized()
                        : Quat::slerp({v0.x, v0.y, v0.z, v0.w}, {v1.x, v1.y, v1.z, v1.w}, span.alpha);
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

                const KeySpan span = findKeySpan(ch, keyCount, timeSec);
                const bool cubic = isCubic(ch) && span.i0 != span.i1 &&
                                   ch.weightInTangents.size() >= ch.weightValues.size() &&
                                   ch.weightOutTangents.size() >= ch.weightValues.size();
                const size_t applyCount = std::min(tCount, stride);
                for (size_t w = 0; w < applyCount; ++w) {
                    const float w0 = ch.weightValues[span.i0 * stride + w];
                    const float w1 = ch.weightValues[span.i1 * stride + w];
                    weights[w] = cubic
                        ? hermite(w0, ch.weightOutTangents[span.i0 * stride + w],
                                  w1, ch.weightInTangents[span.i1 * stride + w], span)
                        : w0 + (w1 - w0) * span.alpha;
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
