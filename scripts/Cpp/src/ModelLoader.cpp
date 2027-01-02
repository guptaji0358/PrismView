#include "ModelLoader.h"
#include "AssimpLoader.h"
#include "BlenderExport.h"
#include "MeshConverter.h"
#include "CoreBridge.h"
#include "FbxLoader.h"
#include "GltfDraco.h"
#include "MeshConverterInternal.h"
#include "PartSplitter.h"

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include <QDir>

#include <algorithm>
#include <cmath>
#include <climits>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <new>
#include <sstream>
#include <unordered_map>

namespace fs = std::filesystem;

namespace pv {

bool decodeImageFromMemory(const uint8_t* data, size_t size, const std::string& name, bool srgb, TextureData& out) {
    if (!data || size == 0 || size > static_cast<size_t>(INT_MAX)) {
        return false;
    }
    int w = 0, h = 0, comp = 0;
    unsigned char* pixels = stbi_load_from_memory(data, static_cast<int>(size), &w, &h, &comp, 4);
    if (!pixels || w <= 0 || h <= 0) {
        if (pixels) stbi_image_free(pixels);
        return false;
    }
    out.name = name;
    out.width = w;
    out.height = h;
    out.channels = 4;
    out.srgb = srgb;
    out.pixels.assign(pixels, pixels + static_cast<size_t>(w) * static_cast<size_t>(h) * 4);
    stbi_image_free(pixels);
    return true;
}

namespace {

std::string toLowerAscii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string trim(const std::string& s) {
    const size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return {};
    const size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string parentDirUtf8(const std::string& pathStr) {
    const fs::path p = fs::u8path(pathStr);
    return p.parent_path().u8string();
}

std::string fileNameUtf8(const std::string& pathStr) {
    const fs::path p = fs::u8path(pathStr);
    return p.filename().u8string();
}

bool readAllBytes(const std::string& pathStr, std::vector<uint8_t>& out, std::string& err) {
    std::ifstream file(fs::u8path(pathStr), std::ios::binary | std::ios::ate);
    if (!file) {
        err = "Failed to open file: " + pathStr;
        return false;
    }
    const std::streamsize size = file.tellg();
    if (size <= 0) {
        err = "File is empty or unreadable: " + pathStr;
        return false;
    }
    file.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(out.data()), size)) {
        err = "Failed reading file contents: " + pathStr;
        return false;
    }
    return true;
}

constexpr size_t kMaxHdrFileBytes = 256ull * 1024ull * 1024ull; // 256 MiB safety cap for HDRI loads

bool decodeImageFromFile(const std::string& pathStr, bool srgb, TextureData& out, std::string& warning) {
    std::vector<uint8_t> bytes;
    std::string err;
    if (!readAllBytes(pathStr, bytes, err)) {
        warning = "Missing texture: " + pathStr;
        return false;
    }
    if (!decodeImageFromMemory(bytes.data(), bytes.size(), fileNameUtf8(pathStr), srgb, out)) {
        warning = "Unsupported or corrupt texture: " + pathStr;
        return false;
    }
    return true;
}

void computeSmoothNormals(MeshData& mesh) {
    for (auto& v : mesh.vertices) {
        v.normal = {0.0f, 0.0f, 0.0f};
    }
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        Vertex& v0 = mesh.vertices[mesh.indices[i]];
        Vertex& v1 = mesh.vertices[mesh.indices[i + 1]];
        Vertex& v2 = mesh.vertices[mesh.indices[i + 2]];
        const Vec3 faceN = Vec3::cross(v1.position - v0.position, v2.position - v0.position);
        v0.normal += faceN;
        v1.normal += faceN;
        v2.normal += faceN;
    }
    for (auto& v : mesh.vertices) {
        if (v.normal.lengthSquared() < 1e-10f) {
            v.normal = {0.0f, 1.0f, 0.0f};
        } else {
            v.normal = v.normal.normalized();
        }
    }
}

// ============================================================================
// STL Loader (Binary & ASCII)
// ============================================================================
LoadResult loadStlBinary(const std::string& path, SceneModel& model) {
    std::vector<uint8_t> bytes;
    std::string err;
    if (!readAllBytes(path, bytes, err)) {
        return {false, nullptr, err};
    }
    if (bytes.size() < 84) {
        return {false, nullptr, "Binary STL file is shorter than 84-byte header."};
    }
    uint32_t triCount = 0;
    std::memcpy(&triCount, bytes.data() + 80, sizeof(uint32_t));
    const size_t expected = 84ULL + static_cast<size_t>(triCount) * 50ULL;
    if (bytes.size() < expected) {
        return {false, nullptr, "Binary STL file is truncated."};
    }

    MaterialData mat;
    mat.name = "STL Material";
    mat.baseColorFactor = {0.72f, 0.77f, 0.84f, 1.0f};
    mat.metallicFactor = 0.15f;
    mat.roughnessFactor = 0.42f;
    model.materials.push_back(mat);

    MeshData mesh;
    mesh.name = fileNameUtf8(path);
    mesh.materialIndex = 0;
    mesh.vertices.reserve(static_cast<size_t>(triCount) * 3);
    mesh.indices.reserve(static_cast<size_t>(triCount) * 3);

    size_t offset = 84;
    for (uint32_t i = 0; i < triCount; ++i) {
        float data[12];
        std::memcpy(data, bytes.data() + offset, sizeof(data));
        offset += 50;

        Vec3 n{data[0], data[1], data[2]};
        const Vec3 p0{data[3], data[4], data[5]};
        const Vec3 p1{data[6], data[7], data[8]};
        const Vec3 p2{data[9], data[10], data[11]};
        if (n.lengthSquared() < 1e-10f) {
            n = Vec3::cross(p1 - p0, p2 - p0).normalized();
        } else {
            n = n.normalized();
        }
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back({p0, n, {0.0f, 0.0f}, {1, 0, 0, 1}});
        mesh.vertices.push_back({p1, n, {1.0f, 0.0f}, {1, 0, 0, 1}});
        mesh.vertices.push_back({p2, n, {0.5f, 1.0f}, {1, 0, 0, 1}});
        mesh.indices.push_back(base);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
    }

    if (mesh.vertices.empty()) {
        return {false, nullptr, "Binary STL contains no triangles."};
    }

    addConnectedParts(model, std::move(mesh), fileNameUtf8(path));
    model.recomputeStatsAndBounds();
    return {true, nullptr, {}};
}

LoadResult loadStlAscii(const std::string& path, SceneModel& model) {
    std::ifstream file(fs::u8path(path));
    if (!file) {
        return {false, nullptr, "Failed to open ASCII STL file."};
    }

    MaterialData mat;
    mat.name = "STL Material";
    mat.baseColorFactor = {0.72f, 0.77f, 0.84f, 1.0f};
    mat.metallicFactor = 0.15f;
    mat.roughnessFactor = 0.42f;
    model.materials.push_back(mat);

    MeshData mesh;
    mesh.name = fileNameUtf8(path);
    mesh.materialIndex = 0;

    std::string line;
    Vec3 currentNormal{0.0f, 1.0f, 0.0f};
    std::vector<Vec3> triVerts;
    triVerts.reserve(3);

    while (std::getline(file, line)) {
        const std::string t = toLowerAscii(trim(line)); // keywords are written in either case
        if (t.rfind("facet normal", 0) == 0) {
            std::istringstream iss(t.substr(12));
            iss >> currentNormal.x >> currentNormal.y >> currentNormal.z;
            triVerts.clear();
        } else if (t.rfind("vertex", 0) == 0) {
            Vec3 v;
            std::istringstream iss(t.substr(6));
            if (iss >> v.x >> v.y >> v.z) {
                triVerts.push_back(v);
            }
        } else if (t.rfind("endfacet", 0) == 0) {
            if (triVerts.size() == 3) {
                Vec3 n = currentNormal;
                if (n.lengthSquared() < 1e-10f) {
                    n = Vec3::cross(triVerts[1] - triVerts[0], triVerts[2] - triVerts[0]).normalized();
                } else {
                    n = n.normalized();
                }
                const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back({triVerts[0], n, {0, 0}, {1, 0, 0, 1}});
                mesh.vertices.push_back({triVerts[1], n, {1, 0}, {1, 0, 0, 1}});
                mesh.vertices.push_back({triVerts[2], n, {0.5f, 1}, {1, 0, 0, 1}});
                mesh.indices.push_back(base);
                mesh.indices.push_back(base + 1);
                mesh.indices.push_back(base + 2);
            }
            triVerts.clear();
        }
    }

    if (mesh.vertices.empty()) {
        return {false, nullptr, "ASCII STL contains no valid facets."};
    }

    addConnectedParts(model, std::move(mesh), fileNameUtf8(path));
    model.recomputeStatsAndBounds();
    return {true, nullptr, {}};
}

