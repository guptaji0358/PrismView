#include "AssimpFileSystem.h"
#include "CoreBridge.h"
#include "MeshConverter.h"
#include "ModelFormats.h"
#include "FbxLoader.h"
#include "ModelLoader.h"
#include "OrbitCamera.h"
#include "Picking.h"
#include "Renderer.h"
#include "TriangleOrder.h"
#include "ViewerController.h"

#include <QFileInfo>
#include <QSettings>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static int g_failures = 0;

#define CHECK(cond, msg)                                                                 \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            std::cerr << "[FAIL] " << msg << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            ++g_failures;                                                                \
        }                                                                                \
    } while (0)

static fs::path makeTempFile(const std::string& name, const std::string& content) {
    const fs::path p = fs::temp_directory_path() / ("pv_cpp_test_" + name);
    std::ofstream out(p, std::ios::binary);
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    return p;
}

static void testCoreBridge() {
    std::cout << "Running testCoreBridge...\n";
    CHECK(!pv::CoreBridge::version().empty(), "Core version should not be empty");
    CHECK(pv::CoreBridge::formatBytes(1024) == "1.0 KB", "formatBytes(1024) == 1.0 KB");

    const uint64_t g1 = pv::CoreBridge::nextGeneration();
    const uint64_t g2 = pv::CoreBridge::nextGeneration();
    CHECK(g2 > g1, "Generation counter must be monotonic");

    pv::CoreBridge::clearRecentFiles();
    pv::CoreBridge::addRecentFile("a.obj");
    pv::CoreBridge::addRecentFile("b.glb");
    const auto recents = pv::CoreBridge::recentFiles();
    CHECK(recents.size() == 2 && recents[0] == "b.glb", "Recent files ordering");
    pv::CoreBridge::clearRecentFiles();

    CHECK(pv::CoreBridge::resolveRelativePath("C:/models", "tex/diffuse.png") == "C:/models/tex/diffuse.png",
          "resolveRelativePath allows valid nested relative path");
    CHECK(pv::CoreBridge::resolveRelativePath("C:/models", "../secret.png").empty(),
          "resolveRelativePath blocks parent directory traversal");
    CHECK(pv::CoreBridge::resolveRelativePath("C:/models", "C:/Windows/win.ini").empty(),
          "resolveRelativePath blocks absolute Windows path");
}

static void testCameraAndMath() {
    std::cout << "Running testCameraAndMath...\n";
    pv::OrbitCamera cam;
    const pv::Vec3 eye0 = cam.eyePosition();
    cam.orbit(40.0f, 10.0f);
    const pv::Vec3 eye1 = cam.eyePosition();
    CHECK((eye1 - eye0).length() > 0.1f, "Orbit must move camera eye");

    const float d0 = cam.distance();
    cam.zoom(2.0f);
    CHECK(cam.distance() < d0, "Positive zoom must bring camera closer");

    pv::AABB box;
    box.expand(pv::Vec3{-2, -2, -2});
    box.expand(pv::Vec3{2, 2, 2});
    cam.fitToBounds(box, 16.0f / 9.0f);
    CHECK((cam.target() - box.center()).length() < 0.01f, "fitToBounds centers on box");

    cam.setOrthographic(true);
    CHECK(cam.isOrthographic(), "Orthographic toggle works");
    const pv::Mat4 orthoProj = cam.projectionMatrix(16.0f / 9.0f);
    CHECK(std::fabs(orthoProj.m[15] - 1.0f) < 1e-4f, "Ortho projection has m[15] == 1");
}

// True when every corner of the box is between the near and far planes and inside the frame.
static bool boxIsInView(const pv::OrbitCamera& cam, const pv::AABB& box) {
    const pv::Mat4 m = pv::Mat4::multiply(cam.projectionMatrix(16.0f / 9.0f), cam.viewMatrix());
    for (int i = 0; i < 8; ++i) {
        const float x = (i & 1) ? box.max.x : box.min.x;
        const float y = (i & 2) ? box.max.y : box.min.y;
        const float z = (i & 4) ? box.max.z : box.min.z;
        const float w = m.m[3] * x + m.m[7] * y + m.m[11] * z + m.m[15];
        for (int row = 0; row < 3; ++row) {
            const float c = m.m[row] * x + m.m[row + 4] * y + m.m[row + 8] * z + m.m[row + 12];
            if (w <= 0.0f || std::fabs(c) > w) return false;
        }
    }
    return true;
}

static void testCameraFramesAnyModelSize() {
    std::cout << "Running testCameraFramesAnyModelSize...\n";
    for (const float half : {0.01f, 1.0f, 500.0f, 2000.0f, 100000.0f}) {
        pv::AABB box;
        box.expand(pv::Vec3{-half, -half, -half});
        box.expand(pv::Vec3{half, half, half});
        pv::OrbitCamera cam;
        cam.fitToBounds(box, 16.0f / 9.0f);
        CHECK(boxIsInView(cam, box), "fitted box is fully visible, half size " + std::to_string(half));
        const float fitted = cam.distance();
        cam.zoom(-10.0f);
        CHECK(cam.distance() > fitted && boxIsInView(cam, box),
              "zooming out keeps the box visible, half size " + std::to_string(half));
    }
}

static void testProceduralCubeAndCleanup() {
    std::cout << "Running testProceduralCubeAndCleanup...\n";
    for (int i = 0; i < 10; ++i) {
        auto cube = pv::ModelLoader::createProceduralTestCube();
        CHECK(cube != nullptr, "Cube created");
        CHECK(cube->stats.vertexCount == 24, "Cube has 24 vertices");
        CHECK(cube->stats.triangleCount == 12, "Cube has 12 triangles");
        CHECK(cube->bounds.valid(), "Cube bounds valid");
        cube->clear();
        CHECK(cube->meshes.empty() && cube->stats.triangleCount == 0, "Cube cleared cleanly");
    }
}

static void testObjAndMissingTexture() {
    std::cout << "Running testObjAndMissingTexture...\n";
    const fs::path mtlPath = makeTempFile("mat.mtl",
        "newmtl TestMat\n"
        "Kd 0.8 0.2 0.2\n"
        "map_Kd does_not_exist_12345.png\n");
    const fs::path objPath = makeTempFile("tri.obj",
        "mtllib pv_cpp_test_mat.mtl\n"
        "o Tri\n"
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "v 1 1 0\n"
        "usemtl TestMat\n"
        "f 1 2 4 3\n"); // Quad -> should fan triangulate into 2 triangles!

    const pv::LoadResult res = pv::ModelLoader::loadFromFile(objPath.u8string());
    CHECK(res.ok && res.model != nullptr, "OBJ quad should load successfully");
    if (res.model) {
        CHECK(res.model->stats.triangleCount == 2, "Quad triangulated to 2 triangles");
        CHECK(res.model->stats.materialCount == 1, "MTL material loaded");
        CHECK(!res.model->warnings.empty(), "Missing texture must produce warning instead of crash");
    }
    fs::remove(objPath);
    fs::remove(mtlPath);
}

static void testObjMtlOptionsAndMixedNormals() {
    std::cout << "Running testObjMtlOptionsAndMixedNormals...\n";
    // A 1x1 binary PPM: the smallest image stb_image decodes.
    const fs::path tex = makeTempFile("opt tex.ppm", std::string("P6\n1 1\n255\n") + "\x80\x80\xff");
    const fs::path mtlPath = makeTempFile("opt.mtl",
        "newmtl Opt\n"
        "map_Kd -s 1 1 1 -o 0 0 -clamp on pv_cpp_test_opt tex.ppm\n"
        "map_bump -bm 0.500000 pv_cpp_test_opt tex.ppm\n");
    const fs::path objPath = makeTempFile("opt.obj",
        "mtllib pv_cpp_test_opt.mtl\n"
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\n"
        "vn 0 0 1\n"
        "usemtl Opt\n"
        "f 1//1 2//1 3//1\n"
        "f 1 2 4\n"); // no normals, faces -Y

    const pv::LoadResult res = pv::ModelLoader::loadFromFile(objPath.u8string());
    CHECK(res.ok && res.model != nullptr, "OBJ with MTL map options loads");
    if (res.model && !res.model->materials.empty() && !res.model->meshes.empty()) {
        const auto& m = res.model->materials[0];
        CHECK(m.baseColorTexture >= 0, "map_Kd options are not part of the file name");
        CHECK(m.normalTexture >= 0, "map_bump with -bm loads");
        CHECK(res.model->warnings.empty(), "no missing-texture warnings");
        const auto& v = res.model->meshes[0].vertices;
        CHECK(v.size() == 6 && v[0].normal.z > 0.9f, "given normals are kept");
        CHECK(v.size() == 6 && std::fabs(v[3].normal.y) > 0.9f && std::fabs(v[3].normal.z) < 0.1f
                  && v[3].normal.y < 0.0f,
              "a face without normals gets its own face normal");
    }
    fs::remove(objPath);
    fs::remove(mtlPath);
    fs::remove(tex);
}

