#include "AssimpLoader.h"
#include "AssimpFileSystem.h"
#include "AssimpInternal.h"

#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>

namespace pv {
namespace {

// A file can place one mesh on many nodes; this caps what the copies add up to.
constexpr uint64_t kMaxTotalVertices = 40'000'000;

Vec3 toVec3(const aiVector3D& v) {
    return {std::isfinite(v.x) ? v.x : 0.0f, std::isfinite(v.y) ? v.y : 0.0f, std::isfinite(v.z) ? v.z : 0.0f};
}

// Assimp matrices are row-major, Mat4 is column-major.
Mat4 toMat4(const aiMatrix4x4& a) {
    Mat4 out = Mat4::identity();
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) out.m[col * 4 + row] = a[row][col];
    }
    return out;
}

using NodeNames = std::unordered_map<std::string, int>;

// Depth-first without recursion, so a very deep hierarchy cannot overflow the stack.
void readNodes(const aiNode* root, SceneModel& model, std::vector<const aiNode*>& order, NodeNames& names) {
    std::vector<std::pair<const aiNode*, int>> stack{{root, -1}};
    while (!stack.empty()) {
        const auto [in, parent] = stack.back();
        stack.pop_back();
        const int index = static_cast<int>(model.nodes.size());

        SceneNode node;
        node.name = in->mName.length ? in->mName.C_Str() : "Node_" + std::to_string(index);
        node.parent = parent;
        node.localMatrix = toMat4(in->mTransformation);
        node.hasMatrix = true;
        aiVector3D scale, position;
        aiQuaternion rotation;
        in->mTransformation.Decompose(scale, rotation, position);
        node.translation = toVec3(position);
        node.rotation = {rotation.x, rotation.y, rotation.z, rotation.w};
        node.scale = toVec3(scale);

        names.emplace(node.name, index);
        model.nodes.push_back(std::move(node));
        order.push_back(in);
        for (unsigned i = in->mNumChildren; i-- > 0;) stack.push_back({in->mChildren[i], index});
    }
}

// Four strongest bone weights per vertex. A vertex with none follows the mesh's own node.
void readSkin(const aiMesh& in, const NodeNames& names, int nodeIndex, MeshData& mesh, SceneModel& model) {
    if (!in.HasBones() || in.mNumBones >= 65535) return;
    SkinData skin;
    std::vector<float> weights(mesh.vertices.size() * 4, 0.0f);
    std::vector<uint16_t> joints(mesh.vertices.size() * 4, 0);
    for (unsigned b = 0; b < in.mNumBones; ++b) {
        const aiBone& bone = *in.mBones[b];
        const auto found = names.find(bone.mName.C_Str());
        skin.joints.push_back(found != names.end() ? found->second : nodeIndex);
        skin.inverseBind.push_back(found != names.end() ? toMat4(bone.mOffsetMatrix) : Mat4::identity());
        for (unsigned w = 0; w < bone.mNumWeights; ++w) {
            const aiVertexWeight& vw = bone.mWeights[w];
            if (vw.mVertexId >= mesh.vertices.size() || !(vw.mWeight > 0.0f)) continue;
            float* slot = &weights[vw.mVertexId * 4];
            const size_t weakest = std::min_element(slot, slot + 4) - slot;
            if (vw.mWeight > slot[weakest]) {
                slot[weakest] = vw.mWeight;
                joints[vw.mVertexId * 4 + weakest] = static_cast<uint16_t>(b);
            }
        }
    }
    const uint16_t rigid = static_cast<uint16_t>(skin.joints.size());
    skin.joints.push_back(nodeIndex);
    skin.inverseBind.push_back(Mat4::identity());

    for (size_t v = 0; v < mesh.vertices.size(); ++v) {
        Vertex& out = mesh.vertices[v];
        const float sum = weights[v * 4] + weights[v * 4 + 1] + weights[v * 4 + 2] + weights[v * 4 + 3];
        for (int k = 0; k < 4; ++k) {
            out.joints[k] = sum > 1e-6f ? joints[v * 4 + k] : rigid;
            out.weights[k] = sum > 1e-6f ? weights[v * 4 + k] / sum : (k == 0 ? 1.0f : 0.0f);
        }
    }
    mesh.skinIndex = static_cast<int>(model.skins.size());
    model.skins.push_back(std::move(skin));
}

bool readMesh(const aiMesh& in, MeshData& mesh) {
    if (!in.HasPositions() || !in.HasFaces()) return false;
    mesh.vertices.resize(in.mNumVertices);
    for (unsigned i = 0; i < in.mNumVertices; ++i) {
        Vertex& v = mesh.vertices[i];
        v.position = toVec3(in.mVertices[i]);
        if (in.HasNormals()) v.normal = toVec3(in.mNormals[i]).normalized();
        if (in.HasTextureCoords(0)) v.uv = {in.mTextureCoords[0][i].x, in.mTextureCoords[0][i].y};
    }
    mesh.indices.reserve(static_cast<size_t>(in.mNumFaces) * 3);
    for (unsigned f = 0; f < in.mNumFaces; ++f) {
        const aiFace& face = in.mFaces[f];
        if (face.mNumIndices != 3) continue;
        const unsigned* id = face.mIndices;
        if (id[0] >= in.mNumVertices || id[1] >= in.mNumVertices || id[2] >= in.mNumVertices) continue;
        mesh.indices.insert(mesh.indices.end(), id, id + 3);
    }
    if (in.HasTextureCoords(0)) computeMeshTangents(mesh);
    return !mesh.indices.empty();
}