// ============================================================================
// Stanford PLY Loader (shares the converter's reader)
// ============================================================================
LoadResult loadPly(const std::string& path, SceneModel& model) {
    convert_detail::FlatMesh flat;
    std::string err;
    if (!convert_detail::readPly(path, flat, err)) {
        return {false, nullptr, err};
    }
    const size_t count = flat.positions.size();
    if (flat.indices.empty() || flat.indices.size() % 3 != 0) {
        return {false, nullptr, "PLY file contains no triangles (point clouds are not supported)."};
    }
    for (const uint32_t index : flat.indices) {
        if (index >= count) return {false, nullptr, "PLY face refers to a missing vertex."};
    }

    MaterialData mat;
    mat.name = "PLY Material";
    mat.baseColorFactor = {0.72f, 0.77f, 0.84f, 1.0f};
    mat.metallicFactor = 0.15f;
    mat.roughnessFactor = 0.42f;
    model.materials.push_back(mat);

    MeshData mesh;
    mesh.name = fileNameUtf8(path);
    mesh.materialIndex = 0;
    mesh.vertices.resize(count);
    for (size_t i = 0; i < count; ++i) {
        Vertex& v = mesh.vertices[i];
        v.position = flat.positions[i];
        v.normal = flat.hasNormals && i < flat.normals.size() ? flat.normals[i] : Vec3{0.0f, 0.0f, 0.0f};
        if (flat.hasUVs && i < flat.uvs.size()) v.uv = flat.uvs[i];
        v.tangent = {1, 0, 0, 1};
    }
    // Vertices without a normal get the area-weighted normal of their triangles.
    std::vector<bool> missing(count, false);
    for (size_t i = 0; i < count; ++i) missing[i] = mesh.vertices[i].normal.lengthSquared() < 1e-10f;
    for (size_t i = 0; i + 2 < flat.indices.size(); i += 3) {
        const uint32_t ids[3] = {flat.indices[i], flat.indices[i + 1], flat.indices[i + 2]};
        const Vec3 p0 = mesh.vertices[ids[0]].position;
        const Vec3 n = Vec3::cross(mesh.vertices[ids[1]].position - p0, mesh.vertices[ids[2]].position - p0);
        for (const uint32_t k : ids) {
            if (missing[k]) mesh.vertices[k].normal += n;
        }
    }
    for (Vertex& v : mesh.vertices) {
        v.normal = v.normal.lengthSquared() > 0.0f ? v.normal.normalized() : Vec3{0.0f, 1.0f, 0.0f};
    }
    mesh.indices = std::move(flat.indices);

    addConnectedParts(model, std::move(mesh), fileNameUtf8(path));
    model.recomputeStatsAndBounds();
    return {true, nullptr, {}};
}

// ============================================================================
// Wavefront OBJ / MTL Loader
// ============================================================================
struct ObjIndex {
    int v = 0;
    int vt = 0;
    int vn = 0;
};

int resolveObjIndex(int raw, size_t count) {
    if (raw > 0) return raw - 1;
    if (raw < 0) return static_cast<int>(count) + raw;
    return -1;
}

ObjIndex parseObjVertexToken(const std::string& token) {
    ObjIndex idx;
    const size_t s1 = token.find('/');
    if (s1 == std::string::npos) {
        idx.v = std::stoi(token);
        return idx;
    }
    idx.v = std::stoi(token.substr(0, s1));
    const size_t s2 = token.find('/', s1 + 1);
    if (s2 == std::string::npos) {
        const std::string uvStr = token.substr(s1 + 1);
        if (!uvStr.empty()) idx.vt = std::stoi(uvStr);
        return idx;
    }
    const std::string uvStr = token.substr(s1 + 1, s2 - s1 - 1);
    const std::string nStr = token.substr(s2 + 1);
    if (!uvStr.empty()) idx.vt = std::stoi(uvStr);
    if (!nStr.empty()) idx.vn = std::stoi(nStr);
    return idx;
}

int findOrLoadTexture(
    const std::string& path,
    bool srgb,
    SceneModel& model,
    std::unordered_map<std::string, int>& cache) {
    const std::string key = path + (srgb ? "#srgb" : "#lin");
    if (auto it = cache.find(key); it != cache.end()) {
        return it->second;
    }
    TextureData tex;
    std::string warning;
    if (!decodeImageFromFile(path, srgb, tex, warning)) {
        model.warnings.push_back(warning);
        cache[key] = -1;
        return -1;
    }
    const int idx = static_cast<int>(model.textures.size());
    model.textures.push_back(std::move(tex));
    cache[key] = idx;
    return idx;
}

// A texture line is "map_Kd [-option values...] file name"; the options are not part of the name.
std::string mtlTextureName(const std::string& args) {
    const auto isNumber = [](const std::string& s) {
        char* end = nullptr;
        std::strtof(s.c_str(), &end);
        return !s.empty() && *end == '\0';
    };
    std::string rest = trim(args);
    while (!rest.empty() && rest[0] == '-') {
        std::istringstream iss(rest);
        std::string option, value;
        iss >> option;
        const bool vector = option == "-o" || option == "-s" || option == "-t";
        int values = vector ? 3 : (option == "-mm" ? 2 : 0);
        for (const char* one : {"-blendu", "-blendv", "-boost", "-bm", "-clamp", "-cc", "-imfchan", "-texres", "-type"}) {
            if (option == one) values = 1;
        }
        if (values == 0) break; // not an option: a file name that starts with '-'
        std::streampos end = iss.tellg();
        for (int i = 0; i < values && (iss >> value); ++i) {
            if (vector && !isNumber(value)) break; // -o, -s and -t take one to three numbers
            end = iss.tellg();
        }
        if (end < 0) return {};
        rest = trim(rest.substr(static_cast<size_t>(end)));
    }
    return rest;
}

