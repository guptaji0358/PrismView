#include "SceneConvert.h"
#include "AssimpFileSystem.h"
#include "ExportModel.h"

#include <assimp/Exporter.hpp>
#include <assimp/GltfMaterial.h>
#include <assimp/Importer.hpp>
#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace pv::convert_detail {
namespace {

const char* formatId(const std::string& ext) {
    static const std::map<std::string, const char*> ids = {
        {".obj", "obj"}, {".gltf", "gltf2"}, {".glb", "glb2"}, {".fbx", "fbx"},
        {".dae", "collada"}, {".3ds", "3ds"}, {".3mf", "3mf"}, {".x3d", "x3d"},
        {".x", "x"}};
    const auto found = ids.find(ext);
    return found == ids.end() ? nullptr : found->second;
}

bool isFinite(const aiScene& scene) {
    for (unsigned m = 0; m < scene.mNumMeshes; ++m) {
        const aiMesh& mesh = *scene.mMeshes[m];
        for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
            const aiVector3D& p = mesh.mVertices[i];
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
        }
    }
    return true;
}

// Moves every texture file the materials name into the scene itself, so no output depends
// on the input folder. A texture that cannot be read keeps its original name.
void embedTextures(aiScene& scene, Assimp::IOSystem& io) {
    std::vector<aiTexture*> added;
    std::map<std::string, std::string> known;
    for (unsigned m = 0; m < scene.mNumMaterials; ++m) {
        aiMaterial& material = *scene.mMaterials[m];
        for (unsigned type = 1; type <= AI_TEXTURE_TYPE_MAX; ++type) {
            const auto kind = static_cast<aiTextureType>(type);
            for (unsigned slot = 0; slot < material.GetTextureCount(kind); ++slot) {
                aiString path;
                if (material.GetTexture(kind, slot, &path) != aiReturn_SUCCESS) continue;
                const std::string name = path.C_Str();
                if (name.empty() || name[0] == '*' || scene.GetEmbeddedTexture(name.c_str())) continue;
                auto found = known.find(name);
                if (found == known.end()) {
                    // Same fallback as the viewer: a missing path is tried by file name alone.
                    std::string source = name;
                    if (!io.Exists(source.c_str())) source = fs::u8path(name).filename().u8string();
                    Assimp::IOStream* stream = io.Open(source.c_str(), "rb");
                    if (!stream) continue;
                    const size_t size = stream->FileSize();
                    auto bytes = std::make_unique<char[]>(size + sizeof(aiTexel));
                    const bool read = size > 0 && stream->Read(bytes.get(), 1, size) == size;
                    io.Close(stream);
                    if (!read) continue;

                    auto* texture = new aiTexture;
                    texture->mWidth = static_cast<unsigned>(size);
                    texture->mHeight = 0; // compressed image bytes
                    texture->pcData = new aiTexel[size / sizeof(aiTexel) + 1];
                    std::memcpy(texture->pcData, bytes.get(), size);
                    std::string hint = fs::u8path(source).extension().u8string();
                    if (!hint.empty()) hint.erase(0, 1);
                    for (char& c : hint) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (hint == "jpeg") hint = "jpg";
                    std::strncpy(texture->achFormatHint, hint.c_str(), sizeof(texture->achFormatHint) - 1);
                    texture->mFilename = aiString(fs::u8path(source).filename().u8string());
                    const std::string ref = "*" + std::to_string(scene.mNumTextures + added.size());
                    added.push_back(texture);
                    found = known.emplace(name, ref).first;
                }
                const aiString ref(found->second);
                material.AddProperty(&ref, AI_MATKEY_TEXTURE(kind, slot));
            }
        }
    }
    if (added.empty()) return;
    auto** all = new aiTexture*[scene.mNumTextures + added.size()];
    for (unsigned i = 0; i < scene.mNumTextures; ++i) all[i] = scene.mTextures[i];
    for (size_t i = 0; i < added.size(); ++i) all[scene.mNumTextures + i] = added[i];
    delete[] scene.mTextures;
    scene.mTextures = all;
    scene.mNumTextures += static_cast<unsigned>(added.size());
}