static void testObjAndStlParts() {
    std::cout << "Running testObjAndStlParts...\n";
    // Two named objects sharing one material; the first is resumed after the second.
    const fs::path objPath = makeTempFile("parts.obj",
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "o Body\nf 1 2 3\n"
        "o Wheel\nf 1 2 3\n"
        "o Body\nf 1 2 3\n");
    const pv::LoadResult obj = pv::ModelLoader::loadFromFile(objPath.u8string());
    CHECK(obj.ok && obj.model && obj.model->nodes.size() == 2, "OBJ lists each named object once");
    if (obj.model && obj.model->nodes.size() == 2) {
        CHECK(obj.model->nodes[0].name == "Body" && obj.model->nodes[1].name == "Wheel", "OBJ part names");
        CHECK(obj.model->meshes.size() == 2 && obj.model->meshes[0].nodeIndex == 0, "OBJ meshes belong to parts");
        CHECK(obj.model->stats.triangleCount == 3, "OBJ keeps all triangles");
    }
    fs::remove(objPath);

    // Two triangles sharing an edge plus one far away: two parts, largest first.
    const char* tri = "facet normal 0 0 1\nouter loop\n";
    const char* end = "endloop\nendfacet\n";
    const std::string stl = std::string("solid s\n")
        + tri + "vertex 9 0 0\nvertex 10 0 0\nvertex 9 1 0\n" + end
        + tri + "vertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\n" + end
        + tri + "vertex 1 0 0\nvertex 1 1 0\nvertex 0 1 0\n" + end
        + "endsolid s\n";
    const fs::path stlPath = makeTempFile("parts.stl", stl.c_str());
    const pv::LoadResult res = pv::ModelLoader::loadFromFile(stlPath.u8string());
    CHECK(res.ok && res.model && res.model->nodes.size() == 2, "STL splits separate pieces");
    if (res.model && res.model->meshes.size() == 2) {
        CHECK(res.model->nodes[0].name == "Part 1", "STL part name");
        CHECK(res.model->meshes[0].indices.size() == 6, "Largest STL piece is Part 1");
        CHECK(res.model->meshes[1].indices.size() == 3, "Small STL piece is Part 2");
    }
    fs::remove(stlPath);
}

static void testStlAsciiAndInvalidFiles() {
    std::cout << "Running testStlAsciiAndInvalidFiles...\n";
    const fs::path stlPath = makeTempFile("tri_ascii.stl",
        "solid tri\n"
        "  facet normal 0 0 1\n"
        "    outer loop\n"
        "      vertex 0 0 0\n"
        "      vertex 1 0 0\n"
        "      vertex 0 1 0\n"
        "    endloop\n"
        "  endfacet\n"
        "endsolid tri\n");

    const pv::LoadResult okRes = pv::ModelLoader::loadFromFile(stlPath.u8string());
    CHECK(okRes.ok && okRes.model && okRes.model->stats.triangleCount == 1, "ASCII STL loads 1 triangle");
    fs::remove(stlPath);

    // Invalid empty file
    const fs::path emptyPath = makeTempFile("empty.obj", "");
    const pv::LoadResult emptyRes = pv::ModelLoader::loadFromFile(emptyPath.u8string());
    CHECK(!emptyRes.ok, "Empty file must fail cleanly");
    fs::remove(emptyPath);

    // Missing file
    const pv::LoadResult missingRes = pv::ModelLoader::loadFromFile("no_such_model_xyz.glb");
    CHECK(!missingRes.ok, "Missing file must fail cleanly");

    // Corrupt FBX header must fail cleanly with FBX error
    const fs::path fbxPath = makeTempFile("planned.fbx", "Kaydara FBX Binary  \0\x1a\0");
    const pv::LoadResult fbxRes = pv::ModelLoader::loadFromFile(fbxPath.u8string());
    CHECK(!fbxRes.ok && fbxRes.error.find("FBX") != std::string::npos, "Truncated FBX fails cleanly with FBX message");
    fs::remove(fbxPath);
}

static void testGlbAndAnimationIfProvided(int argc, char* argv[]) {
    std::cout << "Running testGlbAndAnimation...\n";
    // Build a minimal valid GLB with 1 triangle and 1 rotation animation in memory via temp file.
    const std::string glbPath = (argc > 1) ? std::string(argv[1]) : std::string();
    if (!glbPath.empty() && fs::exists(fs::u8path(glbPath))) {
        const pv::LoadResult res = pv::ModelLoader::loadFromFile(glbPath);
        CHECK(res.ok && res.model != nullptr, "External GLB fixture loads");
        if (res.model) {
            CHECK(res.model->stats.triangleCount > 0, "GLB has triangles");
            if (!res.model->animations.empty()) {
                const auto m0 = res.model->evaluateNodeWorldMatrices(0, 0.0f);
                const auto m1 = res.model->evaluateNodeWorldMatrices(0, 0.5f);
                CHECK(!m0.empty() && m0.size() == m1.size(), "Animation evaluates node matrices");
            }
        }
    }
}

// Regression: glTF allows a parent node to appear AFTER its child. The old code
// only composed parents with index < child, silently dropping the parent transform.
static void testOutOfOrderNodeHierarchy() {
    pv::SceneModel model;

    // node 0: child of node 1, local translation (0, 5, 0)
    // node 1: root, local translation (10, 0, 0)
    pv::SceneNode child;
    child.name = "child";
    child.parent = 1;
    child.translation = {0.0f, 5.0f, 0.0f};
    pv::SceneNode root;
    root.name = "root";
    root.parent = -1;
    root.translation = {10.0f, 0.0f, 0.0f};
    model.nodes = {child, root};

    // A single vertex at the origin of the mesh's node, so its world position equals the node origin.
    pv::MeshData mesh;
    mesh.nodeIndex = 0; // mesh attached to the child, which is listed first
    mesh.vertices.push_back(pv::Vertex{{0.0f, 0.0f, 0.0f}});
    mesh.indices = {0, 0, 0};
    model.meshes.push_back(mesh);

    const auto world = model.evaluateNodeWorldMatrices(-1, 0.0f);
    CHECK(world.size() == 2, "Out-of-order hierarchy keeps node count");
    const pv::Vec3 childOrigin = world[0].transformPoint({0.0f, 0.0f, 0.0f});
    CHECK(std::fabs(childOrigin.x - 10.0f) < 1e-4f && std::fabs(childOrigin.y - 5.0f) < 1e-4f,
          "Child world origin must be (10,5,0) when parent appears later");

    model.recomputeStatsAndBounds();
    CHECK(model.bounds.valid(), "Bounds valid for out-of-order hierarchy");
    CHECK(std::fabs(model.bounds.min.x - 10.0f) < 1e-4f && std::fabs(model.bounds.min.y - 5.0f) < 1e-4f,
          "Bounds must include parent transform for out-of-order nodes");

    // Cycle guard: a 2-cycle must not hang or crash, and must produce finite results.
    pv::SceneModel cyclic;
    pv::SceneNode a;
    a.parent = 1;
    a.translation = {1.0f, 0.0f, 0.0f};
    pv::SceneNode b;
    b.parent = 0;
    b.translation = {0.0f, 2.0f, 0.0f};
    cyclic.nodes = {a, b};
    const auto cycWorld = cyclic.evaluateNodeWorldMatrices(-1, 0.0f);
    CHECK(cycWorld.size() == 2, "Cyclic hierarchy returns one matrix per node");
}

static std::string base64Encode(const std::string& in) {
    static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        out += kAlphabet[(v >> 6) & 63];
        out += kAlphabet[v & 63];
    }
    if (i + 1 == in.size()) {
        const uint32_t v = uint8_t(in[i]) << 16;
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        out += "==";
    } else if (i + 2 == in.size()) {
        const uint32_t v = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        out += kAlphabet[(v >> 6) & 63];
        out += '=';
    }
    return out;
}

// Wraps a glTF JSON document into a GLB container with only a JSON chunk.
static std::string makeGlbFromJson(std::string json) {
    while (json.size() % 4 != 0) json += ' ';
    auto u32 = [](std::string& s, uint32_t v) {
        for (int b = 0; b < 4; ++b) s += static_cast<char>((v >> (8 * b)) & 0xFF);
    };
    std::string glb = "glTF";
    u32(glb, 2);
    u32(glb, static_cast<uint32_t>(12 + 8 + json.size()));
    u32(glb, static_cast<uint32_t>(json.size()));
    u32(glb, 0x4E4F534Au); // 'JSON'
    glb += json;
    return glb;
}