void parseMtlFile(
    const std::string& mtlPath,
    const std::string& baseDir,
    SceneModel& model,
    std::unordered_map<std::string, int>& matLookup,
    std::unordered_map<std::string, int>& texCache) {
    std::ifstream file(fs::u8path(mtlPath));
    if (!file) {
        model.warnings.push_back("Missing MTL material file: " + mtlPath);
        return;
    }

    int currentMat = -1;
    std::string line;
    while (std::getline(file, line)) {
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;
        std::istringstream iss(t);
        std::string cmd;
        iss >> cmd;
        if (cmd == "newmtl") {
            std::string name;
            std::getline(iss, name);
            name = trim(name);
            MaterialData m;
            m.name = name.empty() ? ("Material_" + std::to_string(model.materials.size())) : name;
            currentMat = static_cast<int>(model.materials.size());
            matLookup[m.name] = currentMat;
            model.materials.push_back(m);
        } else if (currentMat >= 0) {
            MaterialData& m = model.materials[currentMat];
            if (cmd == "Kd") {
                float r = 1, g = 1, b = 1;
                if (iss >> r >> g >> b) {
                    m.baseColorFactor.x = r;
                    m.baseColorFactor.y = g;
                    m.baseColorFactor.z = b;
                }
            } else if (cmd == "d") {
                float alpha = 1.0f;
                if (iss >> alpha) {
                    m.baseColorFactor.w = std::clamp(alpha, 0.0f, 1.0f);
                    if (m.baseColorFactor.w < 1.0f) m.alphaMode = AlphaMode::Blend;
                }
            } else if (cmd == "Tr") {
                float tr = 0.0f;
                if (iss >> tr) {
                    m.baseColorFactor.w = std::clamp(1.0f - tr, 0.0f, 1.0f);
                    if (m.baseColorFactor.w < 1.0f) m.alphaMode = AlphaMode::Blend;
                }
            } else if (cmd == "Ns") {
                float ns = 32.0f;
                if (iss >> ns) {
                    m.roughnessFactor = std::clamp(std::sqrt(2.0f / (std::max(ns, 1.0f) + 2.0f)), 0.08f, 1.0f);
                }
            } else if (toLowerAscii(cmd) == "map_kd") {
                std::string texFile;
                std::getline(iss, texFile);
                texFile = mtlTextureName(texFile);
                if (!texFile.empty()) {
                    const std::string resolved = CoreBridge::resolveRelativePath(baseDir, texFile);
                    m.baseColorTexture = findOrLoadTexture(resolved, true, model, texCache);
                }
            } else if (toLowerAscii(cmd) == "map_bump" || cmd == "bump" || cmd == "norm") {
                std::string texFile;
                std::getline(iss, texFile);
                texFile = mtlTextureName(texFile);
                if (!texFile.empty()) {
                    const std::string resolved = CoreBridge::resolveRelativePath(baseDir, texFile);
                    m.normalTexture = findOrLoadTexture(resolved, false, model, texCache);
                }
            }
        }
    }
}

LoadResult loadObj(const std::string& path, SceneModel& model) {
    std::ifstream file(fs::u8path(path));
    if (!file) {
        return {false, nullptr, "Failed to open OBJ file."};
    }

    const std::string baseDir = parentDirUtf8(path);
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;
    std::vector<Vec2> uvs;

    std::unordered_map<std::string, int> matLookup;
    std::unordered_map<std::string, int> texCache;
    using PartMat = std::pair<int, int>; // part node index, material index
    std::map<PartMat, MeshData> meshByPart;
    std::unordered_map<std::string, int> partByName;
    int activePart = -1; // resolved at the first face after an o/g line

    int activeMat = -1;
    size_t badFaces = 0; // triangles that name a vertex the file does not have
    std::string activeObjName = fileNameUtf8(path);

    std::string line;
    while (std::getline(file, line)) {
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;
        std::istringstream iss(t);
        std::string cmd;
        iss >> cmd;

        if (cmd == "v") {
            Vec3 p;
            if (iss >> p.x >> p.y >> p.z) positions.push_back(p);
        } else if (cmd == "vn") {
            Vec3 n;
            if (iss >> n.x >> n.y >> n.z) normals.push_back(n.normalized());
        } else if (cmd == "vt") {
            Vec2 uv;
            if (iss >> uv.x >> uv.y) uvs.push_back({uv.x, 1.0f - uv.y});
        } else if (cmd == "o" || cmd == "g") {
            std::string name;
            std::getline(iss, name);
            name = trim(name);
            if (!name.empty()) {
                activeObjName = name;
                activePart = -1;
            }
        } else if (cmd == "mtllib") {
            std::string mtlName;
            std::getline(iss, mtlName);
            mtlName = trim(mtlName);
            if (!mtlName.empty()) {
                const std::string mtlPath = CoreBridge::resolveRelativePath(baseDir, mtlName);
                parseMtlFile(mtlPath, baseDir, model, matLookup, texCache);
            }
        } else if (cmd == "usemtl") {
            std::string matName;
            std::getline(iss, matName);
            matName = trim(matName);
            if (auto it = matLookup.find(matName); it != matLookup.end()) {
                activeMat = it->second;
            } else {
                activeMat = -1;
            }
        } else if (cmd == "f") {
            std::vector<ObjIndex> face;
            std::string tok;
            while (iss >> tok) {
                try {
                    face.push_back(parseObjVertexToken(tok));
                } catch (...) {
                    // Skip malformed token
                }
            }
            if (face.size() < 3) continue;

            if (activePart < 0) {
                const auto found = partByName.find(activeObjName);
                activePart = found != partByName.end()
                    ? found->second
                    : (partByName[activeObjName] = addPartNode(model, activeObjName));
            }
            const PartMat key{activePart, activeMat};
            MeshData& mesh = meshByPart[key];
            if (mesh.name.empty()) {
                mesh.nodeIndex = activePart;
                mesh.name = activeObjName;
                mesh.materialIndex = activeMat;
            }

            // Fan triangulation for quads & n-gons
            for (size_t i = 1; i + 1 < face.size(); ++i) {
                const ObjIndex tri[3] = {face[0], face[i], face[i + 1]};
                const auto missing = [&](const ObjIndex& corner) {
                    const int pi = resolveObjIndex(corner.v, positions.size());
                    return pi < 0 || static_cast<size_t>(pi) >= positions.size();
                };
                if (missing(tri[0]) || missing(tri[1]) || missing(tri[2])) {
                    ++badFaces;
                    continue;
                }
                const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
                bool hasNormal[3] = {false, false, false};
                for (int k = 0; k < 3; ++k) {
                    Vertex v;
                    v.position = positions[resolveObjIndex(tri[k].v, positions.size())];
                    const int ti = resolveObjIndex(tri[k].vt, uvs.size());
                    if (ti >= 0 && static_cast<size_t>(ti) < uvs.size()) {
                        v.uv = uvs[ti];
                    }
                    const int ni = resolveObjIndex(tri[k].vn, normals.size());
                    if (ni >= 0 && static_cast<size_t>(ni) < normals.size()) {
                        v.normal = normals[ni];
                        hasNormal[k] = true;
                    }
                    mesh.vertices.push_back(v);
                }
                mesh.indices.push_back(base);
                mesh.indices.push_back(base + 1);
                mesh.indices.push_back(base + 2);

                // Corners without a "vn" take the normal of their own triangle.
                const Vec3 p0 = mesh.vertices[base].position;
                const Vec3 faceN = Vec3::cross(mesh.vertices[base + 1].position - p0,
                                               mesh.vertices[base + 2].position - p0).normalized();
                for (int k = 0; k < 3; ++k) {
                    if (!hasNormal[k]) mesh.vertices[base + k].normal = faceN;
                }
            }
        }
    }

    if (badFaces > 0) {
        model.warnings.push_back("Left out " + std::to_string(badFaces) +
                                 " triangle(s) that refer to a missing vertex.");
    }

    // A group whose faces were all left out has nothing to draw.
    for (auto it = meshByPart.begin(); it != meshByPart.end();) {
        it = it->second.vertices.empty() ? meshByPart.erase(it) : std::next(it);
    }

    if (meshByPart.empty()) {
        return {false, nullptr, "OBJ file contains no valid faces."};
    }

    if (model.materials.empty()) {
        MaterialData defaultMat;
        defaultMat.name = "Default";
        model.materials.push_back(defaultMat);
    }

    for (auto& [key, mesh] : meshByPart) {
        if (mesh.vertices.empty()) continue;
        if (mesh.materialIndex < 0) mesh.materialIndex = 0;
        computeMeshTangents(mesh);
        model.meshes.push_back(std::move(mesh));
    }

    model.recomputeStatsAndBounds();
    return {true, nullptr, {}};
}

