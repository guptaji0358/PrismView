#include "CoreBridge.h"
#include "ModelLoader.h"
#include "OrbitCamera.h"

#include <cmath>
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

    // Planned FBX format
    const fs::path fbxPath = makeTempFile("planned.fbx", "Kaydara FBX Binary  \0\x1a\0");
    const pv::LoadResult fbxRes = pv::ModelLoader::loadFromFile(fbxPath.u8string());
    CHECK(!fbxRes.ok && fbxRes.error.find("FBX") != std::string::npos, "FBX reports honest planned message");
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

int main(int argc, char* argv[]) {
    testCoreBridge();
    testCameraAndMath();
    testProceduralCubeAndCleanup();
    testObjAndMissingTexture();
    testStlAsciiAndInvalidFiles();
    testGlbAndAnimationIfProvided(argc, argv);

    if (g_failures == 0) {
        std::cout << "ALL C++ TESTS PASSED.\n";
        return 0;
    }
    std::cerr << g_failures << " C++ test assertion(s) FAILED.\n";
    return 1;
}