// Regression test: glTF alphaMode must be honoured (Opaque materials must not be
// see-through) and the image cache must decode one image once per colour space.
static void testGltfAlphaModeAndImageCache() {
    std::cout << "Running testGltfAlphaModeAndImageCache...\n";
    const float positions[9] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    const std::string posBytes(reinterpret_cast<const char*>(positions), sizeof(positions));
    const std::string bufferUri = "data:application/octet-stream;base64," + base64Encode(posBytes);
    // 1x1 PNG
    const std::string imageUri = "data:image/png;base64,"
        "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==";

    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"mesh\":0}],"
        "\"meshes\":[{\"primitives\":["
        "{\"attributes\":{\"POSITION\":0},\"material\":0},"
        "{\"attributes\":{\"POSITION\":0},\"material\":1},"
        "{\"attributes\":{\"POSITION\":0},\"material\":2}]}],"
        "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\","
        "\"min\":[0,0,0],\"max\":[1,1,0]}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36}],"
        "\"buffers\":[{\"byteLength\":36,\"uri\":\"" + bufferUri + "\"}],"
        "\"images\":[{\"uri\":\"" + imageUri + "\"}],"
        "\"textures\":[{\"source\":0}],"
        "\"materials\":["
        "{\"name\":\"Visor\",\"alphaMode\":\"MASK\",\"alphaCutoff\":0.3,"
        "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}},"
        "{\"name\":\"Trim\",\"alphaMode\":\"BLEND\","
        "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}},"
        "\"normalTexture\":{\"index\":0}},"
        "{\"name\":\"Body\","
        "\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}"
        "]}";

    const fs::path glbPath = makeTempFile("alpha_modes.glb", makeGlbFromJson(json));
    const pv::LoadResult res = pv::ModelLoader::loadFromFile(glbPath.u8string());
    fs::remove(glbPath);
    CHECK(res.ok && res.model != nullptr, "Synthetic alpha-mode GLB must load");
    if (!res.ok || !res.model) return;

    const auto& mats = res.model->materials;
    CHECK(mats.size() >= 3, "Three glTF materials expected");
    if (mats.size() < 3) return;

    CHECK(mats[0].alphaMode == pv::AlphaMode::Mask, "MASK maps to AlphaMode::Mask");
    CHECK(std::fabs(mats[0].alphaCutoff - 0.3f) < 1e-5f, "alphaCutoff read from glTF");
    CHECK(mats[1].alphaMode == pv::AlphaMode::Blend, "BLEND maps to AlphaMode::Blend");
    CHECK(mats[2].alphaMode == pv::AlphaMode::Opaque, "Missing alphaMode defaults to Opaque");

    const int baseIdx = mats[0].baseColorTexture;
    const int normalIdx = mats[1].normalTexture;
    for (const auto& w : res.model->warnings) std::cerr << "  [warn] " << w << "\n";
    CHECK(baseIdx >= 0 && normalIdx >= 0, "Base colour and normal textures loaded");
    if (baseIdx >= 0 && normalIdx >= 0) {
        CHECK(res.model->textures[baseIdx].srgb, "Base colour texture decoded as sRGB");
        CHECK(!res.model->textures[normalIdx].srgb, "Normal texture decoded as linear");
        CHECK(baseIdx != normalIdx, "Same image in two colour spaces must not share one decode");
    }
    CHECK(mats[2].baseColorTexture == baseIdx, "Same image + colour space is still deduplicated");
}

// GLB with a BIN chunk (binary buffer) for skinning fixtures.
static std::string makeGlbWithBin(const std::string& json, const std::string& bin) {
    auto pad4 = [](std::string& s, char c) { while (s.size() % 4 != 0) s += c; };
    auto u32 = [](std::string& s, uint32_t v) {
        for (int b = 0; b < 4; ++b) s += static_cast<char>((v >> (8 * b)) & 0xFF);
    };
    std::string j = json;
    pad4(j, ' ');
    std::string b = bin;
    pad4(b, '\0');
    std::string glb = "glTF";
    u32(glb, 2);
    u32(glb, static_cast<uint32_t>(12 + 8 + j.size() + 8 + b.size()));
    u32(glb, static_cast<uint32_t>(j.size()));
    u32(glb, 0x4E4F534Au); // 'JSON'
    glb += j;
    u32(glb, static_cast<uint32_t>(b.size()));
    u32(glb, 0x004E4942u); // 'BIN\0'
    glb += b;
    return glb;
}

// Regression test: skin data is loaded and yields the correct joint palette, and
// KHR_materials_emissive_strength scales the emissive factor.
static void testGltfSkinAndEmissiveStrength() {
    std::cout << "Running testGltfSkinAndEmissiveStrength...\n";
    std::vector<char> bin(108, 0);
    const float positions[9] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    const uint16_t joints[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}; // every vertex uses joint 0
    const float weights[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::memcpy(bin.data() + 0, positions, sizeof(positions));
    std::memcpy(bin.data() + 36, joints, sizeof(joints));
    std::memcpy(bin.data() + 60, weights, sizeof(weights));
    const std::string binStr(bin.begin(), bin.end());

    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0,1]}],"
        "\"nodes\":[{\"mesh\":0,\"skin\":0},{\"translation\":[0,2,0]}],"
        "\"skins\":[{\"joints\":[1]}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1,\"WEIGHTS_0\":2},\"material\":0}]}],"
        "\"materials\":[{\"emissiveFactor\":[0.5,0.5,0.5],"
        "\"extensions\":{\"KHR_materials_emissive_strength\":{\"emissiveStrength\":2.0}}}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":3,\"type\":\"VEC4\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":3,\"type\":\"VEC4\"}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":24},"
        "{\"buffer\":0,\"byteOffset\":60,\"byteLength\":48}],"
        "\"buffers\":[{\"byteLength\":108}]}";

    const fs::path glbPath = makeTempFile("skin_emissive.glb", makeGlbWithBin(json, binStr));
    const pv::LoadResult res = pv::ModelLoader::loadFromFile(glbPath.u8string());
    fs::remove(glbPath);
    CHECK(res.ok && res.model != nullptr, "Synthetic skinned GLB must load");
    if (!res.ok || !res.model) return;

    const auto& model = *res.model;
    CHECK(model.skins.size() == 1 && model.skins[0].joints.size() == 1, "One skin with one joint");
    if (model.skins.empty() || model.meshes.empty()) return;
    CHECK(model.meshes[0].skinIndex == 0, "Mesh references its skin");
    CHECK(model.skins[0].joints[0] == 1, "Joint refers to node 1");

    // Joint world = translation (0,2,0); inverse bind = identity => palette moves the origin to (0,2,0).
    std::vector<pv::Mat4> world(2, pv::Mat4::identity());
    world[1] = pv::Mat4::fromTRS(pv::Vec3{0.0f, 2.0f, 0.0f}, pv::Quat{0.0f, 0.0f, 0.0f, 1.0f}, pv::Vec3{1.0f, 1.0f, 1.0f});
    const auto palette = model.evaluateSkinJointMatrices(0, world);
    CHECK(palette.size() == 1, "Palette has one matrix per joint");
    if (palette.size() == 1) {
        const pv::Vec3 p = palette[0].transformPoint(pv::Vec3{0.0f, 0.0f, 0.0f});
        CHECK(std::fabs(p.x) < 1e-5f && std::fabs(p.y - 2.0f) < 1e-5f && std::fabs(p.z) < 1e-5f,
              "Joint palette applies joint world transform");
    }

    const pv::MeshData& mesh = model.meshes[0];
    CHECK(std::fabs(mesh.vertices[0].weights[0] - 1.0f) < 1e-6f, "Joint weights read from WEIGHTS_0");
    CHECK(mesh.vertices[0].joints[0] == 0, "Joint indices read from JOINTS_0");

    CHECK(!model.materials.empty() && std::fabs(model.materials[0].emissiveFactor.x - 1.0f) < 1e-5f,
          "KHR_materials_emissive_strength scales emissive (0.5 * 2.0)");
    // Skinned bounds must reflect joint transform (translation +2 along Y)
    CHECK(std::fabs(model.bounds.min.y - 2.0f) < 1e-4f && std::fabs(model.bounds.max.y - 3.0f) < 1e-4f,
          "Skinned mesh bounds incorporate joint transforms");
}

// Regression test: STEP holds the earlier key, and CUBICSPLINE reads the middle of
// each (in-tangent, value, out-tangent) triple and follows the tangents.
static void testGltfAnimationInterpolation() {
    std::cout << "Running testGltfAnimationInterpolation...\n";
    std::vector<float> f(74, 0.0f);
    f[3] = 1.0f; f[7] = 1.0f;                     // positions (floats 0..8)
    f[11] = 1.0f; f[14] = 1.0f; f[17] = 1.0f;     // morph deltas (9..17)
    f[19] = 2.0f;                                 // times 0, 2 (18..19)
    f[26] = 4.0f;                                 // translation: out-tangent of key 0 (20..37)
    f[32] = 10.0f;                                // translation: value of key 1
    for (int i = 38; i < 41; ++i) f[i] = 1.0f;    // scale: key 0 (38..40)
    for (int i = 41; i < 44; ++i) f[i] = 3.0f;    // scale: key 1 (41..43)
    f[46] = 1.0f;                                 // weight: out-tangent of key 0 (44..49)
    f[48] = 1.0f;                                 // weight: value of key 1
    f[57] = 1.0f;                                 // rotation: identity at key 0 (50..73)
    f[68] = f[69] = 0.70710678f;                  // rotation: 90 degrees about Z at key 1
    const std::string bin(reinterpret_cast<const char*>(f.data()), f.size() * sizeof(float));

    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"targets\":[{\"POSITION\":1}]}]}],"
        "\"animations\":[{\"samplers\":["
        "{\"input\":2,\"output\":3,\"interpolation\":\"CUBICSPLINE\"},"
        "{\"input\":2,\"output\":4,\"interpolation\":\"STEP\"},"
        "{\"input\":2,\"output\":5,\"interpolation\":\"CUBICSPLINE\"},"
        "{\"input\":2,\"output\":6,\"interpolation\":\"CUBICSPLINE\"}],"
        "\"channels\":["
        "{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"translation\"}},"
        "{\"sampler\":1,\"target\":{\"node\":0,\"path\":\"scale\"}},"
        "{\"sampler\":2,\"target\":{\"node\":0,\"path\":\"weights\"}},"
        "{\"sampler\":3,\"target\":{\"node\":0,\"path\":\"rotation\"}}]}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},"
        "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\",\"min\":[0],\"max\":[2]},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":6,\"type\":\"VEC3\"},"
        "{\"bufferView\":4,\"componentType\":5126,\"count\":2,\"type\":\"VEC3\"},"
        "{\"bufferView\":5,\"componentType\":5126,\"count\":6,\"type\":\"SCALAR\"},"
        "{\"bufferView\":6,\"componentType\":5126,\"count\":6,\"type\":\"VEC4\"}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":8},"
        "{\"buffer\":0,\"byteOffset\":80,\"byteLength\":72},"
        "{\"buffer\":0,\"byteOffset\":152,\"byteLength\":24},"
        "{\"buffer\":0,\"byteOffset\":176,\"byteLength\":24},"
        "{\"buffer\":0,\"byteOffset\":200,\"byteLength\":96}],"
        "\"buffers\":[{\"byteLength\":296}]}";

    const fs::path glbPath = makeTempFile("interpolation.glb", makeGlbWithBin(json, bin));
    const pv::LoadResult res = pv::ModelLoader::loadFromFile(glbPath.u8string());
    fs::remove(glbPath);
    CHECK(res.ok && res.model != nullptr, "Synthetic interpolation GLB must load");
    if (!res.ok || !res.model) return;
    const auto& model = *res.model;

    const auto at = [&](float time, float x) {
        return model.evaluateNodeWorldMatrices(0, time)[0].transformPoint(pv::Vec3{x, 0.0f, 0.0f});
    };
    CHECK(std::fabs(at(1.0f, 0.0f).x - 6.0f) < 1e-4f, "CUBICSPLINE translation follows tangents");
    CHECK(std::fabs(at(2.0f, 0.0f).x - 10.0f) < 1e-4f, "CUBICSPLINE translation ends on the last value");
    const auto axis = [&](float time) { // the node's local X axis: rotation times scale
        const pv::Vec3 o = at(time, 0.0f);
        const pv::Vec3 p = at(time, 1.0f);
        return pv::Vec3{p.x - o.x, p.y - o.y, p.z - o.z};
    };
    const auto length = [](const pv::Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
    CHECK(std::fabs(length(axis(1.9f)) - 1.0f) < 1e-4f, "STEP scale holds the earlier key");
    CHECK(std::fabs(length(axis(2.0f)) - 3.0f) < 1e-4f, "STEP scale jumps at the key");
    CHECK(std::fabs(axis(1.0f).x - 0.70710678f) < 1e-4f && std::fabs(axis(1.0f).y - 0.70710678f) < 1e-4f,
          "CUBICSPLINE rotation is normalised");

    const auto weights = model.evaluateMorphWeights(0, 0, 1.0f, {});
    CHECK(weights.size() == 1 && std::fabs(weights[0] - 0.75f) < 1e-4f, "CUBICSPLINE morph weight follows tangents");
}