// ============================================================================
// glTF 2.0 / GLB Loader (via cgltf + stb_image)
// ============================================================================
// glTF URIs are percent-encoded.
std::string decodeUri(const char* uri) {
    std::string out(uri);
    out.resize(cgltf_decode_uri(out.data()));
    return out;
}

int loadGltfTexture(
    const cgltf_texture* tex,
    bool srgb,
    const std::string& baseDir,
    SceneModel& model,
    std::map<std::pair<const cgltf_image*, bool>, int>& imgCache) {
    if (!tex || !tex->image) return -1;
    const cgltf_image* img = tex->image;
    // Key includes the colour space: the same image may be used as sRGB base colour
    // and as linear normal / metallic-roughness data, and each needs its own decode.
    const auto cacheKey = std::make_pair(img, srgb);
    if (auto it = imgCache.find(cacheKey); it != imgCache.end()) {
        return it->second;
    }

    TextureData out;
    const std::string name = img->name ? img->name : (img->uri ? img->uri : "embedded_texture");
    bool ok = false;

    if (img->buffer_view && img->buffer_view->buffer && img->buffer_view->buffer->data) {
        const auto* bytes = static_cast<const uint8_t*>(img->buffer_view->buffer->data) + img->buffer_view->offset;
        ok = decodeImageFromMemory(bytes, img->buffer_view->size, name, srgb, out);
        if (!ok) {
            model.warnings.push_back("Failed to decode embedded texture: " + name);
        }
    } else if (img->uri) {
        if (std::strncmp(img->uri, "data:", 5) == 0) {
            const char* comma = std::strchr(img->uri, ',');
            if (comma && comma > img->uri && std::strstr(img->uri, ";base64")) {
                void* decoded = nullptr;
                const char* b64 = comma + 1;
                // Exact decoded size: 3 bytes per 4 chars minus '=' padding. Using the
                // unpadded estimate would pass trailing garbage bytes to stb_image.
                const size_t b64Len = std::strlen(b64);
                size_t padding = 0;
                if (b64Len >= 1 && b64[b64Len - 1] == '=') padding++;
                if (b64Len >= 2 && b64[b64Len - 2] == '=') padding++;
                const size_t rawSize = (b64Len * 3) / 4;
                const size_t decodedSize = rawSize > padding ? rawSize - padding : 0;
                cgltf_options opts{};
                if (decodedSize > 0 &&
                    cgltf_load_buffer_base64(&opts, decodedSize, b64, &decoded) == cgltf_result_success && decoded) {
                    ok = decodeImageFromMemory(static_cast<const uint8_t*>(decoded), decodedSize, name, srgb, out);
                    std::free(decoded);
                }
                if (!ok) model.warnings.push_back("Failed to decode base64 embedded texture: " + name);
            }
        } else {
            const std::string resolved = CoreBridge::resolveRelativePath(baseDir, decodeUri(img->uri));
            if (resolved.empty()) {
                model.warnings.push_back("Rejected unsafe or invalid external texture path: " + std::string(img->uri));
            } else {
                std::string warn;
                ok = decodeImageFromFile(resolved, srgb, out, warn);
                if (!ok) model.warnings.push_back(warn);
            }
        }
    }

    if (!ok) {
        imgCache[cacheKey] = -1;
        return -1;
    }

    const int idx = static_cast<int>(model.textures.size());
    model.textures.push_back(std::move(out));
    imgCache[cacheKey] = idx;
    return idx;
}

// cgltf opens files with fopen, which reads paths in the ANSI code page. Ours are UTF-8.
cgltf_result readFileUtf8(const cgltf_memory_options*, const cgltf_file_options*, const char* path,
                          cgltf_size* size, void** data) {
    std::ifstream file(fs::u8path(path), std::ios::binary | std::ios::ate);
    if (!file) return cgltf_result_file_not_found;
    const std::streamoff length = file.tellg();
    // For external buffers *size carries the declared byteLength.
    const cgltf_size wanted = (size && *size) ? *size : static_cast<cgltf_size>(length);
    if (length < 0 || wanted > static_cast<cgltf_size>(length)) return cgltf_result_data_too_short;
    void* bytes = std::malloc(wanted ? wanted : 1);
    if (!bytes) return cgltf_result_out_of_memory;
    file.seekg(0, std::ios::beg);
    if (!file.read(static_cast<char*>(bytes), static_cast<std::streamsize>(wanted))) {
        std::free(bytes);
        return cgltf_result_io_error;
    }
    if (size) *size = wanted;
    *data = bytes;
    return cgltf_result_success;
}

// cgltf_validate multiplies and adds sizes taken from the file, so a huge value wraps around and passes it.
// These checks only subtract and divide, and run first.
bool elementsFit(cgltf_size viewSize, cgltf_size offset, cgltf_size count, cgltf_size elementSize, cgltf_size stride) {
    if (count == 0) return true;
    if (elementSize == 0 || stride == 0 || offset > viewSize || elementSize > viewSize - offset) return false;
    return count - 1 <= (viewSize - offset - elementSize) / stride;
}

bool gltfSizesAreSane(const cgltf_data* data) {
    constexpr cgltf_size kMaxElements = cgltf_size(1) << 30;
    for (cgltf_size i = 0; i < data->buffer_views_count; ++i) {
        const cgltf_buffer_view& view = data->buffer_views[i];
        if (!view.buffer || view.offset > view.buffer->size || view.size > view.buffer->size - view.offset) return false;
    }
    for (cgltf_size i = 0; i < data->accessors_count; ++i) {
        const cgltf_accessor& acc = data->accessors[i];
        const cgltf_size elementSize = cgltf_calc_size(acc.type, acc.component_type);
        if (acc.count > kMaxElements) return false;
        if (acc.buffer_view && !elementsFit(acc.buffer_view->size, acc.offset, acc.count, elementSize, acc.stride)) return false;
        if (!acc.is_sparse) continue;
        const cgltf_accessor_sparse& sp = acc.sparse;
        const cgltf_size indexSize = cgltf_calc_size(cgltf_type_scalar, sp.indices_component_type);
        if (!sp.indices_buffer_view || !sp.values_buffer_view || sp.count > acc.count ||
            !elementsFit(sp.indices_buffer_view->size, sp.indices_byte_offset, sp.count, indexSize, indexSize) ||
            !elementsFit(sp.values_buffer_view->size, sp.values_byte_offset, sp.count, elementSize, elementSize)) {
            return false;
        }
    }
    return true;
}

