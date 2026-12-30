// Round-trip tests for the built-in mesh converter readers and writers.
// Uses only MeshConverterInternal functions, so it needs no Qt or Rust core.
#include "MeshConverter.h"
#include "MeshConverterInternal.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace fs = std::filesystem;
using namespace pv::convert_detail;

static int g_failures = 0;

#define CHECK(cond, msg)                                                       \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::cerr << "[FAIL] " << msg << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
            ++g_failures;                                                      \
        }                                                                      \
    } while (0)

static FlatMesh makeQuad() {
    // Two triangles forming a unit square in XY, with normals and UVs.
    FlatMesh m;
    m.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    m.normals.assign(4, {0, 0, 1});
    m.uvs = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    m.indices = {0, 1, 2, 0, 2, 3};
    m.hasNormals = true;
    m.hasUVs = true;
    return m;
}

static std::string tmp(const std::string& name) {
    return (fs::temp_directory_path() / ("pv_conv_test_" + name)).u8string();
}

static void testObjRoundTrip() {
    const FlatMesh src = makeQuad();
    std::string err;
    const std::string p = tmp("quad.obj");
    CHECK(writeObj(p, src, err), "writeObj failed: " + err);
    FlatMesh back;
    CHECK(readObj(p, back, err), "readObj failed: " + err);
    CHECK(back.indices.size() == 6, "OBJ round trip: expected 6 indices, got " + std::to_string(back.indices.size()));
    CHECK(back.positions.size() == 6 || back.positions.size() == 4, "OBJ round trip: unexpected vertex count");
    CHECK(back.hasUVs && back.hasNormals, "OBJ round trip: lost UV or normal flags");
}

static void testObjQuadFanTriangulation() {
    const std::string p = tmp("ngon.obj");
    std::ofstream(fs::u8path(p)) << "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\nf 1 2 3 4\n";
    FlatMesh m;
    std::string err;
    CHECK(readObj(p, m, err), "readObj n-gon failed: " + err);
    CHECK(m.indices.size() == 6, "n-gon should fan into 2 triangles");
}

static void testObjNegativeIndices() {
    const std::string p = tmp("neg.obj");
    std::ofstream(fs::u8path(p)) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n";
    FlatMesh m;
    std::string err;
    CHECK(readObj(p, m, err), "negative OBJ indices failed: " + err);
    CHECK(m.indices.size() == 3, "negative OBJ indices should yield one triangle");
}

static void testStlBinaryRoundTrip() {
    const FlatMesh src = makeQuad();
    std::string err;
    const std::string p = tmp("quad.stl");
    CHECK(writeStl(p, src, err), "writeStl failed: " + err);
    FlatMesh back;
    CHECK(readStl(p, back, err), "readStl failed: " + err);
    CHECK(back.indices.size() == 6, "STL round trip: expected 6 indices");
    CHECK(back.positions[2].x == 1.0f && back.positions[2].y == 1.0f, "STL round trip: positions changed");
}

static void testStlAscii() {
    const std::string p = tmp("tri.stl");
    std::ofstream(fs::u8path(p))
        << "solid t\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\n"
           "endloop\nendfacet\nendsolid t\n";
    FlatMesh m;
    std::string err;
    CHECK(readStl(p, m, err), "ASCII STL failed: " + err);
    CHECK(m.indices.size() == 3, "ASCII STL should yield one triangle");
}

static void testPlyBinaryRoundTrip() {
    const FlatMesh src = makeQuad();
    std::string err;
    const std::string p = tmp("quad.ply");
    CHECK(writePly(p, src, err), "writePly failed: " + err);
    FlatMesh back;
    CHECK(readPly(p, back, err), "readPly failed: " + err);
    CHECK(back.positions.size() == 4, "PLY round trip: expected 4 vertices, got " + std::to_string(back.positions.size()));
    CHECK(back.indices.size() == 6, "PLY round trip: expected 6 indices");
    CHECK(back.hasNormals && back.hasUVs, "PLY round trip: lost normal or UV");
}

