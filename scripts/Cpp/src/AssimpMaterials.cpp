#include "AssimpInternal.h"
#include "AssimpLoader.h"
#include "CoreBridge.h"

#include <assimp/material.h>
#include <assimp/scene.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>

namespace fs = std::filesystem;

namespace pv::assimp_detail {
namespace {

constexpr uint64_t kMaxTextureFileBytes = 256ull * 1024ull * 1024ull;

bool decodeExternal(const std::string& baseDir, std::string ref, bool srgb, TextureData& out) {
    // Exporters often store absolute or file:// paths from the author's machine: fall back to
    // the same file name inside the model folder. Nothing outside that folder is read.
    std::replace(ref.begin(), ref.end(), '\\', '/');
    std::string path = CoreBridge::resolveRelativePath(baseDir, ref);
    std::error_code ec;
    if (path.empty() || !fs::is_regular_file(fs::u8path(path), ec)) {
        const std::string name = ref.substr(ref.find_last_of('/') + 1);
        path = CoreBridge::resolveRelativePath(baseDir, name);
    }
    if (path.empty() || !fs::is_regular_file(fs::u8path(path), ec)) return false;
    const uint64_t size = fs::file_size(fs::u8path(path), ec);
    if (ec || size == 0 || size > kMaxTextureFileBytes) return false;
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    std::ifstream file(fs::u8path(path), std::ios::binary);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(size))) return false;
    return decodeImageFromMemory(bytes.data(), bytes.size(), fs::u8path(path).filename().u8string(), srgb, out);
}

bool decodeEmbedded(const aiTexture& tex, const std::string& name, bool srgb, TextureData& out) {
    if (!tex.pcData || tex.mWidth == 0) return false;
    if (tex.mHeight == 0) { // a compressed image file of mWidth bytes
        return decodeImageFromMemory(reinterpret_cast<const uint8_t*>(tex.pcData), tex.mWidth, name, srgb, out);
    }
    const uint64_t count = static_cast<uint64_t>(tex.mWidth) * tex.mHeight;
    if (count > (1ull << 26)) return false;
    out.name = name;
    out.width = static_cast<int>(tex.mWidth);
    out.height = static_cast<int>(tex.mHeight);
    out.srgb = srgb;
    out.pixels.reserve(static_cast<size_t>(count) * 4);
    for (uint64_t i = 0; i < count; ++i) {
        const aiTexel& t = tex.pcData[i];
        out.pixels.insert(out.pixels.end(), {t.r, t.g, t.b, t.a});
    }
    return true;
}

} // namespace

void readMaterials(const aiScene& scene, const std::string& baseDir, SceneModel& model) {
    std::map<std::pair<std::string, bool>, int> cache;

    auto texture = [&](const aiMaterial& mat, aiTextureType type, bool srgb) {
        aiString path;
        if (mat.GetTexture(type, 0, &path) != aiReturn_SUCCESS || path.length == 0) return -1;
        const std::string ref = path.C_Str();
        const auto key = std::make_pair(ref, srgb);
        if (const auto it = cache.find(key); it != cache.end()) return it->second;

        TextureData data;
        const aiTexture* embedded = scene.GetEmbeddedTexture(ref.c_str());
        const bool ok = embedded ? decodeEmbedded(*embedded, ref, srgb, data) : decodeExternal(baseDir, ref, srgb, data);
        int index = -1;
        if (ok) {
            index = static_cast<int>(model.textures.size());
            model.textures.push_back(std::move(data));
        } else {
            model.warnings.push_back("Missing or unsupported texture: " + ref);
        }
        cache[key] = index;
        return index;
    };

    for (unsigned i = 0; i < scene.mNumMaterials; ++i) {
        const aiMaterial& in = *scene.mMaterials[i];
        MaterialData m;
        aiString name;
        m.name = in.Get(AI_MATKEY_NAME, name) == aiReturn_SUCCESS && name.length ? name.C_Str()
                                                                                : "Material_" + std::to_string(i);
        // Many of these formats come from CAD or game tools with mixed winding.
        m.doubleSided = true;
        m.metallicFactor = 0.1f;
        m.roughnessFactor = 0.55f;
        in.Get(AI_MATKEY_METALLIC_FACTOR, m.metallicFactor);
        in.Get(AI_MATKEY_ROUGHNESS_FACTOR, m.roughnessFactor);

        aiColor4D color;
        if (in.Get(AI_MATKEY_BASE_COLOR, color) == aiReturn_SUCCESS ||
            in.Get(AI_MATKEY_COLOR_DIFFUSE, color) == aiReturn_SUCCESS) {
            m.baseColorFactor = {color.r, color.g, color.b, 1.0f};
        }
        float opacity = 1.0f;
        // Some exporters write 0 for a fully opaque material, so 0 is not honoured.
        if (in.Get(AI_MATKEY_OPACITY, opacity) == aiReturn_SUCCESS && opacity > 0.001f && opacity < 0.999f) {
            m.baseColorFactor.w = opacity;
            m.alphaMode = AlphaMode::Blend;
        }
        aiColor3D emissive;
        if (in.Get(AI_MATKEY_COLOR_EMISSIVE, emissive) == aiReturn_SUCCESS) {
            m.emissiveFactor = {emissive.r, emissive.g, emissive.b};
        }

        m.baseColorTexture = texture(in, aiTextureType_BASE_COLOR, true);
        if (m.baseColorTexture < 0) m.baseColorTexture = texture(in, aiTextureType_DIFFUSE, true);
        // A textured material often carries a grey or black diffuse colour that would darken the texture.
        if (m.baseColorTexture >= 0) m.baseColorFactor = {1.0f, 1.0f, 1.0f, m.baseColorFactor.w};
        m.normalTexture = texture(in, aiTextureType_NORMALS, false);
        m.emissiveTexture = texture(in, aiTextureType_EMISSIVE, true);
        model.materials.push_back(m);
    }
    if (model.materials.empty()) model.materials.push_back(MaterialData{});
}

} // namespace pv::assimp_detail