// cgltf's per-element readers return nothing for sparse accessors, so those are expanded here.
class AccessorReader {
public:
    void readFloat(const cgltf_accessor* acc, cgltf_size index, float* out, cgltf_size n) {
        if (!acc->is_sparse) {
            cgltf_accessor_read_float(acc, index, out, n);
            return;
        }
        const cgltf_size comps = cgltf_num_components(acc->type);
        if (index >= acc->count || n < comps) return;
        const std::vector<float>& values = dense(acc);
        std::copy_n(values.data() + index * comps, comps, out);
    }

private:
    const std::vector<float>& dense(const cgltf_accessor* acc) {
        auto [it, added] = cache_.try_emplace(acc);
        std::vector<float>& values = it->second;
        if (!added) return values;
        const cgltf_size comps = cgltf_num_components(acc->type);
        values.assign(acc->count * comps, 0.0f);

        cgltf_accessor base = *acc;
        base.is_sparse = 0;
        if (base.buffer_view) {
            for (cgltf_size i = 0; i < base.count; ++i) cgltf_accessor_read_float(&base, i, &values[i * comps], comps);
        }

        const cgltf_accessor_sparse& sp = acc->sparse;
        cgltf_accessor indices{};
        indices.type = cgltf_type_scalar;
        indices.component_type = sp.indices_component_type;
        indices.buffer_view = sp.indices_buffer_view;
        indices.offset = sp.indices_byte_offset;
        indices.stride = cgltf_calc_size(cgltf_type_scalar, sp.indices_component_type);
        indices.count = sp.count;
        cgltf_accessor replacements = *acc;
        replacements.is_sparse = 0;
        replacements.buffer_view = sp.values_buffer_view;
        replacements.offset = sp.values_byte_offset;
        replacements.stride = cgltf_calc_size(acc->type, acc->component_type); // sparse values are tightly packed
        replacements.count = sp.count;
        for (cgltf_size i = 0; i < sp.count; ++i) {
            const cgltf_size target = cgltf_accessor_read_index(&indices, i);
            if (target < acc->count) cgltf_accessor_read_float(&replacements, i, &values[target * comps], comps);
        }
        return values;
    }

    std::unordered_map<const cgltf_accessor*, std::vector<float>> cache_;
};

