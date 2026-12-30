#include "FbxLoader.h"
#include "CoreBridge.h"
#include "SceneData.h"

#if defined(PV_HAS_UFBX) && PV_HAS_UFBX
#include "ufbx.h"
#include "stb_image.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string ufbxStr(ufbx_string s) {
    return (s.data && s.length > 0) ? std::string(s.data, s.length) : std::string();
}

std::string fileNameUtf8(const std::string& pathStr) {
    const fs::path p = fs::u8path(pathStr);
    return p.filename().u8string();
}

std::string dirNameUtf8(const std::string& pathStr) {
    const fs::path p = fs::u8path(pathStr);
    return p.parent_path().u8string();
}

bool readFileBytes(const std::string& pathStr, std::vector<uint8_t>& out) {
    std::ifstream file(fs::u8path(pathStr), std::ios::binary | std::ios::ate);
    if (!file) return false;
    const std::streamsize sz = file.tellg();
    if (sz <= 0 || static_cast<size_t>(sz) > static_cast<size_t>(INT_MAX)) return false;
    file.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    return static_cast<bool>(file.read(reinterpret_cast<char*>(out.data()), sz));
}

int loadTextureFromUfbx(
    const ufbx_texture* tex,
    const std::string& baseDir,
    bool srgb,
    pv::SceneModel& model,
    std::unordered_map<std::string, int>& cache) {
    if (!tex) return -1;

    const std::string relName = ufbxStr(tex->relative_filename);
    const std::string rawName = ufbxStr(tex->filename);
    const std::string displayName = !relName.empty() ? fileNameUtf8(relName) : fileNameUtf8(rawName);
    const std::string cacheKey = (srgb ? "s:" : "l:") + std::to_string(reinterpret_cast<uintptr_t>(tex));
    if (auto it = cache.find(cacheKey); it != cache.end()) {
        return it->second;
    }

    int w = 0, h = 0, comp = 0;
    unsigned char* pixels = nullptr;

    if (tex->content.data && tex->content.size > 0 && tex->content.size <= static_cast<size_t>(INT_MAX)) {
        pixels = stbi_load_from_memory(
            static_cast<const unsigned char*>(tex->content.data),
            static_cast<int>(tex->content.size),
            &w, &h, &comp, 4);
    } else if (!relName.empty()) {
        const std::string resolved = pv::CoreBridge::resolveRelativePath(baseDir, relName);
        if (resolved.empty()) {
            model.warnings.push_back("Rejected unsafe or invalid FBX external texture path: " + relName);
        } else {
            std::vector<uint8_t> bytes;
            if (readFileBytes(resolved, bytes)) {
                pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &comp, 4);
            } else {
                model.warnings.push_back("Missing FBX texture: " + resolved);
            }
        }
    }

    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        cache[cacheKey] = -1;
        return -1;
    }

    pv::TextureData out;
    out.name = displayName.empty() ? "FBX Texture" : displayName;
    out.width = w;
    out.height = h;
    out.channels = 4;
    out.srgb = srgb;
    out.pixels.assign(pixels, pixels + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    stbi_image_free(pixels);

    const int idx = static_cast<int>(model.textures.size());
    model.textures.push_back(std::move(out));
    cache[cacheKey] = idx;
    return idx;
}

pv::Mat4 toMat4(const ufbx_matrix& m) {
    pv::Mat4 out;
    out.m[0] = static_cast<float>(m.cols[0].x);
    out.m[1] = static_cast<float>(m.cols[0].y);
    out.m[2] = static_cast<float>(m.cols[0].z);
    out.m[3] = 0.0f;

    out.m[4] = static_cast<float>(m.cols[1].x);
    out.m[5] = static_cast<float>(m.cols[1].y);
    out.m[6] = static_cast<float>(m.cols[1].z);
    out.m[7] = 0.0f;

    out.m[8] = static_cast<float>(m.cols[2].x);
    out.m[9] = static_cast<float>(m.cols[2].y);
    out.m[10] = static_cast<float>(m.cols[2].z);
    out.m[11] = 0.0f;

    out.m[12] = static_cast<float>(m.cols[3].x);
    out.m[13] = static_cast<float>(m.cols[3].y);
    out.m[14] = static_cast<float>(m.cols[3].z);
    out.m[15] = 1.0f;
    return out;
}

} // namespace
#endif