// Regression test: skins exceeding 128 joints (and crossing the 256-joint palette
// texture row boundary) must load without warning and remain skinned.
static void testLargeSkinPaletteAbove128Joints() {
    std::cout << "Running testLargeSkinPaletteAbove128Joints...\n";
    constexpr size_t kJointCount = 300;
    constexpr size_t kVertCount = 6;

    const float positions[kVertCount * 3] = {
        0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.0f,
    };
    const uint16_t joints[kVertCount * 4] = {
        129, 0,   0, 0,
        255, 0,   0, 0,
        256, 0,   0, 0,
        299, 0,   0, 0,
        129, 299, 0, 0,
        0,   0,   0, 0,
    };
    const float weights[kVertCount * 4] = {
        1.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.0f, 0.0f,
        0.5f, 0.5f, 0.0f, 0.0f,
        1.0f, 0.0f, 0.0f, 0.0f,
    };

    std::vector<pv::Mat4> ibms(kJointCount, pv::Mat4::identity());
    ibms[299] = pv::Mat4::translation({-1.0f, -3.0f, 0.0f});

    const size_t posBytes = sizeof(positions);
    const size_t jntBytes = sizeof(joints);
    const size_t wgtBytes = sizeof(weights);
    const size_t ibmBytes = ibms.size() * sizeof(pv::Mat4);
    const size_t posOff = 0;
    const size_t jntOff = posOff + posBytes;
    const size_t wgtOff = jntOff + jntBytes;
    const size_t ibmOff = wgtOff + wgtBytes;
    const size_t totalBytes = ibmOff + ibmBytes;

    std::vector<char> bin(totalBytes, 0);
    std::memcpy(bin.data() + posOff, positions, posBytes);
    std::memcpy(bin.data() + jntOff, joints, jntBytes);
    std::memcpy(bin.data() + wgtOff, weights, wgtBytes);
    std::memcpy(bin.data() + ibmOff, ibms.data(), ibmBytes);
    const std::string binStr(bin.begin(), bin.end());

    std::string nodesJson = "{\"mesh\":0,\"skin\":0}";
    std::string sceneNodesJson = "0";
    std::string skinJointsJson;
    for (size_t j = 0; j < kJointCount; ++j) {
        const size_t nodeIdx = j + 1;
        sceneNodesJson += "," + std::to_string(nodeIdx);
        if (j > 0) skinJointsJson += ",";
        skinJointsJson += std::to_string(nodeIdx);
        if (j == 129) nodesJson += ",{\"translation\":[5,0,0]}";
        else if (j == 255) nodesJson += ",{\"translation\":[0,7,0]}";
        else if (j == 256) nodesJson += ",{\"translation\":[0,0,9]}";
        else if (j == 299) nodesJson += ",{\"translation\":[11,13,0]}";
        else nodesJson += ",{}";
    }

    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[" + sceneNodesJson + "]}],"
        "\"nodes\":[" + nodesJson + "],"
        "\"skins\":[{\"joints\":[" + skinJointsJson + "],\"inverseBindMatrices\":3}],"
        "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"JOINTS_0\":1,\"WEIGHTS_0\":2},\"material\":0}]}],"
        "\"materials\":[{\"name\":\"LargeSkinMat\"}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":6,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,0,0]},"
        "{\"bufferView\":1,\"componentType\":5123,\"count\":6,\"type\":\"VEC4\"},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":6,\"type\":\"VEC4\"},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":" + std::to_string(kJointCount) + ",\"type\":\"MAT4\"}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(posOff) + ",\"byteLength\":" + std::to_string(posBytes) + "},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(jntOff) + ",\"byteLength\":" + std::to_string(jntBytes) + "},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(wgtOff) + ",\"byteLength\":" + std::to_string(wgtBytes) + "},"
        "{\"buffer\":0,\"byteOffset\":" + std::to_string(ibmOff) + ",\"byteLength\":" + std::to_string(ibmBytes) + "}],"
        "\"buffers\":[{\"byteLength\":" + std::to_string(totalBytes) + "}]}";

    const fs::path glbPath = makeTempFile("skin_300_joints.glb", makeGlbWithBin(json, binStr));
    const pv::LoadResult res = pv::ModelLoader::loadFromFile(glbPath.u8string());
    fs::remove(glbPath);
    CHECK(res.ok && res.model != nullptr, "Synthetic 300-joint skinned GLB must load");
    if (!res.ok || !res.model) return;

    const auto& model = *res.model;
    CHECK(model.warnings.empty(), "300-joint skin must not emit an unskinned warning");
    CHECK(model.skins.size() == 1 && model.skins[0].joints.size() == kJointCount, "Skin retains all 300 joints");
    CHECK(model.meshes.size() == 1 && model.meshes[0].skinIndex == 0, "Mesh remains bound to skin 0");
    if (model.skins.empty() || model.meshes.empty()) return;

    const auto& verts = model.meshes[0].vertices;
    CHECK(verts.size() == kVertCount, "All 6 vertices loaded");
    if (verts.size() == kVertCount) {
        CHECK(verts[0].joints[0] == 129, "Joint index 129 preserved");
        CHECK(verts[1].joints[0] == 255, "Joint index 255 preserved");
        CHECK(verts[2].joints[0] == 256, "Joint index 256 preserved");
        CHECK(verts[3].joints[0] == 299, "Joint index 299 preserved");
        CHECK(verts[4].joints[0] == 129 && verts[4].joints[1] == 299, "Blended joint indices preserved");
    }

    const auto world = model.evaluateNodeWorldMatrices(-1, 0.0f);
    const auto palette = model.evaluateSkinJointMatrices(0, world);
    CHECK(palette.size() == kJointCount, "Evaluated palette has all 300 matrices");
    if (palette.size() == kJointCount) {
        const pv::Vec3 p129 = palette[129].transformPoint({0.0f, 0.0f, 0.0f});
        const pv::Vec3 p255 = palette[255].transformPoint({0.0f, 0.0f, 0.0f});
        const pv::Vec3 p256 = palette[256].transformPoint({0.0f, 0.0f, 0.0f});
        const pv::Vec3 p299 = palette[299].transformPoint({0.0f, 0.0f, 0.0f});
        CHECK(std::fabs(p129.x - 5.0f) < 1e-4f, "Joint 129 transform applied");
        CHECK(std::fabs(p255.y - 7.0f) < 1e-4f, "Joint 255 transform applied");
        CHECK(std::fabs(p256.z - 9.0f) < 1e-4f, "Joint 256 transform applied");
        CHECK(std::fabs(p299.x - 10.0f) < 1e-4f && std::fabs(p299.y - 10.0f) < 1e-4f,
              "Joint 299 combines node world translation and inverseBindMatrix");
    }

    // Bounds must reflect skinned vertex positions (min=(0,0,0), max=(10,10,9)).
    CHECK(std::fabs(model.bounds.min.x) < 1e-4f && std::fabs(model.bounds.min.y) < 1e-4f && std::fabs(model.bounds.min.z) < 1e-4f,
          "300-joint skinned bounds min matches skinned vertices");
    CHECK(std::fabs(model.bounds.max.x - 10.0f) < 1e-4f && std::fabs(model.bounds.max.y - 10.0f) < 1e-4f && std::fabs(model.bounds.max.z - 9.0f) < 1e-4f,
          "300-joint skinned bounds max matches skinned vertices");
}