LoadResult loadGltf(const std::string& path, SceneModel& model) {
    cgltf_options options{};
    options.file.read = readFileUtf8;
    cgltf_data* data = nullptr;
    cgltf_result res = cgltf_parse_file(&options, path.c_str(), &data);
    if (res != cgltf_result_success || !data) {
        return {false, nullptr, "cgltf failed to parse glTF/GLB file."};
    }

    // External buffers obey the same rule as textures: they stay inside the model folder.
    for (cgltf_size i = 0; i < data->buffers_count; ++i) {
        const char* uri = data->buffers[i].uri;
        if (uri && std::strncmp(uri, "data:", 5) != 0 &&
            CoreBridge::resolveRelativePath(parentDirUtf8(path), decodeUri(uri)).empty()) {
            const std::string rejected = uri;
            cgltf_free(data);
            return {false, nullptr, "Rejected unsafe external buffer path: " + rejected};
        }
    }

    res = cgltf_load_buffers(&options, data, path.c_str());
    if (res != cgltf_result_success) {
        cgltf_free(data);
        return {false, nullptr, "Failed to load glTF external or embedded buffers."};
    }

    // Meshopt-compressed geometry is not decoded here; loading it anyway shows nothing, or garbage.
    for (cgltf_size i = 0; i < data->extensions_required_count; ++i) {
        const std::string name = data->extensions_required[i];
        if (name == "EXT_meshopt_compression" || name == "KHR_meshopt_compression") {
            cgltf_free(data);
            return {false, nullptr, "This model needs " + name + ", which PrismView does not support yet."};
        }
    }

    // Accessor sizes and index ranges come from the file: check them before reading through them.
    if (!gltfSizesAreSane(data) || cgltf_validate(data) != cgltf_result_success) {
        cgltf_free(data);
        return {false, nullptr, "glTF/GLB data is inconsistent or corrupt."};
    }

    // Triangle indices are read directly, which cgltf cannot do for sparse accessors.
    for (cgltf_size m = 0; m < data->meshes_count; ++m) {
        for (cgltf_size p = 0; p < data->meshes[m].primitives_count; ++p) {
            const cgltf_accessor* indices = data->meshes[m].primitives[p].indices;
            if (indices && indices->is_sparse) {
                cgltf_free(data);
                return {false, nullptr, "Sparse triangle indices are not supported."};
            }
        }
    }

    // Holds the decoded vertices and indices the accessors read from below.
    DracoGeometry draco;
    std::string dracoError;
    if (!draco.decode(data, dracoError)) {
        cgltf_free(data);
        return {false, nullptr, dracoError};
    }

    const std::string baseDir = parentDirUtf8(path);
    AccessorReader reader;
    std::map<std::pair<const cgltf_image*, bool>, int> imgCache;

    // Materials
    std::unordered_map<const cgltf_material*, int> matMap;
    for (cgltf_size i = 0; i < data->materials_count; ++i) {
        const cgltf_material& gm = data->materials[i];
        MaterialData m;
        m.name = gm.name ? gm.name : ("Material_" + std::to_string(i));
        m.doubleSided = (gm.double_sided != 0);
        switch (gm.alpha_mode) {
        case cgltf_alpha_mode_mask:  m.alphaMode = AlphaMode::Mask; break;
        case cgltf_alpha_mode_blend: m.alphaMode = AlphaMode::Blend; break;
        default:                     m.alphaMode = AlphaMode::Opaque; break;
        }
        m.alphaCutoff = gm.alpha_cutoff;
        m.emissiveFactor = {gm.emissive_factor[0], gm.emissive_factor[1], gm.emissive_factor[2]};
        if (gm.has_emissive_strength) {
            // KHR_materials_emissive_strength scales the emissive term (values above 1 are common for glow).
            const float strength = gm.emissive_strength.emissive_strength;
            m.emissiveFactor = {m.emissiveFactor.x * strength, m.emissiveFactor.y * strength, m.emissiveFactor.z * strength};
        }
        if (gm.has_pbr_metallic_roughness) {
            const auto& pbr = gm.pbr_metallic_roughness;
            m.baseColorFactor = {
                pbr.base_color_factor[0],
                pbr.base_color_factor[1],
                pbr.base_color_factor[2],
                pbr.base_color_factor[3]
            };
            m.metallicFactor = pbr.metallic_factor;
            m.roughnessFactor = pbr.roughness_factor;
            m.baseColorTexture = loadGltfTexture(pbr.base_color_texture.texture, true, baseDir, model, imgCache);
            m.metallicRoughnessTexture = loadGltfTexture(pbr.metallic_roughness_texture.texture, false, baseDir, model, imgCache);
        }
        m.normalTexture = loadGltfTexture(gm.normal_texture.texture, false, baseDir, model, imgCache);
        m.emissiveTexture = loadGltfTexture(gm.emissive_texture.texture, true, baseDir, model, imgCache);
        m.occlusionTexture = loadGltfTexture(gm.occlusion_texture.texture, false, baseDir, model, imgCache);
        m.occlusionStrength = std::clamp(gm.occlusion_texture.scale, 0.0f, 1.0f);
        matMap[&gm] = static_cast<int>(model.materials.size());
        model.materials.push_back(m);
    }
    int defaultMaterial = -1; // added when a primitive names no material
    if (model.materials.empty()) {
        model.materials.push_back(MaterialData{});
        defaultMaterial = 0;
    }

    // Nodes
    std::unordered_map<const cgltf_node*, int> nodeMap;
    model.nodes.resize(data->nodes_count);
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const cgltf_node& gn = data->nodes[i];
        nodeMap[&gn] = static_cast<int>(i);
        SceneNode& n = model.nodes[i];
        n.name = gn.name ? gn.name : ("Node_" + std::to_string(i));
        if (gn.has_matrix) {
            n.hasMatrix = true;
            std::memcpy(n.localMatrix.m, gn.matrix, sizeof(float) * 16);
        }
        if (gn.has_translation) n.translation = {gn.translation[0], gn.translation[1], gn.translation[2]};
        if (gn.has_rotation) n.rotation = {gn.rotation[0], gn.rotation[1], gn.rotation[2], gn.rotation[3]};
        if (gn.has_scale) n.scale = {gn.scale[0], gn.scale[1], gn.scale[2]};
    }
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        const cgltf_node& gn = data->nodes[i];
        if (gn.parent) {
            model.nodes[i].parent = nodeMap[gn.parent];
        }
    }

    // Skins: joint node indices + inverse bind matrices (identity when the accessor is absent)
    std::unordered_map<const cgltf_skin*, int> skinMap;
    model.skins.resize(data->skins_count);
    for (cgltf_size s = 0; s < data->skins_count; ++s) {
        const cgltf_skin& gs = data->skins[s];
        SkinData& skin = model.skins[s];
        skinMap[&gs] = static_cast<int>(s);
        constexpr cgltf_size kMaxVertexJointCount = static_cast<cgltf_size>(UINT16_MAX) + 1;
        if (gs.joints_count > kMaxVertexJointCount) {
            model.warnings.push_back("Skin has more than " + std::to_string(kMaxVertexJointCount) + " joints; joint indices above 65535 are clamped.");
        }
        skin.joints.reserve(gs.joints_count);
        skin.inverseBind.assign(gs.joints_count, Mat4::identity());
        for (cgltf_size j = 0; j < gs.joints_count; ++j) {
            const cgltf_node* jn = gs.joints[j];
            auto it = nodeMap.find(jn);
            skin.joints.push_back(it != nodeMap.end() ? it->second : -1);
        }
        if (gs.inverse_bind_matrices) {
            for (cgltf_size j = 0; j < gs.joints_count && j < gs.inverse_bind_matrices->count; ++j) {
                float ibm[16];
                reader.readFloat(gs.inverse_bind_matrices, j, ibm, 16);
                std::memcpy(skin.inverseBind[j].m, ibm, sizeof(float) * 16);
            }
        }
    }
    auto skinIndexOf = [&](const cgltf_skin* sk) {
        auto it = skinMap.find(sk);
        return it != skinMap.end() ? it->second : -1;
    };

    // Meshes attached to nodes (or fallback standalone meshes)
    auto appendGltfMesh = [&](const cgltf_mesh& gm, int nodeIndex, int skinIndex, const cgltf_node* ownerNode) {
        for (cgltf_size p = 0; p < gm.primitives_count; ++p) {
            const cgltf_primitive& prim = gm.primitives[p];
            if (prim.type != cgltf_primitive_type_triangles) continue;

            const cgltf_accessor* posAcc = nullptr;
            const cgltf_accessor* normAcc = nullptr;
            const cgltf_accessor* uvAcc = nullptr;
            const cgltf_accessor* tanAcc = nullptr;
            const cgltf_accessor* jointAcc = nullptr;
            const cgltf_accessor* weightAcc = nullptr;

            for (cgltf_size a = 0; a < prim.attributes_count; ++a) {
                const auto& attr = prim.attributes[a];
                if (attr.type == cgltf_attribute_type_position) posAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_normal) normAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_texcoord && attr.index == 0) uvAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_tangent) tanAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_joints && attr.index == 0) jointAcc = attr.data;
                else if (attr.type == cgltf_attribute_type_weights && attr.index == 0) weightAcc = attr.data;
            }
            if (!posAcc || posAcc->count == 0) continue;

            MeshData mesh;
            mesh.name = gm.name ? gm.name : ("Mesh_" + std::to_string(model.meshes.size()));
            mesh.nodeIndex = nodeIndex;
            mesh.skinIndex = skinIndex;
            if (skinIndex >= 0 && (!jointAcc || !weightAcc)) {
                // Skinned node without skin attributes: draw rigid instead of collapsing vertices.
                mesh.skinIndex = -1;
            }
            if (prim.material) {
                if (auto it = matMap.find(prim.material); it != matMap.end()) {
                    mesh.materialIndex = it->second;
                }
            } else {
                if (defaultMaterial < 0) {
                    defaultMaterial = static_cast<int>(model.materials.size());
                    model.materials.push_back(MaterialData{});
                }
                mesh.materialIndex = defaultMaterial;
            }

            mesh.vertices.resize(posAcc->count);
            for (cgltf_size v = 0; v < posAcc->count; ++v) {
                float pos[3] = {0, 0, 0};
                reader.readFloat(posAcc, v, pos, 3);
                mesh.vertices[v].position = {pos[0], pos[1], pos[2]};
                if (normAcc) {
                    float n[3] = {0, 1, 0};
                    reader.readFloat(normAcc, v, n, 3);
                    mesh.vertices[v].normal = Vec3{n[0], n[1], n[2]}.normalized();
                }
                if (uvAcc) {
                    float uv[2] = {0, 0};
                    reader.readFloat(uvAcc, v, uv, 2);
                    mesh.vertices[v].uv = {uv[0], uv[1]};
                }
                if (tanAcc) {
                    float tan[4] = {1, 0, 0, 1};
                    reader.readFloat(tanAcc, v, tan, 4);
                    mesh.vertices[v].tangent = {tan[0], tan[1], tan[2], tan[3]};
                }
                if (mesh.skinIndex >= 0) {
                    cgltf_uint j[4] = {0, 0, 0, 0};
                    float w[4] = {0, 0, 0, 0};
                    float jf[4] = {0, 0, 0, 0};
                    reader.readFloat(jointAcc, v, jf, 4);
                    for (int k = 0; k < 4; ++k) j[k] = static_cast<cgltf_uint>(std::max(jf[k], 0.0f));
                    reader.readFloat(weightAcc, v, w, 4);
                    float sum = w[0] + w[1] + w[2] + w[3];
                    if (sum <= 1e-6f) { w[0] = 1.0f; w[1] = w[2] = w[3] = 0.0f; sum = 1.0f; }
                    for (int k = 0; k < 4; ++k) {
                        mesh.vertices[v].joints[k] = static_cast<uint16_t>(std::min<cgltf_uint>(j[k], 65535u));
                        mesh.vertices[v].weights[k] = w[k] / sum;
                    }
                }
            }

            if (prim.indices && prim.indices->count > 0) {
                mesh.indices.resize(prim.indices->count);
                for (cgltf_size k = 0; k < prim.indices->count; ++k) {
                    mesh.indices[k] = static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, k));
                }
            } else {
                mesh.indices.resize(posAcc->count);
                for (cgltf_size k = 0; k < posAcc->count; ++k) {
                    mesh.indices[k] = static_cast<uint32_t>(k);
                }
            }

            if (!normAcc) {
                computeSmoothNormals(mesh);
            }
            if (!tanAcc && uvAcc) {
                computeMeshTangents(mesh);
            }

            // Morph targets (blend shapes): read POSITION and NORMAL deltas
            if (prim.targets_count > 0) {
                mesh.morphTargets.reserve(prim.targets_count);
                mesh.defaultMorphWeights.assign(prim.targets_count, 0.0f);
                for (cgltf_size t = 0; t < prim.targets_count; ++t) {
                    const cgltf_morph_target& gt = prim.targets[t];
                    MorphTarget mt;
                    if (gm.target_names && t < gm.target_names_count && gm.target_names[t]) {
                        mt.name = gm.target_names[t];
                    } else {
                        mt.name = "Target_" + std::to_string(t);
                    }
                    const cgltf_accessor* dPos = nullptr;
                    const cgltf_accessor* dNorm = nullptr;
                    for (cgltf_size a = 0; a < gt.attributes_count; ++a) {
                        if (gt.attributes[a].type == cgltf_attribute_type_position) dPos = gt.attributes[a].data;
                        else if (gt.attributes[a].type == cgltf_attribute_type_normal) dNorm = gt.attributes[a].data;
                    }
                    if (dPos) {
                        mt.positionDeltas.resize(mesh.vertices.size(), {0.0f, 0.0f, 0.0f});
                        const cgltf_size c = std::min<cgltf_size>(dPos->count, mesh.vertices.size());
                        for (cgltf_size v = 0; v < c; ++v) {
                            float d[3] = {0, 0, 0};
                            reader.readFloat(dPos, v, d, 3);
                            mt.positionDeltas[v] = {d[0], d[1], d[2]};
                        }
                    }
                    if (dNorm) {
                        mt.normalDeltas.resize(mesh.vertices.size(), {0.0f, 0.0f, 0.0f});
                        const cgltf_size c = std::min<cgltf_size>(dNorm->count, mesh.vertices.size());
                        for (cgltf_size v = 0; v < c; ++v) {
                            float d[3] = {0, 0, 0};
                            reader.readFloat(dNorm, v, d, 3);
                            mt.normalDeltas[v] = {d[0], d[1], d[2]};
                        }
                    }
                    mesh.morphTargets.push_back(std::move(mt));
                }
                if (gm.weights && gm.weights_count > 0) {
                    const cgltf_size wc = std::min<cgltf_size>(gm.weights_count, mesh.defaultMorphWeights.size());
                    for (cgltf_size w = 0; w < wc; ++w) mesh.defaultMorphWeights[w] = gm.weights[w];
                }
                if (ownerNode && ownerNode->weights && ownerNode->weights_count > 0) {
                    const cgltf_size wc = std::min<cgltf_size>(ownerNode->weights_count, mesh.defaultMorphWeights.size());
                    for (cgltf_size w = 0; w < wc; ++w) mesh.defaultMorphWeights[w] = ownerNode->weights[w];
                }
            }

            model.meshes.push_back(std::move(mesh));
        }
    };

    bool anyNodeMesh = false;
    for (cgltf_size i = 0; i < data->nodes_count; ++i) {
        if (data->nodes[i].mesh) {
            anyNodeMesh = true;
            const int skinIndex = data->nodes[i].skin ? skinIndexOf(data->nodes[i].skin) : -1;
            appendGltfMesh(*data->nodes[i].mesh, static_cast<int>(i), skinIndex, &data->nodes[i]);
        }
    }
    if (!anyNodeMesh) {
        for (cgltf_size i = 0; i < data->meshes_count; ++i) {
            appendGltfMesh(data->meshes[i], -1, -1, nullptr);
        }
    }

    // Animations
    for (cgltf_size a = 0; a < data->animations_count; ++a) {
        const cgltf_animation& ga = data->animations[a];
        AnimationClip clip;
        clip.name = ga.name ? ga.name : ("Animation_" + std::to_string(a + 1));
        for (cgltf_size c = 0; c < ga.channels_count; ++c) {
            const cgltf_animation_channel& gc = ga.channels[c];
            if (!gc.target_node || !gc.sampler || !gc.sampler->input || !gc.sampler->output) continue;
            auto nodeIt = nodeMap.find(gc.target_node);
            if (nodeIt == nodeMap.end()) continue;

            AnimationChannel ch;
            ch.nodeIndex = nodeIt->second;
            if (gc.target_path == cgltf_animation_path_type_translation) ch.path = AnimTargetPath::Translation;
            else if (gc.target_path == cgltf_animation_path_type_rotation) ch.path = AnimTargetPath::Rotation;
            else if (gc.target_path == cgltf_animation_path_type_scale) ch.path = AnimTargetPath::Scale;
            else if (gc.target_path == cgltf_animation_path_type_weights) ch.path = AnimTargetPath::Weights;
            else continue;

            if (gc.sampler->interpolation == cgltf_interpolation_type_step) {
                ch.interpolation = AnimInterpolation::Step;
            } else if (gc.sampler->interpolation == cgltf_interpolation_type_cubic_spline) {
                ch.interpolation = AnimInterpolation::CubicSpline;
            }
            // A cubic spline key is three outputs: in-tangent, value, out-tangent.
            const bool cubic = ch.interpolation == AnimInterpolation::CubicSpline;
            const cgltf_size perKey = cubic ? 3 : 1;

            if (ch.path == AnimTargetPath::Weights) {
                const cgltf_size keyCount = gc.sampler->input->count;
                const cgltf_size totalOut = gc.sampler->output->count;
                if (keyCount == 0 || totalOut < keyCount * perKey) continue;
                const cgltf_size stride = totalOut / (keyCount * perKey);
                ch.times.resize(keyCount);
                ch.weightValues.resize(keyCount * stride);
                if (cubic) {
                    ch.weightInTangents.resize(keyCount * stride);
                    ch.weightOutTangents.resize(keyCount * stride);
                }
                for (cgltf_size k = 0; k < keyCount; ++k) {
                    float tVal = 0.0f;
                    reader.readFloat(gc.sampler->input, k, &tVal, 1);
                    ch.times[k] = tVal;
                    clip.duration = std::max(clip.duration, tVal);
                    for (cgltf_size w = 0; w < stride; ++w) {
                        const cgltf_size base = k * perKey * stride + w;
                        float wv = 0.0f;
                        reader.readFloat(gc.sampler->output, cubic ? base + stride : base, &wv, 1);
                        ch.weightValues[k * stride + w] = wv;
                        if (cubic) {
                            reader.readFloat(gc.sampler->output, base, &ch.weightInTangents[k * stride + w], 1);
                            reader.readFloat(gc.sampler->output, base + 2 * stride,
                                                      &ch.weightOutTangents[k * stride + w], 1);
                        }
                    }
                }
            } else {
                const cgltf_size count = std::min(gc.sampler->input->count, gc.sampler->output->count / perKey);
                const cgltf_size numComp = (ch.path == AnimTargetPath::Rotation) ? 4 : 3;
                const auto readOutput = [&](cgltf_size index) {
                    float val[4] = {0, 0, 0, 1};
                    reader.readFloat(gc.sampler->output, index, val, numComp);
                    return Vec4{val[0], val[1], val[2], val[3]};
                };
                ch.times.resize(count);
                ch.values.resize(count);
                if (cubic) {
                    ch.inTangents.resize(count);
                    ch.outTangents.resize(count);
                }
                for (cgltf_size k = 0; k < count; ++k) {
                    float tVal = 0.0f;
                    reader.readFloat(gc.sampler->input, k, &tVal, 1);
                    ch.times[k] = tVal;
                    clip.duration = std::max(clip.duration, tVal);
                    ch.values[k] = readOutput(cubic ? k * 3 + 1 : k);
                    if (cubic) {
                        ch.inTangents[k] = readOutput(k * 3);
                        ch.outTangents[k] = readOutput(k * 3 + 2);
                    }
                }
            }
            if (!ch.times.empty()) {
                clip.channels.push_back(std::move(ch));
            }
        }
        if (!clip.channels.empty()) {
            model.animations.push_back(std::move(clip));
        }
    }

    cgltf_free(data);

    if (model.meshes.empty()) {
        return {false, nullptr, "glTF/GLB file contains no renderable triangle meshes."};
    }

    model.recomputeStatsAndBounds();
    return {true, nullptr, {}};
}