template <class Key>
std::pair<unsigned, unsigned> around(const Key* keys, unsigned count, double time, double& weight) {
    unsigned next = 0;
    while (next < count && keys[next].mTime < time) ++next;
    const unsigned b = std::min(next, count - 1);
    const unsigned a = next == 0 ? b : next - 1;
    const double span = keys[b].mTime - keys[a].mTime;
    weight = span > 0.0 ? std::min(1.0, std::max(0.0, (time - keys[a].mTime) / span)) : 0.0;
    return {a, b};
}

aiVectorKey* resample(const aiVectorKey* keys, unsigned count, const std::vector<double>& times,
                      const aiVector3D& missing) {
    auto* out = new aiVectorKey[times.size()];
    for (size_t i = 0; i < times.size(); ++i) {
        aiVector3D value = missing;
        if (count > 0) {
            double w = 0.0;
            const auto [a, b] = around(keys, count, times[i], w);
            value = keys[a].mValue + (keys[b].mValue - keys[a].mValue) * static_cast<ai_real>(w);
        }
        out[i] = aiVectorKey(times[i], value);
    }
    return out;
}

// Assimp's Collada writer stores key times as they are, and Collada counts seconds.
void timesToSeconds(aiScene& scene) {
    for (unsigned a = 0; a < scene.mNumAnimations; ++a) {
        aiAnimation& animation = *scene.mAnimations[a];
        const double ticks = animation.mTicksPerSecond > 0.0 ? animation.mTicksPerSecond : 25.0;
        for (unsigned c = 0; c < animation.mNumChannels; ++c) {
            aiNodeAnim& node = *animation.mChannels[c];
            for (unsigned k = 0; k < node.mNumPositionKeys; ++k) node.mPositionKeys[k].mTime /= ticks;
            for (unsigned k = 0; k < node.mNumRotationKeys; ++k) node.mRotationKeys[k].mTime /= ticks;
            for (unsigned k = 0; k < node.mNumScalingKeys; ++k) node.mScalingKeys[k].mTime /= ticks;
        }
        animation.mDuration /= ticks;
        animation.mTicksPerSecond = 1.0;
    }
}

// Scales the whole scene from its root, so that meshes, bones and animation stay in step.
void scaleRoot(aiNode& root, ai_real factor) {
    aiMatrix4x4 scale;
    aiMatrix4x4::Scaling(aiVector3D(factor, factor, factor), scale);
    root.mTransformation = scale * root.mTransformation;
}

// Assimp's FBX writer does not store the root node's transform: move it one level down.
void keepRootTransform(aiScene& scene) {
    aiNode* old = scene.mRootNode;
    if (old->mTransformation.IsIdentity()) return;
    auto* root = new aiNode("PrismViewScene");
    root->mNumChildren = 1;
    root->mChildren = new aiNode*[1]{old};
    old->mParent = root;
    scene.mRootNode = root;
}

// glTF bind matrices skip the skinned mesh's own node transform, but Assimp's FBX writer
// expects them relative to that node: move the vertices into node space to match.
void rebaseSkins(aiScene& scene, const aiNode& node, const aiMatrix4x4& parent, std::vector<bool>& done) {
    const aiMatrix4x4 world = parent * node.mTransformation;
    for (unsigned i = 0; i < node.mNumMeshes; ++i) {
        const unsigned index = node.mMeshes[i];
        aiMesh& mesh = *scene.mMeshes[index];
        if (done[index] || mesh.mNumBones == 0 || world.IsIdentity() || world.Determinant() == 0) continue;
        done[index] = true;
        aiMatrix4x4 toNode = world;
        toNode.Inverse();
        aiMatrix3x3 normals(world);
        normals.Transpose();
        const auto move = [&](aiVector3D* positions, aiVector3D* directions, unsigned count) {
            for (unsigned v = 0; v < count; ++v) {
                if (positions) positions[v] = toNode * positions[v];
                if (directions) directions[v] = (normals * directions[v]).NormalizeSafe();
            }
        };
        move(mesh.mVertices, mesh.mNormals, mesh.mNumVertices);
        for (unsigned a = 0; a < mesh.mNumAnimMeshes; ++a) {
            move(mesh.mAnimMeshes[a]->mVertices, mesh.mAnimMeshes[a]->mNormals, mesh.mAnimMeshes[a]->mNumVertices);
        }
        for (unsigned b = 0; b < mesh.mNumBones; ++b) mesh.mBones[b]->mOffsetMatrix = mesh.mBones[b]->mOffsetMatrix * world;
    }
    for (unsigned c = 0; c < node.mNumChildren; ++c) rebaseSkins(scene, *node.mChildren[c], world, done);
}