// Hiding a node must also hide its descendants (rig subtree), but not siblings.
static void testNodeVisibilityWalksAncestors() {
    std::cout << "Running testNodeVisibilityWalksAncestors...\n";
    pv::SceneModel model;
    model.nodes.resize(4);
    model.nodes[0].parent = -1; // root
    model.nodes[1].parent = 0;  // child of root
    model.nodes[2].parent = 1;  // grandchild
    model.nodes[3].parent = 0;  // sibling of node 1
    const std::vector<bool> hidden = {false, true, false, false};
    CHECK(!model.isNodeHidden(0, hidden), "Root stays visible");
    CHECK(model.isNodeHidden(1, hidden), "Hidden node is hidden");
    CHECK(model.isNodeHidden(2, hidden), "Descendant of hidden node is hidden");
    CHECK(!model.isNodeHidden(3, hidden), "Sibling stays visible");
    CHECK(!model.isNodeHidden(-1, hidden), "No node means not hidden");
}

static void testPhase1SettingsAndHelpers() {
    std::cout << "Running testPhase1SettingsAndHelpers...\n";
    // Camera Bottom preset and rotateYaw
    pv::OrbitCamera cam;
    cam.applyPreset(pv::CameraPreset::Bottom);
    CHECK(cam.pitchDegrees() < -80.0f, "Bottom camera preset sets negative pitch");
    const float yaw0 = cam.yawDegrees();
    cam.rotateYaw(45.0f);
    CHECK(std::fabs(cam.yawDegrees() - (yaw0 + 45.0f)) < 1e-4f, "rotateYaw advances yaw accurately");

    // Wheel zoom glide: moves part way each frame and ends exactly on the target
    float pendingZoom = 3.0f;
    float appliedZoom = 0.0f;
    for (int i = 0; i < 60 && pendingZoom != 0.0f; ++i) {
        const float share = ViewerController::wheelZoomShare(pendingZoom, 0.016f);
        CHECK(share > 0.0f && share <= pendingZoom, "wheelZoomShare moves toward the target without passing it");
        pendingZoom -= share;
        appliedZoom += share;
    }
    CHECK(pendingZoom == 0.0f && std::fabs(appliedZoom - 3.0f) < 1e-4f, "wheel zoom finishes on the target");

    // Screenshot path normalization
    CHECK(ViewerController::ensurePngPath("C:/tmp/shot") == "C:/tmp/shot.png", "ensurePngPath appends .png");
    CHECK(ViewerController::ensurePngPath("C:/tmp/shot.PNG") == "C:/tmp/shot.PNG", "ensurePngPath preserves .PNG");
    CHECK(ViewerController::ensurePngPath("").isEmpty(), "ensurePngPath handles empty string");

    // Recent file deduplication and max cap
    QStringList many;
    for (int i = 0; i < 15; ++i) many << QString("C:/m%1.glb").arg(i);
    many << "c:/m3.glb"; // case-insensitive duplicate
    const QStringList deduped = ViewerController::deduplicateRecents(many, 10);
    CHECK(deduped.size() == 10, "deduplicateRecents caps at 10");

    // Settings INI round-trip in temp directory (never touches %APPDATA%)
    const fs::path iniPath = fs::temp_directory_path() / "pv_cpp_test_settings.ini";
    fs::remove(iniPath);
    {
        QSettings writer(QString::fromStdString(iniPath.u8string()), QSettings::IniFormat);
        ViewerController::SettingsData s;
        s.recentFiles = {"C:/a.glb", "C:/b.obj", "c:/A.GLB"};
        s.backgroundPreset = 2;
        s.showGrid = false;
        s.showAxes = false;
        s.inspectorOpen = false;
        s.activeTheme = "midnight_amber";
        ViewerController::saveSettings(writer, s);
    }
    {
        QSettings reader(QString::fromStdString(iniPath.u8string()), QSettings::IniFormat);
        const ViewerController::SettingsData loaded = ViewerController::loadSettings(reader);
        CHECK(loaded.recentFiles.size() == 2, "Loaded recents deduplicated");
        CHECK(loaded.backgroundPreset == 2, "Loaded backgroundPreset matches");
        CHECK(!loaded.showGrid && !loaded.showAxes, "Loaded grid/axes flags match");
        CHECK(!loaded.inspectorOpen, "Loaded inspectorOpen matches");
        CHECK(loaded.activeTheme == "midnight_amber", "Loaded activeTheme matches");
    }
    fs::remove(iniPath);
}

static void testSiblingModelPath() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "pv_sibling_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    for (const char* name : {"part2.stl", "part10.obj", "Part1.glb", "notes.txt"}) {
        std::ofstream(dir / name) << "x";
    }

    const auto sibling = [&dir](const char* from, int step) {
        const QString path = QString::fromStdString((dir / from).string());
        return QFileInfo(ViewerController::siblingModelPath(path, step)).fileName();
    };
    CHECK(sibling("Part1.glb", 1) == "part2.stl", "next model follows natural name order");
    CHECK(sibling("part2.stl", 1) == "part10.obj", "part10 sorts after part2");
    CHECK(sibling("part10.obj", 1) == "Part1.glb", "next wraps to the first model");
    CHECK(sibling("Part1.glb", -1) == "part10.obj", "previous wraps to the last model");
    CHECK(sibling("part3.stl", 1) == "part10.obj", "next from a removed file");
    CHECK(sibling("part3.stl", -1) == "part2.stl", "previous from a removed file");

    fs::remove(dir / "part2.stl");
    fs::remove(dir / "part10.obj");
    CHECK(sibling("Part1.glb", 1).isEmpty(), "a single model has no sibling");
    fs::remove_all(dir);
}

static void testPhase2LightingAndHdr() {
    std::cout << "Running testPhase2LightingAndHdr...\n";
    const auto neutral = pv::evaluateLightingRig(pv::LightingPreset::Neutral, 35.0f, 48.0f);
    const auto rim = pv::evaluateLightingRig(pv::LightingPreset::Rim, 35.0f, 48.0f);
    const auto hardKey = pv::evaluateLightingRig(pv::LightingPreset::HardKey, -60.0f, 30.0f);

    CHECK(std::fabs(neutral.keyDir.length() - 1.0f) < 1e-4f, "Neutral keyDir normalized");
    CHECK(std::fabs(rim.rimDir.length() - 1.0f) < 1e-4f, "Rim rimDir normalized");
    CHECK(std::fabs(hardKey.fillDir.length() - 1.0f) < 1e-4f, "HardKey fillDir normalized");
    CHECK(rim.rimColor.z > neutral.rimColor.z, "Rim preset boosts rim light");
    CHECK(hardKey.keyColor.x > neutral.keyColor.x, "HardKey preset boosts key light");

    // Synthetic 4x2 uncompressed Radiance RGBE .hdr file (all pixels valid positive HDR)
    std::string hdr = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 4\n";
    for (int i = 0; i < 8; ++i) {
        // RGBE = (128, 128, 128, 128) => linear ~0.5
        hdr.push_back(static_cast<char>(128));
        hdr.push_back(static_cast<char>(128));
        hdr.push_back(static_cast<char>(128));
        hdr.push_back(static_cast<char>(128));
    }
    const fs::path hdrPath = makeTempFile("env.hdr", hdr);
    const auto okHdr = pv::ModelLoader::loadHdrEnvironment(hdrPath.u8string());
    fs::remove(hdrPath);
    CHECK(okHdr.ok && okHdr.env != nullptr, "Synthetic HDR environment loads via stbi_loadf");
    if (okHdr.env) {
        CHECK(okHdr.env->width == 4 && okHdr.env->height == 2, "HDR dimensions preserved");
        CHECK(okHdr.env->rgbaPixels.size() == 32, "HDR RGBA float buffer allocated");
        CHECK(okHdr.env->rgbaPixels[0] > 0.25f && okHdr.env->rgbaPixels[0] < 1.0f, "HDR pixel value decoded");
    }

    const fs::path badHdrPath = makeTempFile("bad.hdr", "not an hdr image");
    const auto badHdr = pv::ModelLoader::loadHdrEnvironment(badHdrPath.u8string());
    fs::remove(badHdrPath);
    CHECK(!badHdr.ok, "Invalid HDR fails cleanly");
}