// Blender writes a GLB into a temporary folder, which is then read like any other glTF.
LoadResult loadViaBlender(const std::string& path, SceneModel& model) {
    const std::string blender = MeshConverter::findBlender();
    if (blender.empty()) {
        return {false, nullptr, "This format needs Blender. Install Blender, or set PV_BLENDER_PATH to blender.exe."};
    }
    const uint64_t generation = CoreBridge::currentGeneration(); // changes when this load is abandoned
    QString glb, tempDir;
    std::string error;
    LoadResult res{false, nullptr, {}};
    if (exportToGlbWithBlender(path, blender, [generation] { return CoreBridge::currentGeneration() != generation; },
                               glb, tempDir, error)) {
        res = loadGltf(glb.toStdString(), model);
    } else {
        res.error = error;
    }
    QDir(tempDir).removeRecursively();
    return res;
}

} // namespace

// A hostile or oversized file can make any loader throw (std::bad_alloc, std::length_error). The callers
// run on worker threads, where an escaped exception ends the process.
LoadResult ModelLoader::loadFromFile(const std::string& utf8Path) {
    try {
        return loadUnguarded(utf8Path);
    } catch (const std::bad_alloc&) {
        return {false, nullptr, "Not enough memory to load this model."};
    } catch (const std::exception& e) {
        return {false, nullptr, std::string("Failed to load model: ") + e.what()};
    }
}