// Assimp's Collada writer needs position, rotation and scale keys at the same times;
// otherwise it writes references to data it left out.
void equalizeKeys(aiScene& scene) {
    for (unsigned a = 0; a < scene.mNumAnimations; ++a) {
        for (unsigned c = 0; c < scene.mAnimations[a]->mNumChannels; ++c) {
            aiNodeAnim& node = *scene.mAnimations[a]->mChannels[c];
            std::vector<double> times;
            for (unsigned k = 0; k < node.mNumPositionKeys; ++k) times.push_back(node.mPositionKeys[k].mTime);
            for (unsigned k = 0; k < node.mNumRotationKeys; ++k) times.push_back(node.mRotationKeys[k].mTime);
            for (unsigned k = 0; k < node.mNumScalingKeys; ++k) times.push_back(node.mScalingKeys[k].mTime);
            std::sort(times.begin(), times.end());
            times.erase(std::unique(times.begin(), times.end()), times.end());
            if (times.empty()) continue;

            auto* position = resample(node.mPositionKeys, node.mNumPositionKeys, times, aiVector3D(0, 0, 0));
            auto* scale = resample(node.mScalingKeys, node.mNumScalingKeys, times, aiVector3D(1, 1, 1));
            auto* rotation = new aiQuatKey[times.size()];
            for (size_t i = 0; i < times.size(); ++i) {
                aiQuaternion value;
                if (node.mNumRotationKeys > 0) {
                    double w = 0.0;
                    const auto [from, to] = around(node.mRotationKeys, node.mNumRotationKeys, times[i], w);
                    aiQuaternion::Interpolate(value, node.mRotationKeys[from].mValue, node.mRotationKeys[to].mValue,
                                              static_cast<ai_real>(w));
                }
                rotation[i] = aiQuatKey(times[i], value);
            }
            delete[] node.mPositionKeys;
            delete[] node.mRotationKeys;
            delete[] node.mScalingKeys;
            node.mPositionKeys = position;
            node.mRotationKeys = rotation;
            node.mScalingKeys = scale;
            node.mNumPositionKeys = node.mNumRotationKeys = node.mNumScalingKeys = static_cast<unsigned>(times.size());
        }
    }
}

// Assimp's 3MF writer only reads the root's direct children and ignores their transforms.
// After PreTransformVertices the meshes are in world space: give each its own child node.
void oneNodePerMesh(aiScene& scene) {
    aiNode* root = new aiNode("root");
    root->mNumChildren = scene.mNumMeshes;
    root->mChildren = new aiNode*[scene.mNumMeshes];
    for (unsigned i = 0; i < scene.mNumMeshes; ++i) {
        auto* child = new aiNode("object" + std::to_string(i));
        child->mParent = root;
        child->mNumMeshes = 1;
        child->mMeshes = new unsigned[1]{i};
        root->mChildren[i] = child;
    }
    delete scene.mRootNode;
    scene.mRootNode = root;
}

// The scene (already in world space) as plain triangle lists for PrismView's own writers.
ExportModel toExportModel(const aiScene& scene) {
    ExportModel model;
    for (unsigned m = 0; m < scene.mNumMeshes; ++m) {
        const aiMesh& mesh = *scene.mMeshes[m];
        ExportPart part;
        for (unsigned i = 0; i < mesh.mNumVertices; ++i) {
            const aiVector3D& p = mesh.mVertices[i];
            const aiVector3D n = mesh.HasNormals() ? mesh.mNormals[i] : aiVector3D(0, 1, 0);
            const aiVector3D uv = mesh.HasTextureCoords(0) ? mesh.mTextureCoords[0][i] : aiVector3D(0, 0, 0);
            part.positions.push_back({p.x, p.y, p.z});
            part.normals.push_back({n.x, n.y, n.z});
            part.uvs.push_back({uv.x, uv.y, 0});
        }
        for (unsigned f = 0; f < mesh.mNumFaces; ++f) {
            const aiFace& face = mesh.mFaces[f];
            if (face.mNumIndices == 3) part.indices.insert(part.indices.end(), face.mIndices, face.mIndices + 3);
        }
        if (mesh.mMaterialIndex < scene.mNumMaterials) {
            const aiMaterial& material = *scene.mMaterials[mesh.mMaterialIndex];
            aiColor4D color;
            if (material.Get(AI_MATKEY_COLOR_DIFFUSE, color) == aiReturn_SUCCESS) {
                part.r = color.r;
                part.g = color.g;
                part.b = color.b;
            }
            aiString path;
            if (material.GetTexture(aiTextureType_DIFFUSE, 0, &path) == aiReturn_SUCCESS && path.C_Str()[0] != '*') {
                part.texture = path.C_Str();
            }
        }
        if (!part.indices.empty()) model.parts.push_back(std::move(part));
    }
    return model;
}