static void testPhase3UnitsAnimationMorphAndFbx() {
    std::cout << "Running testPhase3UnitsAnimationMorphAndFbx...\n";
    // Units formatting
    const pv::Vec3 sz{1.5f, 2.0f, 0.25f};
    CHECK(ViewerController::formatDimensions(sz, 0) == "1.50 × 2.00 × 0.25 m", "Meters formatting");
    CHECK(ViewerController::formatDimensions(sz, 1) == "150.0 × 200.0 × 25.0 cm", "Centimeters formatting");
    CHECK(ViewerController::formatDimensions(sz, 2) == "1500 × 2000 × 250 mm", "Millimeters formatting");
    CHECK(ViewerController::formatBoundsVec({1.0f, 0.0f, 0.0f}, 1).endsWith(" cm"), "Bounds vec suffix cm");

    // Unit persistence round-trip
    const fs::path iniPath = fs::temp_directory_path() / "pv_cpp_test_units.ini";
    fs::remove(iniPath);
    {
        QSettings writer(QString::fromStdString(iniPath.u8string()), QSettings::IniFormat);
        ViewerController::SettingsData s;
        s.unitSystem = 2;
        ViewerController::saveSettings(writer, s);
    }
    {
        QSettings reader(QString::fromStdString(iniPath.u8string()), QSettings::IniFormat);
        const auto loaded = ViewerController::loadSettings(reader);
        CHECK(loaded.unitSystem == 2, "Loaded unitSystem persisted");
    }
    fs::remove(iniPath);

    // Animation A-B loop & non-loop stop
    bool stopped = false;
    double t1 = ViewerController::advanceAnimationTime(1.8, 0.5, 2.0, true, false, 0.0, 2.0, stopped);
    CHECK(!stopped && std::fabs(t1 - 0.3) < 1e-5, "Full clip loop wraps cleanly");
    double t2 = ViewerController::advanceAnimationTime(1.8, 0.5, 2.0, false, false, 0.0, 2.0, stopped);
    CHECK(stopped && std::fabs(t2 - 2.0) < 1e-5, "Non-loop stops at clip end");
    double t3 = ViewerController::advanceAnimationTime(0.9, 0.25, 2.0, true, true, 0.5, 1.0, stopped);
    CHECK(!stopped && std::fabs(t3 - 0.65) < 1e-5, "A-B loop wraps inside [0.5, 1.0]");
    double t4 = ViewerController::advanceAnimationTime(0.2, 0.05, 2.0, true, true, 0.5, 1.0, stopped);
    CHECK(!stopped && t4 >= 0.5 - 1e-5, "Time before A clamps into range");

    // Synthetic GLB with 1 morph target (POSITION delta +2 along Y) + animated weights [0 -> 1]
    std::vector<char> bin(88, 0);
    const float positions[9] = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    const float deltas[9] = {0.0f, 2.0f, 0.0f, 0.0f, 2.0f, 0.0f, 0.0f, 2.0f, 0.0f};
    const float times[2] = {0.0f, 1.0f};
    const float weights[2] = {0.0f, 1.0f};
    std::memcpy(bin.data() + 0, positions, sizeof(positions));
    std::memcpy(bin.data() + 36, deltas, sizeof(deltas));
    std::memcpy(bin.data() + 72, times, sizeof(times));
    std::memcpy(bin.data() + 80, weights, sizeof(weights));
    const std::string binStr(bin.begin(), bin.end());

    const std::string json =
        "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
        "\"nodes\":[{\"mesh\":0}],"
        "\"meshes\":[{\"weights\":[0.25],\"extras\":{\"targetNames\":[\"Lift\"]},"
        "\"primitives\":[{\"attributes\":{\"POSITION\":0},\"targets\":[{\"POSITION\":1}]}]}],"
        "\"animations\":[{\"name\":\"LiftAnim\",\"samplers\":[{\"input\":2,\"output\":3}],"
        "\"channels\":[{\"sampler\":0,\"target\":{\"node\":0,\"path\":\"weights\"}}]}],"
        "\"accessors\":["
        "{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[1,1,0]},"
        "{\"bufferView\":1,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,2,0],\"max\":[0,2,0]},"
        "{\"bufferView\":2,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\",\"min\":[0],\"max\":[1]},"
        "{\"bufferView\":3,\"componentType\":5126,\"count\":2,\"type\":\"SCALAR\"}],"
        "\"bufferViews\":["
        "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":36},"
        "{\"buffer\":0,\"byteOffset\":72,\"byteLength\":8},"
        "{\"buffer\":0,\"byteOffset\":80,\"byteLength\":8}],"
        "\"buffers\":[{\"byteLength\":88}]}";

    const fs::path glbPath = makeTempFile("morph.glb", makeGlbWithBin(json, binStr));
    const auto morphRes = pv::ModelLoader::loadFromFile(glbPath.u8string());
    fs::remove(glbPath);
    CHECK(morphRes.ok && morphRes.model != nullptr, "Synthetic morph GLB loads");
    if (morphRes.model) {
        CHECK(morphRes.model->hasMorphTargets(), "Model reports morph targets");
        const auto wNoAnim = morphRes.model->evaluateMorphWeights(0, -1, 0.0f, {});
        CHECK(wNoAnim.size() == 1 && std::fabs(wNoAnim[0] - 0.25f) < 1e-5f, "Default morph weight loaded");
        const auto wHalf = morphRes.model->evaluateMorphWeights(0, 0, 0.5f, {});
        CHECK(wHalf.size() == 1 && std::fabs(wHalf[0] - 0.5f) < 1e-5f, "Animated morph weight interpolated at t=0.5");
        const auto mv = morphRes.model->evaluateMorphedVertices(0, wHalf);
        CHECK(!mv.empty() && std::fabs(mv[0].position.y - 1.0f) < 1e-5f, "Morphed vertex position = base + 0.5 * delta");
        std::vector<std::vector<float>> ov{{1.0f}};
        const auto wOv = morphRes.model->evaluateMorphWeights(0, 0, 0.5f, ov);
        CHECK(wOv.size() == 1 && std::fabs(wOv[0] - 1.0f) < 1e-5f, "Override slider replaces animated weight");
    }

    // Vendored ufbx FBX loader availability & minimal ASCII FBX triangle load
    CHECK(pv::FbxLoader::isAvailable(), "FbxLoader reports available with vendored ufbx");
    const std::string asciiFbx =
        "; FBX 7.4.0 project file\n"
        "FBXHeaderExtension:  {\n"
        "    FBXHeaderVersion: 1003\n"
        "    FBXVersion: 7400\n"
        "}\n"
        "Objects:  {\n"
        "    Geometry: 1, \"Geometry::Tri\", \"Mesh\" {\n"
        "        Vertices: *9 {\n"
        "            a: 0,0,0, 1,0,0, 0,1,0\n"
        "        }\n"
        "        PolygonVertexIndex: *3 {\n"
        "            a: 0,1,-3\n"
        "        }\n"
        "        GeometryVersion: 124\n"
        "    }\n"
        "    Model: 2, \"Model::Tri\", \"Mesh\" {\n"
        "        Version: 232\n"
        "    }\n"
        "}\n"
        "Connections:  {\n"
        "    C: \"OO\",2,0\n"
        "    C: \"OO\",1,2\n"
        "}\n";
    const fs::path fbxTriPath = makeTempFile("tri.fbx", asciiFbx);
    const auto fbxTriRes = pv::FbxLoader::loadFromFile(fbxTriPath.u8string());
    // The viewer loads through ModelLoader, which once dropped the FBX model.
    const auto viaModelLoader = pv::ModelLoader::loadFromFile(fbxTriPath.u8string());
    CHECK(viaModelLoader.ok && viaModelLoader.model && viaModelLoader.model->stats.triangleCount == 1,
          "ModelLoader keeps the FBX model");
    fs::remove(fbxTriPath);
    CHECK(fbxTriRes.ok && fbxTriRes.model != nullptr, "Minimal ASCII FBX triangle loads via ufbx");
    if (fbxTriRes.model) {
        CHECK(fbxTriRes.model->stats.triangleCount == 1, "ASCII FBX triangle has 1 triangle");
        CHECK(fbxTriRes.model->stats.vertexCount == 3, "ASCII FBX triangle has 3 vertices");
    }
}