void readAnimations(const aiScene& scene, const NodeNames& names, SceneModel& model) {
    for (unsigned a = 0; a < scene.mNumAnimations; ++a) {
        const aiAnimation& in = *scene.mAnimations[a];
        const double rate = in.mTicksPerSecond > 0.0 ? in.mTicksPerSecond : 25.0;
        AnimationClip clip;
        clip.name = in.mName.length ? in.mName.C_Str() : "Animation_" + std::to_string(a + 1);

        for (unsigned c = 0; c < in.mNumChannels; ++c) {
            const aiNodeAnim& node = *in.mChannels[c];
            const auto found = names.find(node.mNodeName.C_Str());
            if (found == names.end()) continue;

            auto add = [&](AnimTargetPath path, unsigned count, auto keyAt, auto valueOf) {
                AnimationChannel channel;
                channel.nodeIndex = found->second;
                channel.path = path;
                for (unsigned k = 0; k < count; ++k) {
                    const auto& key = keyAt(k);
                    const float time = static_cast<float>(key.mTime / rate);
                    if (!std::isfinite(time)) continue;
                    channel.times.push_back(time);
                    channel.values.push_back(valueOf(key.mValue));
                    clip.duration = std::max(clip.duration, time);
                }
                if (!channel.times.empty()) clip.channels.push_back(std::move(channel));
            };
            auto vector = [](const aiVector3D& v) { return Vec4{v.x, v.y, v.z, 0.0f}; };
            add(AnimTargetPath::Translation, node.mNumPositionKeys,
                [&](unsigned k) -> const aiVectorKey& { return node.mPositionKeys[k]; }, vector);
            add(AnimTargetPath::Rotation, node.mNumRotationKeys,
                [&](unsigned k) -> const aiQuatKey& { return node.mRotationKeys[k]; },
                [](const aiQuaternion& q) { return Vec4{q.x, q.y, q.z, q.w}; });
            add(AnimTargetPath::Scale, node.mNumScalingKeys,
                [&](unsigned k) -> const aiVectorKey& { return node.mScalingKeys[k]; }, vector);
        }
        if (!clip.channels.empty()) model.animations.push_back(std::move(clip));
    }
}

} // namespace

bool loadWithAssimp(const std::string& utf8Path, SceneModel& model, std::string& error) {
    Assimp::Importer importer;
    importer.SetIOHandler(new FolderIOSystem(utf8Path)); // the importer owns and deletes it
    importer.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
    importer.SetPropertyFloat(AI_CONFIG_PP_GSN_MAX_SMOOTHING_ANGLE, 60.0f);

    const std::string name = std::filesystem::u8path(utf8Path).filename().u8string();
    const aiScene* scene = importer.ReadFile(
        utf8Path, aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_GenSmoothNormals |
                      aiProcess_JoinIdenticalVertices | aiProcess_ValidateDataStructure | aiProcess_GenUVCoords |
                      aiProcess_TransformUVCoords | aiProcess_FlipUVs);
    if (!scene || !scene->mRootNode) {
        error = "Could not read " + name + ": " + importer.GetErrorString();
        return false;
    }

    const std::string baseDir = std::filesystem::u8path(utf8Path).parent_path().u8string();
    assimp_detail::readMaterials(*scene, baseDir, model);

    std::vector<const aiNode*> order;
    NodeNames names;
    readNodes(scene->mRootNode, model, order, names);

    uint64_t total = 0;
    for (size_t n = 0; n < order.size(); ++n) {
        for (unsigned i = 0; i < order[n]->mNumMeshes; ++i) {
            const unsigned id = order[n]->mMeshes[i];
            if (id >= scene->mNumMeshes) continue;
            const aiMesh& in = *scene->mMeshes[id];
            total += in.mNumVertices;
            if (total > kMaxTotalVertices) {
                error = name + " is too large to load.";
                return false;
            }
            MeshData mesh;
            mesh.name = in.mName.length ? in.mName.C_Str() : model.nodes[n].name;
            mesh.nodeIndex = static_cast<int>(n);
            mesh.materialIndex = in.mMaterialIndex < model.materials.size() ? static_cast<int>(in.mMaterialIndex) : 0;
            if (!readMesh(in, mesh)) continue;
            readSkin(in, names, mesh.nodeIndex, mesh, model);
            model.meshes.push_back(std::move(mesh));
        }
    }
    if (model.meshes.empty()) {
        error = name + " contains no triangles (point clouds, curves and motion-only files are not shown).";
        return false;
    }

    readAnimations(*scene, names, model);
    model.recomputeStatsAndBounds();
    return true;
}

} // namespace pv