// For formats that refer to images as files: writes each embedded image into
// "<name>_textures/" under `folder` and points the materials at it.
bool writeTextureFiles(aiScene& scene, const fs::path& folder, const std::string& stem, std::string& err) {
    const std::string textureDir = stem + "_textures";
    std::map<const aiTexture*, std::string> written;
    for (unsigned m = 0; m < scene.mNumMaterials; ++m) {
        aiMaterial& material = *scene.mMaterials[m];
        for (unsigned type = 1; type <= AI_TEXTURE_TYPE_MAX; ++type) {
            const auto kind = static_cast<aiTextureType>(type);
            for (unsigned slot = 0; slot < material.GetTextureCount(kind); ++slot) {
                aiString path;
                if (material.GetTexture(kind, slot, &path) != aiReturn_SUCCESS) continue;
                const aiTexture* texture = scene.GetEmbeddedTexture(path.C_Str());
                if (!texture || texture->mHeight != 0) continue; // raw pixel textures are left as they are
                auto found = written.find(texture);
                if (found == written.end()) {
                    std::string hint = texture->achFormatHint;
                    if (hint.empty()) hint = "png";
                    const std::string file = "texture" + std::to_string(written.size()) + "." + hint;
                    std::error_code ec;
                    fs::create_directories(folder / fs::u8path(textureDir), ec);
                    std::ofstream out(folder / fs::u8path(textureDir) / fs::u8path(file), std::ios::binary);
                    out.write(reinterpret_cast<const char*>(texture->pcData), texture->mWidth);
                    if (!out) {
                        err = "Could not write a texture of the converted model.";
                        return false;
                    }
                    found = written.emplace(texture, textureDir + "/" + file).first;
                }
                const aiString ref(found->second);
                material.AddProperty(&ref, AI_MATKEY_TEXTURE(kind, slot));
            }
        }
    }
    return true;
}

} // namespace

namespace {

bool sameContent(const fs::path& a, const fs::path& b) {
    std::error_code ec;
    if (fs::file_size(a, ec) != fs::file_size(b, ec) || ec) return false;
    std::ifstream left(a, std::ios::binary), right(b, std::ios::binary);
    return std::equal(std::istreambuf_iterator<char>(left), std::istreambuf_iterator<char>(),
                      std::istreambuf_iterator<char>(right));
}

} // namespace

bool publishStaged(const fs::path& staging, const fs::path& target, std::string& err) {
    // Formats converted at the same time share "<name>_textures/": move files one job at a time.
    static std::mutex publishing;
    const std::lock_guard<std::mutex> lock(publishing);
    const fs::path folder = target.parent_path().empty() ? fs::path(".") : target.parent_path();
    const std::string stem = target.stem().u8string();
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& entry : fs::recursive_directory_iterator(staging, ec)) {
        if (!entry.is_directory()) files.push_back(entry.path().lexically_relative(staging));
    }
    // Check everything before moving anything.
    for (const fs::path& relative : files) {
        const bool ownName = relative.begin()->u8string().rfind(stem, 0) == 0;
        if (!ownName && fs::exists(folder / relative, ec) && !sameContent(staging / relative, folder / relative)) {
            err = "Converting would replace " + (folder / relative).u8string() + ". Save to another folder.";
            return false;
        }
    }
    std::stable_partition(files.begin(), files.end(),
                          [&](const fs::path& f) { return f != target.filename(); });
    for (const fs::path& relative : files) {
        fs::create_directories((folder / relative).parent_path(), ec);
        if (!ec) fs::rename(staging / relative, folder / relative, ec);
        if (ec) {
            err = "Could not write " + target.u8string();
            return false;
        }
    }
    return true;
}