static void testTangentsShadowAndTelemetry() {
    std::cout << "Running testTangentsShadowAndTelemetry...\n";

    // Precomputed vertex tangents: XY plane triangle with standard UV mapping -> T = +X, handedness = +1
    pv::MeshData mesh;
    mesh.vertices.resize(3);
    mesh.vertices[0].position = {0.0f, 0.0f, 0.0f}; mesh.vertices[0].normal = {0.0f, 0.0f, 1.0f}; mesh.vertices[0].uv = {0.0f, 0.0f};
    mesh.vertices[1].position = {1.0f, 0.0f, 0.0f}; mesh.vertices[1].normal = {0.0f, 0.0f, 1.0f}; mesh.vertices[1].uv = {1.0f, 0.0f};
    mesh.vertices[2].position = {0.0f, 1.0f, 0.0f}; mesh.vertices[2].normal = {0.0f, 0.0f, 1.0f}; mesh.vertices[2].uv = {0.0f, 1.0f};
    mesh.indices = {0, 1, 2};
    pv::computeMeshTangents(mesh);
    for (int i = 0; i < 3; ++i) {
        const pv::Vec4& t = mesh.vertices[i].tangent;
        const float len = std::sqrt(t.x * t.x + t.y * t.y + t.z * t.z);
        CHECK(std::fabs(len - 1.0f) < 1e-4f, "Tangent is unit length");
        CHECK(std::fabs(t.x - 1.0f) < 1e-4f && std::fabs(t.y) < 1e-4f && std::fabs(t.z) < 1e-4f, "Tangent aligns with +X");
        CHECK(std::fabs(t.w - 1.0f) < 1e-4f || std::fabs(t.w + 1.0f) < 1e-4f, "Tangent handedness is +/-1");
    }

    // Degenerate UV fallback still produces unit orthogonal tangent
    pv::MeshData deg;
    deg.vertices.resize(3);
    deg.vertices[0].position = {0.0f, 0.0f, 0.0f}; deg.vertices[0].normal = {0.0f, 1.0f, 0.0f}; deg.vertices[0].uv = {0.5f, 0.5f};
    deg.vertices[1].position = {1.0f, 0.0f, 0.0f}; deg.vertices[1].normal = {0.0f, 1.0f, 0.0f}; deg.vertices[1].uv = {0.5f, 0.5f};
    deg.vertices[2].position = {0.0f, 0.0f, 1.0f}; deg.vertices[2].normal = {0.0f, 1.0f, 0.0f}; deg.vertices[2].uv = {0.5f, 0.5f};
    deg.indices = {0, 1, 2};
    pv::computeMeshTangents(deg);
    const pv::Vec4& dt = deg.vertices[0].tangent;
    const float dlen = std::sqrt(dt.x * dt.x + dt.y * dt.y + dt.z * dt.z);
    CHECK(std::fabs(dlen - 1.0f) < 1e-4f, "Degenerate UV tangent fallback is unit length");
    CHECK(std::fabs(dt.y) < 1e-4f, "Degenerate UV tangent fallback orthogonal to +Y normal");

    // Directional light shadow matrix maps bounds center inside NDC [-1, 1]
    pv::AABB bounds;
    bounds.expand(pv::Vec3{-1.0f, -1.0f, -1.0f});
    bounds.expand(pv::Vec3{ 1.0f,  1.0f,  1.0f});
    const pv::Mat4 lvp = pv::Renderer::computeDirectionalLightMatrix(bounds, {0.5f, 0.8f, 0.4f});
    const pv::Vec3 ndcCenter = lvp.transformPoint(bounds.center());
    CHECK(std::isfinite(ndcCenter.x) && std::isfinite(ndcCenter.y) && std::isfinite(ndcCenter.z), "Light matrix produces finite NDC");
    CHECK(std::fabs(ndcCenter.x) < 1.0f && std::fabs(ndcCenter.y) < 1.0f && std::fabs(ndcCenter.z) < 1.0f, "Bounds center inside light NDC");

    // CPU memory telemetry on SceneModel
    pv::SceneModel model;
    model.meshes.push_back(mesh);
    model.recomputeStatsAndBounds();
    CHECK(model.stats.estimatedCpuMemoryBytes >= 3 * sizeof(pv::Vertex) + 3 * sizeof(uint32_t), "CPU memory telemetry reports mesh bytes");
}

static void testTriangleOrder() {
    std::cout << "Running testTriangleOrder...\n";
    // A 40 x 40 grid written one row of cells apart, so neighbours are far from each other.
    constexpr uint32_t kSide = 40;
    std::vector<uint32_t> indices;
    for (uint32_t pass = 0; pass < 2; ++pass) {
        for (uint32_t y = pass; y < kSide; y += 2) {
            for (uint32_t x = 0; x < kSide; ++x) {
                const uint32_t a = y * (kSide + 1) + x, b = a + 1, c = a + kSide + 1, d = c + 1;
                indices.insert(indices.end(), {a, b, c, b, d, c});
            }
        }
    }
    const size_t vertexCount = (kSide + 1) * (kSide + 1);
    // Triangles in a comparable form: rotation removed, winding kept.
    const auto triangles = [](const std::vector<uint32_t>& list) {
        std::vector<std::array<uint32_t, 3>> out;
        for (size_t i = 0; i + 2 < list.size(); i += 3) {
            std::array<uint32_t, 3> t{list[i], list[i + 1], list[i + 2]};
            std::rotate(t.begin(), std::min_element(t.begin(), t.end()), t.end());
            out.push_back(t);
        }
        std::sort(out.begin(), out.end());
        return out;
    };
    const auto transforms = [vertexCount](const std::vector<uint32_t>& list) {
        std::vector<size_t> entered(vertexCount, 0);
        size_t clock = 17, misses = 0;
        for (const uint32_t i : list) {
            if (clock - entered[i] > 16) { entered[i] = clock++; ++misses; }
        }
        return misses;
    };
    std::vector<uint32_t> ordered = indices;
    pv::optimizeTriangleOrder(ordered, vertexCount);
    CHECK(triangles(ordered) == triangles(indices), "reorder keeps every triangle and its winding");
    CHECK(transforms(ordered) * 4 < transforms(indices) * 3, "reorder reuses more cached vertices");

    std::vector<uint32_t> outOfRange{0, 1, 2, 0, 2, 9};
    const std::vector<uint32_t> before = outOfRange;
    pv::optimizeTriangleOrder(outOfRange, 3);
    CHECK(outOfRange == before, "reorder leaves invalid index data alone");
}

// A one-triangle glTF next to its own .bin; `indexAccessor` and `posCount` let a test break it.
static std::string writeTriangleGltf(const fs::path& dir, uint16_t lastIndex, const std::string& posCount,
                                     bool posHasView, const std::string& binUri, const std::string& extra) {
    fs::create_directories(dir);
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint16_t idx[4] = {0, 1, lastIndex, 0};
    std::ofstream bin(dir / "tri.bin", std::ios::binary);
    bin.write(reinterpret_cast<const char*>(pos), sizeof(pos));
    bin.write(reinterpret_cast<const char*>(idx), sizeof(idx));
    bin.close();
    const fs::path gltf = dir / "tri.gltf";
    std::ofstream(gltf) << "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"uri\":\"" << binUri
        << "\",\"byteLength\":44}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},"
        << "{\"buffer\":0,\"byteOffset\":36,\"byteLength\":6}],\"accessors\":[{"
        << (posHasView ? "\"bufferView\":0," : "") << "\"componentType\":5126,\"type\":\"VEC3\",\"count\":" << posCount
        << "},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":3}],"
        << "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1" << (extra.empty() ? "" : ",\"material\":0")
        << "}]}],\"nodes\":[{\"mesh\":0}]" << extra << "}";
    return gltf.u8string();
}

static void testGltfHostileAndUnusualFiles() {
    std::cout << "Running testGltfHostileAndUnusualFiles...\n";
    const fs::path root = fs::temp_directory_path() / "pv_cpp_test_hostile";
    fs::remove_all(root);
    const auto load = [](const std::string& path) { return pv::ModelLoader::loadFromFile(path); };

    CHECK(load(writeTriangleGltf(root / "ok", 2, "3", true, "tri.bin", "")).ok, "baseline triangle loads");

    // Non-ASCII folder names must work (paths are UTF-8 throughout).
    CHECK(load(writeTriangleGltf(root / fs::u8path(u8"\u092E\u0949\u0921\u0932"), 2, "3", true, "tri.bin", "")).ok,
          "glTF in a non-ASCII folder loads");

    // Percent-encoded URIs are how glTF spells spaces.
    const std::string textured = writeTriangleGltf(root / "space", 2, "3", true, "tri.bin",
        ",\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}],"
        "\"textures\":[{\"source\":0}],\"images\":[{\"uri\":\"my%20tex.ppm\"}]");
    std::ofstream(root / "space" / "my tex.ppm", std::ios::binary) << "P6\n1 1\n255\nabc";
    const auto spaced = load(textured);
    CHECK(spaced.ok && spaced.model && spaced.model->textures.size() == 1, "percent-encoded texture URI loads");

    writeTriangleGltf(root / "outside", 2, "3", true, "tri.bin", "");
    CHECK(!load(writeTriangleGltf(root / "escape", 2, "3", true, "../outside/tri.bin", "")).ok,
          "buffer URI may not leave the model folder");
    CHECK(!load(writeTriangleGltf(root / "overrun", 2, "1000000", true, "tri.bin", "")).ok,
          "accessor longer than its buffer view is rejected");
    CHECK(!load(writeTriangleGltf(root / "index", 60000, "3", true, "tri.bin", "")).ok,
          "index past the last vertex is rejected");
    CHECK(!load(writeTriangleGltf(root / "huge", 2, "4000000000", false, "tri.bin", "")).ok,
          "an impossible vertex count fails cleanly instead of throwing");
    fs::remove_all(root);
}

// One triangle whose JSON is written by the caller; tri.bin holds positions, then uint32 indices 0 1 2.
static std::string writeRawGltf(const fs::path& dir, const std::string& json) {
    fs::create_directories(dir);
    const float pos[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const uint32_t idx[3] = {0, 1, 2};
    std::ofstream bin(dir / "tri.bin", std::ios::binary);
    bin.write(reinterpret_cast<const char*>(pos), sizeof(pos));
    bin.write(reinterpret_cast<const char*>(idx), sizeof(idx));
    bin.close();
    std::ofstream(dir / "tri.gltf") << "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"uri\":\"tri.bin\",\"byteLength\":48}],"
        << "\"bufferViews\":[{\"buffer\":0,\"byteLength\":36},{\"buffer\":0,\"byteOffset\":36,\"byteLength\":12}],"
        << "\"nodes\":[{\"mesh\":0}]," << json << "}";
    return (dir / "tri.gltf").u8string();
}

static std::string triangleAccessors(const std::string& indexCount) {
    return "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":3},"
           "{\"bufferView\":1,\"componentType\":5125,\"type\":\"SCALAR\",\"count\":" + indexCount + "}]";
}

static const char* const kTriangleMesh = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]";