namespace pv {

bool FbxLoader::isAvailable() {
#if defined(PV_HAS_UFBX) && PV_HAS_UFBX
    return true;
#else
    return false;
#endif
}

std::string FbxLoader::unavailableReason() {
    return "FBX import requires vendored ufbx (third_party/ufbx.h and third_party/ufbx.c).";
}

LoadResult FbxLoader::loadFromFile(const std::string& utf8Path) {
#if defined(PV_HAS_UFBX) && PV_HAS_UFBX
    ufbx_load_opts opts{};
    opts.target_axes = ufbx_axes_right_handed_y_up;
    opts.target_unit_meters = 1.0f;
    opts.generate_missing_normals = true;
    opts.ignore_embedded = false;

    ufbx_error error{};
    // Owned here so that a bad_alloc further down does not leak the parsed scene.
    const std::unique_ptr<ufbx_scene, void (*)(ufbx_scene*)> owner(
        ufbx_load_file(utf8Path.c_str(), &opts, &error), &ufbx_free_scene);
    ufbx_scene* const scene = owner.get();
    if (!scene) {
        char buf[512];
        ufbx_format_error(buf, sizeof(buf), &error);
        return {false, nullptr, std::string("Failed to load FBX: ") + buf};
    }

    auto model = std::make_unique<SceneModel>();
    model->filePath = utf8Path;
    model->fileName = fileNameUtf8(utf8Path);
    model->formatLabel = "Autodesk FBX (.fbx)";
    std::error_code ec;
    const auto sz = fs::file_size(fs::u8path(utf8Path), ec);
    if (!ec) model->fileSizeBytes = static_cast<uint64_t>(sz);

    const std::string baseDir = dirNameUtf8(utf8Path);
    std::unordered_map<std::string, int> texCache;

    // 1. Materials
    std::unordered_map<const ufbx_material*, int> matMap;
    for (size_t i = 0; i < scene->materials.count; ++i) {
        const ufbx_material* fm = scene->materials.data[i];
        MaterialData md;
        const std::string nm = ufbxStr(fm->name);
        md.name = nm.empty() ? ("FBX Material " + std::to_string(i)) : nm;

        if (fm->pbr.base_color.has_value) {
            md.baseColorFactor = {
                static_cast<float>(fm->pbr.base_color.value_vec4.x),
                static_cast<float>(fm->pbr.base_color.value_vec4.y),
                static_cast<float>(fm->pbr.base_color.value_vec4.z),
                static_cast<float>(fm->pbr.base_color.value_vec4.w)
            };
        } else if (fm->fbx.diffuse_color.has_value) {
            md.baseColorFactor = {
                static_cast<float>(fm->fbx.diffuse_color.value_vec4.x),
                static_cast<float>(fm->fbx.diffuse_color.value_vec4.y),
                static_cast<float>(fm->fbx.diffuse_color.value_vec4.z),
                1.0f
            };
        }
        if (fm->pbr.metalness.has_value) {
            md.metallicFactor = std::clamp(static_cast<float>(fm->pbr.metalness.value_real), 0.0f, 1.0f);
        }
        if (fm->pbr.roughness.has_value) {
            md.roughnessFactor = std::clamp(static_cast<float>(fm->pbr.roughness.value_real), 0.04f, 1.0f);
        }
        if (fm->pbr.emission_color.has_value) {
            const float factor = fm->pbr.emission_factor.has_value ? static_cast<float>(fm->pbr.emission_factor.value_real) : 1.0f;
            md.emissiveFactor = {
                static_cast<float>(fm->pbr.emission_color.value_vec3.x) * factor,
                static_cast<float>(fm->pbr.emission_color.value_vec3.y) * factor,
                static_cast<float>(fm->pbr.emission_color.value_vec3.z) * factor
            };
        }

        const ufbx_texture* baseTex = fm->pbr.base_color.texture ? fm->pbr.base_color.texture : fm->fbx.diffuse_color.texture;
        if (baseTex) {
            md.baseColorTexture = loadTextureFromUfbx(baseTex, baseDir, true, *model, texCache);
        }
        const ufbx_texture* normTex = fm->pbr.normal_map.texture ? fm->pbr.normal_map.texture : fm->fbx.normal_map.texture;
        if (normTex) {
            md.normalTexture = loadTextureFromUfbx(normTex, baseDir, false, *model, texCache);
        }
        const ufbx_texture* emissiveTex = fm->pbr.emission_color.texture ? fm->pbr.emission_color.texture : fm->fbx.emission_color.texture;
        if (emissiveTex) {
            md.emissiveTexture = loadTextureFromUfbx(emissiveTex, baseDir, true, *model, texCache);
        }
        if (fm->pbr.ambient_occlusion.texture) {
            md.occlusionTexture = loadTextureFromUfbx(fm->pbr.ambient_occlusion.texture, baseDir, false, *model, texCache);
        }

        matMap[fm] = static_cast<int>(model->materials.size());
        model->materials.push_back(std::move(md));
    }

    if (model->materials.empty()) {
        model->materials.push_back(MaterialData{});
    }

    // 2. Nodes
    std::unordered_map<const ufbx_node*, int> nodeMap;
    model->nodes.reserve(scene->nodes.count);
    for (size_t i = 0; i < scene->nodes.count; ++i) {
        const ufbx_node* fn = scene->nodes.data[i];
        nodeMap[fn] = static_cast<int>(i);
        SceneNode node;
        node.name = ufbxStr(fn->name);
        node.translation = {
            static_cast<float>(fn->local_transform.translation.x),
            static_cast<float>(fn->local_transform.translation.y),
            static_cast<float>(fn->local_transform.translation.z)
        };
        node.rotation = {
            static_cast<float>(fn->local_transform.rotation.x),
            static_cast<float>(fn->local_transform.rotation.y),
            static_cast<float>(fn->local_transform.rotation.z),
            static_cast<float>(fn->local_transform.rotation.w)
        };
        node.scale = {
            static_cast<float>(fn->local_transform.scale.x),
            static_cast<float>(fn->local_transform.scale.y),
            static_cast<float>(fn->local_transform.scale.z)
        };
        node.localMatrix = toMat4(fn->node_to_parent);
        node.hasMatrix = true;
        model->nodes.push_back(std::move(node));
    }
    for (size_t i = 0; i < scene->nodes.count; ++i) {
        const ufbx_node* fn = scene->nodes.data[i];
        if (fn->parent) {
            if (auto it = nodeMap.find(fn->parent); it != nodeMap.end()) {
                model->nodes[i].parent = it->second;
            }
        }
    }

    // 3. Meshes (one MeshData per material part per node instance)
    std::vector<uint32_t> triIndices;
    for (size_t i = 0; i < scene->nodes.count; ++i) {
        const ufbx_node* fn = scene->nodes.data[i];
        if (!fn->mesh) continue;
        const ufbx_mesh* fm = fn->mesh;
        const int nodeIdx = static_cast<int>(i);

        const size_t partCount = fm->material_parts.count > 0 ? fm->material_parts.count : 1;
        for (size_t p = 0; p < partCount; ++p) {
            MeshData md;
            const std::string nm = ufbxStr(fn->name);
            md.name = nm.empty() ? ("FBX Mesh " + std::to_string(model->meshes.size())) : nm;
            md.nodeIndex = nodeIdx;

            int matIdx = 0;
            if (fm->material_parts.count > 0) {
                const ufbx_mesh_part& part = fm->material_parts.data[p];
                if (part.index < fm->materials.count && fm->materials.data[part.index]) {
                    if (auto it = matMap.find(fm->materials.data[part.index]); it != matMap.end()) {
                        matIdx = it->second;
                    }
                }
                if (part.num_triangles == 0) continue;
                md.vertices.reserve(part.num_triangles * 3);
                md.indices.reserve(part.num_triangles * 3);

                for (size_t f = 0; f < part.face_indices.count; ++f) {
                    const ufbx_face face = fm->faces.data[part.face_indices.data[f]];
                    const size_t maxTris = face.num_indices >= 3 ? (face.num_indices - 2) : 0;
                    triIndices.resize(maxTris * 3);
                    const size_t numTris = ufbx_triangulate_face(triIndices.data(), triIndices.size(), fm, face);
                    for (size_t ti = 0; ti < numTris * 3; ++ti) {
                        const uint32_t corner = triIndices[ti];
                        Vertex v{};
                        const ufbx_vec3 pos = ufbx_get_vertex_vec3(&fm->vertex_position, corner);
                        v.position = {static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z)};
                        if (fm->vertex_normal.exists) {
                            const ufbx_vec3 nrm = ufbx_get_vertex_vec3(&fm->vertex_normal, corner);
                            v.normal = Vec3{static_cast<float>(nrm.x), static_cast<float>(nrm.y), static_cast<float>(nrm.z)}.normalized();
                        }
                        if (fm->vertex_uv.exists) {
                            const ufbx_vec2 uv = ufbx_get_vertex_vec2(&fm->vertex_uv, corner);
                            v.uv = {static_cast<float>(uv.x), 1.0f - static_cast<float>(uv.y)};
                        }
                        md.indices.push_back(static_cast<uint32_t>(md.vertices.size()));
                        md.vertices.push_back(v);
                    }
                }
            } else {
                for (size_t f = 0; f < fm->faces.count; ++f) {
                    const ufbx_face face = fm->faces.data[f];
                    const size_t maxTris = face.num_indices >= 3 ? (face.num_indices - 2) : 0;
                    triIndices.resize(maxTris * 3);
                    const size_t numTris = ufbx_triangulate_face(triIndices.data(), triIndices.size(), fm, face);
                    for (size_t ti = 0; ti < numTris * 3; ++ti) {
                        const uint32_t corner = triIndices[ti];
                        Vertex v{};
                        const ufbx_vec3 pos = ufbx_get_vertex_vec3(&fm->vertex_position, corner);
                        v.position = {static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z)};
                        if (fm->vertex_normal.exists) {
                            const ufbx_vec3 nrm = ufbx_get_vertex_vec3(&fm->vertex_normal, corner);
                            v.normal = Vec3{static_cast<float>(nrm.x), static_cast<float>(nrm.y), static_cast<float>(nrm.z)}.normalized();
                        }
                        if (fm->vertex_uv.exists) {
                            const ufbx_vec2 uv = ufbx_get_vertex_vec2(&fm->vertex_uv, corner);
                            v.uv = {static_cast<float>(uv.x), 1.0f - static_cast<float>(uv.y)};
                        }
                        md.indices.push_back(static_cast<uint32_t>(md.vertices.size()));
                        md.vertices.push_back(v);
                    }
                }
            }

            if (!md.vertices.empty()) {
                md.materialIndex = matIdx;
                computeMeshTangents(md);
                model->meshes.push_back(std::move(md));
            }
        }
    }

    // 4. Keyframe animations (baked per anim stack via ufbx)
    for (size_t s = 0; s < scene->anim_stacks.count; ++s) {
        const ufbx_anim_stack* stack = scene->anim_stacks.data[s];
        if (!stack || !stack->anim) continue;
        ufbx_bake_opts bakeOpts{};
        bakeOpts.resample_rate = 30.0;
        ufbx_error bakeErr{};
        const std::unique_ptr<ufbx_baked_anim, void (*)(ufbx_baked_anim*)> baked(
            ufbx_bake_anim(scene, stack->anim, &bakeOpts, &bakeErr), &ufbx_free_baked_anim);
        if (!baked) continue;

        AnimationClip clip;
        const std::string stackName = ufbxStr(stack->name);
        clip.name = stackName.empty() ? ("Take " + std::to_string(s + 1)) : stackName;
        const double tBegin = baked->playback_time_begin;
        clip.duration = static_cast<float>(std::max(0.0, baked->playback_duration));

        for (size_t ni = 0; ni < baked->nodes.count; ++ni) {
            const ufbx_baked_node& bn = baked->nodes.data[ni];
            if (bn.typed_id >= model->nodes.size()) continue;
            const int nodeIdx = static_cast<int>(bn.typed_id);

            if (!bn.constant_translation && bn.translation_keys.count > 0) {
                AnimationChannel ch;
                ch.nodeIndex = nodeIdx;
                ch.path = AnimTargetPath::Translation;
                ch.times.reserve(bn.translation_keys.count);
                ch.values.reserve(bn.translation_keys.count);
                for (size_t k = 0; k < bn.translation_keys.count; ++k) {
                    const ufbx_baked_vec3& key = bn.translation_keys.data[k];
                    ch.times.push_back(static_cast<float>(std::max(0.0, key.time - tBegin)));
                    ch.values.push_back({static_cast<float>(key.value.x), static_cast<float>(key.value.y), static_cast<float>(key.value.z), 0.0f});
                }
                if (!ch.times.empty()) {
                    clip.duration = std::max(clip.duration, ch.times.back());
                    clip.channels.push_back(std::move(ch));
                }
            }
            if (!bn.constant_rotation && bn.rotation_keys.count > 0) {
                AnimationChannel ch;
                ch.nodeIndex = nodeIdx;
                ch.path = AnimTargetPath::Rotation;
                ch.times.reserve(bn.rotation_keys.count);
                ch.values.reserve(bn.rotation_keys.count);
                for (size_t k = 0; k < bn.rotation_keys.count; ++k) {
                    const ufbx_baked_quat& key = bn.rotation_keys.data[k];
                    ch.times.push_back(static_cast<float>(std::max(0.0, key.time - tBegin)));
                    ch.values.push_back({static_cast<float>(key.value.x), static_cast<float>(key.value.y), static_cast<float>(key.value.z), static_cast<float>(key.value.w)});
                }
                if (!ch.times.empty()) {
                    clip.duration = std::max(clip.duration, ch.times.back());
                    clip.channels.push_back(std::move(ch));
                }
            }
            if (!bn.constant_scale && bn.scale_keys.count > 0) {
                AnimationChannel ch;
                ch.nodeIndex = nodeIdx;
                ch.path = AnimTargetPath::Scale;
                ch.times.reserve(bn.scale_keys.count);
                ch.values.reserve(bn.scale_keys.count);
                for (size_t k = 0; k < bn.scale_keys.count; ++k) {
                    const ufbx_baked_vec3& key = bn.scale_keys.data[k];
                    ch.times.push_back(static_cast<float>(std::max(0.0, key.time - tBegin)));
                    ch.values.push_back({static_cast<float>(key.value.x), static_cast<float>(key.value.y), static_cast<float>(key.value.z), 0.0f});
                }
                if (!ch.times.empty()) {
                    clip.duration = std::max(clip.duration, ch.times.back());
                    clip.channels.push_back(std::move(ch));
                }
            }
        }

        if (!clip.channels.empty()) {
            model->animations.push_back(std::move(clip));
        }
    }

    if (model->meshes.empty()) {
        return {false, nullptr, "FBX file contains no renderable mesh geometry."};
    }

    model->recomputeStatsAndBounds();
    return {true, std::move(model), {}};
#else
    (void)utf8Path;
    return {false, nullptr, unavailableReason()};
#endif
}

} // namespace pv