static void testPlyAscii() {
    const std::string p = tmp("ascii.ply");
    std::ofstream(fs::u8path(p))
        << "ply\nformat ascii 1.0\nelement vertex 3\nproperty float x\nproperty float y\nproperty float z\n"
           "element face 1\nproperty list uchar int vertex_indices\nend_header\n"
           "0 0 0\n1 0 0\n0 1 0\n3 0 1 2\n";
    FlatMesh m;
    std::string err;
    CHECK(readPly(p, m, err), "ASCII PLY failed: " + err);
    CHECK(m.indices.size() == 3, "ASCII PLY should yield one triangle");
}

static void testGlbHeader() {
    const FlatMesh src = makeQuad();
    std::string err;
    const std::string p = tmp("quad.glb");
    CHECK(writeGlb(p, src, err), "writeGlb failed: " + err);
    std::ifstream f(fs::u8path(p), std::ios::binary);
    uint32_t magic = 0, version = 0, length = 0;
    f.read(reinterpret_cast<char*>(&magic), 4);
    f.read(reinterpret_cast<char*>(&version), 4);
    f.read(reinterpret_cast<char*>(&length), 4);
    CHECK(magic == 0x46546C67u, "GLB magic must be 'glTF'");
    CHECK(version == 2u, "GLB version must be 2");
    CHECK(length == fs::file_size(fs::u8path(p)), "GLB total length must match file size");
}

static void testBlendExtension() {
    CHECK(pv::MeshConverter::isBlendExtension("scene.blend"), "isBlendExtension: .blend should match");
    CHECK(pv::MeshConverter::isBlendExtension("SCENE.BLEND"), "isBlendExtension: case-insensitive match expected");
    CHECK(!pv::MeshConverter::isBlendExtension("scene.obj"), "isBlendExtension: .obj must not match");
    CHECK(!pv::MeshConverter::isBlendExtension("scene.blend1"), "isBlendExtension: .blend1 must not match");
    CHECK(!pv::MeshConverter::isBlendExtension("blend"), "isBlendExtension: bare name must not match");
}

static void testBlendWithoutBlenderSetsBlenderMissing() {
    // Only meaningful when no Blender can be found on this machine.
    if (!pv::MeshConverter::findBlender().empty()) {
        std::cout << "[skip] Blender is installed; blenderMissing check skipped.\n";
        return;
    }
    const std::string out = tmp("from_blend.obj");
    const pv::ConvertResult r = pv::MeshConverter::convert(tmp("no_such_scene.blend"), out);
    CHECK(!r.ok, "convert .blend without Blender must fail");
    CHECK(r.blenderMissing, "convert .blend without Blender must set blenderMissing");
    CHECK(!r.error.empty(), "convert .blend without Blender must report an error message");
    CHECK(!fs::exists(fs::u8path(out)), "failed .blend conversion must not write output");
}

static void testPlyFaceIndexOutOfRangeIsRejected() {
    const std::string in = tmp("bad_index.ply");
    std::ofstream(fs::u8path(in)) << "ply\nformat ascii 1.0\nelement vertex 3\n"
        "property float x\nproperty float y\nproperty float z\nelement face 1\n"
        "property list uchar int vertex_indices\nend_header\n0 0 0\n1 0 0\n0 1 0\n3 0 1 900000000\n";
    const std::string out = tmp("bad_index.stl");
    fs::remove(fs::u8path(out));
    const pv::ConvertResult r = pv::MeshConverter::convert(in, out);
    CHECK(!r.ok, "PLY with an out-of-range face index must fail");
    CHECK(!fs::exists(fs::u8path(out)), "no output for a PLY with a bad index");
}

int main() {
    testBlendExtension();
    testBlendWithoutBlenderSetsBlenderMissing();
    testObjRoundTrip();
    testObjQuadFanTriangulation();
    testObjNegativeIndices();
    testStlBinaryRoundTrip();
    testStlAscii();
    testPlyBinaryRoundTrip();
    testPlyAscii();
    testGlbHeader();
    testPlyFaceIndexOutOfRangeIsRejected();
    if (g_failures == 0) {
        std::cout << "All converter tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " converter test(s) failed.\n";
    return 1;
}