static void testLoaderCraftedFiles() {
    std::cout << "Running testLoaderCraftedFiles...\n";
    const fs::path root = fs::temp_directory_path() / "pv_cpp_test_crafted";
    fs::remove_all(root);
    const auto load = [](const std::string& path) { return pv::ModelLoader::loadFromFile(path); };

    // 4 * (count - 1) wraps to zero in 64 bits, which slips past a naive size check.
    CHECK(!load(writeRawGltf(root / "wrap", triangleAccessors("4611686018427387905") + "," + kTriangleMesh)).ok,
          "an accessor count that overflows the size check is rejected");

    // Positions stored only as sparse values (no base buffer view).
    const auto sparse = load(writeRawGltf(root / "sparse",
        std::string("\"accessors\":[{\"componentType\":5126,\"type\":\"VEC3\",\"count\":3,\"sparse\":{\"count\":3,"
                    "\"indices\":{\"bufferView\":1,\"componentType\":5125},\"values\":{\"bufferView\":0}}},"
                    "{\"bufferView\":1,\"componentType\":5125,\"type\":\"SCALAR\",\"count\":3}],") + kTriangleMesh));
    CHECK(sparse.ok && sparse.model && sparse.model->bounds.max.x == 1.0f && sparse.model->bounds.max.y == 1.0f,
          "sparse accessor values are applied");

    const auto draco = load(writeRawGltf(root / "meshopt", triangleAccessors("3") + "," + kTriangleMesh +
        ",\"extensionsUsed\":[\"EXT_meshopt_compression\"],\"extensionsRequired\":[\"EXT_meshopt_compression\"]"));
    CHECK(!draco.ok && draco.error.find("EXT_meshopt_compression") != std::string::npos,
          "a required extension that is not supported is named in the error");

    const auto plain = load(writeRawGltf(root / "plain", triangleAccessors("3") + "," + kTriangleMesh +
        ",\"materials\":[{\"name\":\"red\"}]"));
    CHECK(plain.ok && plain.model && !plain.model->meshes.empty() && plain.model->meshes[0].materialIndex >= 0 &&
          plain.model->materials[static_cast<size_t>(plain.model->meshes[0].materialIndex)].name != "red",
          "a primitive without a material does not borrow the first one");

    // Binary STL stores raw floats, so it can carry infinity.
    std::string stl(84 + 100, '\0');
    const uint32_t two = 2;
    std::memcpy(&stl[80], &two, 4);
    const float inff = std::numeric_limits<float>::infinity();
    const float facets[2][12] = {{0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0}, {0, 0, 1, inff, 0, 0, 1, 0, 0, 0, 1, 0}};
    std::memcpy(&stl[84], facets[0], 48);
    std::memcpy(&stl[134], facets[1], 48);
    const auto inf = load(makeTempFile("inf.stl", stl).u8string());
    CHECK(!inf.ok || (inf.model && std::isfinite(inf.model->bounds.max.x)), "bounds stay finite");
    fs::remove_all(root);
}

static void testPlyPickingAndSection() {
    std::cout << "Running testPlyPickingAndSection...\n";
    const fs::path path = fs::temp_directory_path() / "pv_cpp_test_quad.ply";
    std::ofstream(path) << "ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\nproperty float y\n"
                           "property float z\nelement face 1\nproperty list uchar int vertex_indices\n"
                           "end_header\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n4 0 1 2 3\n";
    const pv::LoadResult quad = pv::ModelLoader::loadFromFile(path.u8string());
    CHECK(quad.ok && quad.model, "PLY loads in the viewer");
    if (!quad.ok || !quad.model) return;
    CHECK(quad.model->stats.triangleCount == 2, "PLY quad is two triangles");
    CHECK(quad.model->meshes[0].vertices[0].normal.z > 0.99f, "missing PLY normals are computed");

    pv::OrbitCamera camera;
    camera.applyPreset(pv::CameraPreset::Front);
    for (const bool ortho : {false, true}) {
        camera.setOrthographic(ortho);
        float x = 0.0f, y = 0.0f;
        CHECK(pv::projectToNdc(camera, 1.5f, {0.5f, 0.25f, 0.0f}, x, y), "point is in front of the camera");
        pv::Vec3 hit;
        CHECK(pv::pickSurface(*quad.model, {}, pv::cameraRay(camera, 1.5f, x, y), hit), "ray hits the quad");
        CHECK(std::fabs(hit.x - 0.5f) < 1e-3f && std::fabs(hit.y - 0.25f) < 1e-3f, "picked point matches");

        pv::PoseView cut;
        cut.clip = pv::sectionPlane(quad.model->bounds, 1, 0.5f, false); // removes x > 0
        CHECK(!pv::pickSurface(*quad.model, cut, pv::cameraRay(camera, 1.5f, x, y), hit), "cut surface is not picked");
        cut.clip = pv::sectionPlane(quad.model->bounds, 1, 0.5f, true);
        CHECK(pv::pickSurface(*quad.model, cut, pv::cameraRay(camera, 1.5f, x, y), hit), "flipped cut keeps it");
    }
    std::error_code ec;
    fs::remove(path, ec);
}

// Both files are the same Blender sphere, exported with and without Draco compression.
static void testDracoGlb() {
    std::cout << "Running testDracoGlb...\n";
    const fs::path assets = fs::path(__FILE__).parent_path() / "assets";
    const auto plain = pv::ModelLoader::loadFromFile((assets / "sphere_plain.glb").u8string());
    const auto packed = pv::ModelLoader::loadFromFile((assets / "sphere_draco.glb").u8string());
    CHECK(plain.ok && plain.model, "plain sphere loads");
    CHECK(packed.ok && packed.model, "Draco sphere loads");
    if (!plain.ok || !packed.ok) return;
    CHECK(packed.model->stats.triangleCount == plain.model->stats.triangleCount, "same triangle count");
    const pv::Vec3 d = packed.model->bounds.size() - plain.model->bounds.size();
    CHECK(d.length() < 0.01f, "same size");
    for (const auto& v : packed.model->meshes[0].vertices) {
        if (std::fabs(v.position.length() - 1.0f) > 0.01f || std::fabs(v.normal.length() - 1.0f) > 0.01f) {
            CHECK(false, "decoded vertex lies on the sphere and has a unit normal");
            break;
        }
    }
}

static void testAssimpFormats() {
    std::cout << "Running testAssimpFormats...\n";
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "pv_assimp_test";
    fs::remove_all(root);
    fs::create_directories(root / "model");

    // The C++ lists and the Rust probe must name the same extensions.
    const auto probes = [&](const auto& list, PvModelFormat expected) {
        for (const char* ext : list) {
            const fs::path file = root / (std::string("probe.") + ext);
            std::ofstream(file, std::ios::binary) << "data";
            const pv::FileProbeResult result = pv::CoreBridge::probeFile(file.u8string());
            CHECK(result.isSupported && result.format == expected, ext);
        }
    };
    probes(pv::formats::kAssimp, PV_FORMAT_ASSIMP);
    probes(pv::formats::kBlender, PV_FORMAT_BLENDER);

    const std::string off = (root / "model" / "tetra.off").u8string();
    std::ofstream(fs::u8path(off)) << "OFF\n4 4 0\n0 0 0\n1 0 0\n0 1 0\n0 0 1\n"
                                      "3 0 2 1\n3 0 1 3\n3 0 3 2\n3 1 2 3\n";
    pv::LoadResult loaded = pv::ModelLoader::loadFromFile(off);
    CHECK(loaded.ok && loaded.model, "OFF loads through Assimp");
    if (loaded.model) CHECK(loaded.model->stats.triangleCount == 4, "OFF tetrahedron has 4 triangles");

    const std::string out = (root / "model" / "tetra.obj").u8string();
    const pv::ConvertResult converted = pv::MeshConverter::convert(off, out);
    CHECK(converted.ok && converted.triangleCount == 4, "OFF converts to OBJ");

    // A model must not pull in files from outside its own folder.
    std::ofstream(root / "outside.ac") << "x";
    pv::FolderIOSystem files(off);
    CHECK(files.Exists("tetra.off"), "file beside the model is readable");
    CHECK(!files.Exists("../outside.ac"), "parent folder is blocked");
    CHECK(!files.Exists((root / "outside.ac").u8string().c_str()), "absolute path outside is blocked");

    const std::string broken = (root / "model" / "broken.dae").u8string();
    std::ofstream(fs::u8path(broken)) << "<COLLADA><broken";
    loaded = pv::ModelLoader::loadFromFile(broken);
    CHECK(!loaded.ok && !loaded.error.empty(), "corrupt DAE reports an error");
    fs::remove_all(root);
}

int main(int argc, char* argv[]) {
    testCoreBridge();
    testCameraAndMath();
    testCameraFramesAnyModelSize();
    testProceduralCubeAndCleanup();
    testObjAndMissingTexture();
    testObjMtlOptionsAndMixedNormals();
    testObjAndStlParts();
    testStlAsciiAndInvalidFiles();
    testGlbAndAnimationIfProvided(argc, argv);
    testOutOfOrderNodeHierarchy();
    testGltfAlphaModeAndImageCache();
    testGltfSkinAndEmissiveStrength();
    testGltfAnimationInterpolation();
    testLargeSkinPaletteAbove128Joints();
    testNodeVisibilityWalksAncestors();
    testPhase1SettingsAndHelpers();
    testSiblingModelPath();
    testPlyPickingAndSection();
    testDracoGlb();
    testPhase2LightingAndHdr();
    testPhase3UnitsAnimationMorphAndFbx();
    testTangentsShadowAndTelemetry();
    testTriangleOrder();
    testGltfHostileAndUnusualFiles();
    testLoaderCraftedFiles();
    testAssimpFormats();

    if (g_failures == 0) {
        std::cout << "ALL C++ TESTS PASSED.\n";
        return 0;
    }
    std::cerr << g_failures << " C++ test assertion(s) FAILED.\n";
    return 1;
}