bool isSceneOutput(const std::string& lowerExt) {
    return formatId(lowerExt) != nullptr || isExtraOutput(lowerExt);
}

bool convertScene(const std::string& inputPath, const std::string& outputPath, size_t& vertexCount,
                  size_t& triangleCount, std::string& err) {
    const fs::path target = fs::u8path(outputPath);
    std::string ext = target.extension().u8string();
    for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const char* id = formatId(ext);
    if (!id && !isExtraOutput(ext)) {
        err = "Unsupported output format: " + outputPath;
        return false;
    }

    Assimp::Importer importer;
    importer.SetIOHandler(new FolderIOSystem(inputPath)); // the importer owns and deletes it
    importer.SetPropertyInteger(AI_CONFIG_PP_SBP_REMOVE, aiPrimitiveType_POINT | aiPrimitiveType_LINE);
    importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, false);
    unsigned steps = aiProcess_Triangulate | aiProcess_SortByPType | aiProcess_GenSmoothNormals |
                     aiProcess_JoinIdenticalVertices | aiProcess_ValidateDataStructure;
    const unsigned bake = (ext == ".3mf" || !id) ? aiProcess_PreTransformVertices : 0;
    std::string inputExt = fs::u8path(inputPath).extension().u8string();
    for (char& c : inputExt) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const aiScene* imported = importer.ReadFile(inputPath, steps);
    if (imported && imported->mRootNode) {
        // Assimp reads FBX in centimetres; every other format here is taken as metres.
        if (inputExt == ".fbx") scaleRoot(*imported->mRootNode, static_cast<ai_real>(0.01));
        if (bake) imported = importer.ApplyPostProcessing(bake);
    }
    const std::string name = fs::u8path(inputPath).filename().u8string();
    if (!imported || !imported->mRootNode || imported->mNumMeshes == 0) {
        err = "Could not read " + name + ": " +
              (*importer.GetErrorString() ? importer.GetErrorString() : "it has no triangles");
        return false;
    }
    if (!isFinite(*imported)) {
        err = "Input has a vertex that is not a finite number: " + inputPath;
        return false;
    }
    std::unique_ptr<aiScene> scene(importer.GetOrphanedScene());
    FolderIOSystem folderIo(inputPath);
    embedTextures(*scene, folderIo);
    if (ext == ".dae") {
        equalizeKeys(*scene);
        timesToSeconds(*scene);
    }
    // Assimp's FBX writer declares centimetres.
    if (ext == ".fbx") {
        if (inputExt == ".glb" || inputExt == ".gltf") {
            std::vector<bool> done(scene->mNumMeshes, false);
            rebaseSkins(*scene, *scene->mRootNode, aiMatrix4x4(), done);
        }
        scaleRoot(*scene->mRootNode, static_cast<ai_real>(100));
        keepRootTransform(*scene);
    }
    if (ext == ".3mf") oneNodePerMesh(*scene);

    vertexCount = 0;
    triangleCount = 0;
    for (unsigned m = 0; m < scene->mNumMeshes; ++m) {
        vertexCount += scene->mMeshes[m]->mNumVertices;
        triangleCount += scene->mMeshes[m]->mNumFaces;
    }

    fs::path staging = target;
    staging += ".parts";
    std::error_code ec;
    fs::remove_all(staging, ec); // left over from an interrupted run
    if (!fs::create_directories(staging, ec) || ec) {
        err = "Could not write " + outputPath;
        return false;
    }
    bool ok = true;
    // GLB stores images inside the file; the other formats get image files beside them.
    if (ext != ".glb") ok = writeTextureFiles(*scene, staging, target.stem().u8string(), err);
    if (ok && !id) {
        ok = writeExtra(ext, staging / target.filename(), toExportModel(*scene), err);
    } else if (ok) {
        Assimp::Exporter exporter;
        const std::string staged = (staging / target.filename()).u8string();
        if (exporter.Export(scene.get(), id, staged) != aiReturn_SUCCESS) {
            err = "Could not write " + outputPath + ": " + exporter.GetErrorString();
            ok = false;
        }
    }
    if (ok) ok = publishStaged(staging, target, err);
    std::error_code ignored;
    fs::remove_all(staging, ignored);
    return ok;
}

} // namespace pv::convert_detail