LoadResult ModelLoader::loadUnguarded(const std::string& utf8Path) {
    const FileProbeResult probe = CoreBridge::probeFile(utf8Path);
    if (probe.status != PV_STATUS_OK || !probe.isSupported) {
        return {false, nullptr, probe.message.empty() ? "Unable to load file." : probe.message};
    }

    auto model = std::make_unique<SceneModel>();
    model->filePath = probe.canonicalPath.empty() ? utf8Path : probe.canonicalPath;
    model->fileName = fileNameUtf8(model->filePath);
    model->formatLabel = probe.formatLabel;
    model->fileSizeBytes = probe.fileSizeBytes;

    LoadResult res;
    switch (probe.format) {
        case PV_FORMAT_STL_BINARY:
            res = loadStlBinary(model->filePath, *model);
            break;
        case PV_FORMAT_STL_ASCII:
            res = loadStlAscii(model->filePath, *model);
            break;
        case PV_FORMAT_OBJ:
            res = loadObj(model->filePath, *model);
            break;
        case PV_FORMAT_GLB:
        case PV_FORMAT_GLTF:
            res = loadGltf(model->filePath, *model);
            break;
        case PV_FORMAT_FBX:
            res = FbxLoader::loadFromFile(model->filePath);
            // This loader builds its own model: keep it.
            if (res.ok) {
                model = std::move(res.model);
            }
            break;
        case PV_FORMAT_PLY:
            res = loadPly(model->filePath, *model);
            break;
        case PV_FORMAT_ASSIMP:
            res.ok = loadWithAssimp(model->filePath, *model, res.error);
            break;
        case PV_FORMAT_BLENDER:
            res = loadViaBlender(model->filePath, *model);
            break;
        default:
            return {false, nullptr, probe.message};
    }

    if (!res.ok) {
        return {false, nullptr, res.error};
    }

    return {true, std::move(model), {}};
}

static HdrLoadResult decodeHdr(const std::string& utf8Path);

HdrLoadResult ModelLoader::loadHdrEnvironment(const std::string& utf8Path) {
    // A small RLE file can expand to gigabytes: report that instead of ending the process.
    try {
        return decodeHdr(utf8Path);
    } catch (const std::exception& e) {
        return {false, nullptr, std::string("Could not load the HDR file: ") + e.what()};
    }
}

static HdrLoadResult decodeHdr(const std::string& utf8Path) {
    if (utf8Path.empty()) {
        return {false, nullptr, "HDR file path is empty."};
    }
    std::error_code ec;
    const auto hdrSize = fs::file_size(fs::u8path(utf8Path), ec);
    if (ec) {
        return {false, nullptr, "Failed to inspect HDR file size: " + utf8Path};
    }
    if (hdrSize == 0) {
        return {false, nullptr, "HDR file is empty."};
    }
    if (hdrSize > kMaxHdrFileBytes) {
        return {false, nullptr, "HDR file exceeds the 256 MiB safety limit."};
    }

    std::vector<uint8_t> bytes;
    std::string err;
    if (!readAllBytes(utf8Path, bytes, err)) {
        return {false, nullptr, err};
    }
    if (bytes.size() > static_cast<size_t>(INT_MAX)) {
        return {false, nullptr, "HDR file is too large to decode."};
    }

    int w = 0;
    int h = 0;
    int comp = 0;
    stbi_set_flip_vertically_on_load(0);
    float* raw = stbi_loadf_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &comp, 4);
    if (!raw || w <= 0 || h <= 0) {
        if (raw) stbi_image_free(raw);
        const char* reason = stbi_failure_reason();
        return {false, nullptr, std::string("Failed to decode HDR environment image: ") + (reason ? reason : "invalid format")};
    }

    auto env = std::make_shared<EnvironmentMap>();
    env->filePath = utf8Path;
    env->fileName = fileNameUtf8(utf8Path);
    env->width = w;
    env->height = h;
    const size_t count = static_cast<size_t>(w) * static_cast<size_t>(h) * 4;
    env->rgbaPixels.resize(count);
    for (size_t i = 0; i < count; ++i) {
        float v = raw[i];
        if (!std::isfinite(v) || v < 0.0f) v = 0.0f;
        env->rgbaPixels[i] = std::min(v, 64.0f); // Guard against extreme HDR fireflies
    }
    for (size_t i = 3; i < count; i += 4) {
        env->rgbaPixels[i] = 1.0f;
    }
    stbi_image_free(raw);
    return {true, std::move(env), {}};
}

std::unique_ptr<SceneModel> ModelLoader::createProceduralTestCube() {
    auto model = std::make_unique<SceneModel>();
    model->fileName = "Reference Cube";
    model->formatLabel = "Procedural";

    MaterialData mat;
    mat.name = "Brushed Slate";
    mat.baseColorFactor = {0.32f, 0.56f, 0.90f, 1.0f};
    mat.metallicFactor = 0.25f;
    mat.roughnessFactor = 0.35f;
    model->materials.push_back(mat);

    MeshData mesh;
    mesh.name = "Cube";
    mesh.materialIndex = 0;

    const Vec3 p[8] = {
        {-0.5f, -0.5f,  0.5f}, { 0.5f, -0.5f,  0.5f},
        { 0.5f,  0.5f,  0.5f}, {-0.5f,  0.5f,  0.5f},
        {-0.5f, -0.5f, -0.5f}, { 0.5f, -0.5f, -0.5f},
        { 0.5f,  0.5f, -0.5f}, {-0.5f,  0.5f, -0.5f}
    };
    const int faces[6][4] = {
        {0, 1, 2, 3}, {5, 4, 7, 6}, {4, 0, 3, 7},
        {1, 5, 6, 2}, {3, 2, 6, 7}, {4, 5, 1, 0}
    };
    const Vec3 norms[6] = {
        {0, 0, 1}, {0, 0, -1}, {-1, 0, 0},
        {1, 0, 0}, {0, 1, 0}, {0, -1, 0}
    };

    for (int f = 0; f < 6; ++f) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back({p[faces[f][0]], norms[f], {0, 0}, {1, 0, 0, 1}});
        mesh.vertices.push_back({p[faces[f][1]], norms[f], {1, 0}, {1, 0, 0, 1}});
        mesh.vertices.push_back({p[faces[f][2]], norms[f], {1, 1}, {1, 0, 0, 1}});
        mesh.vertices.push_back({p[faces[f][3]], norms[f], {0, 1}, {1, 0, 0, 1}});
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 3);
    }

    model->meshes.push_back(std::move(mesh));
    model->recomputeStatsAndBounds();
    return model;
}

} // namespace pv
