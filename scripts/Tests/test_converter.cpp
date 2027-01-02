// Round-trip tests for the built-in mesh converter readers and writers.
// Uses only MeshConverterInternal functions, so it needs no Qt or Rust core.
#include "ConverterController.h"
#include "MeshConverter.h"
#include "MeshConverterInternal.h"
#include "ModelLoader.h"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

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

// FlatMesh UVs use the glTF convention (v = 0 at the top); OBJ and PLY put v = 0 at the bottom.
static void testUvConvention() {
    const std::string obj = tmp("uv.obj");
    std::ofstream(fs::u8path(obj)) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0.25\nf 1/1 2/1 3/1\n";
    FlatMesh m;
    std::string err;
    CHECK(readObj(obj, m, err), "readObj UV failed: " + err);
    CHECK(!m.uvs.empty() && m.uvs[0].y == 0.75f, "OBJ v must be flipped on read");

    const std::string ply = tmp("uv.ply");
    CHECK(writePly(ply, m, err), "writePly UV failed: " + err);
    FlatMesh back;
    CHECK(readPly(ply, back, err), "readPly UV failed: " + err);
    CHECK(!back.uvs.empty() && back.uvs[0].y == 0.75f, "PLY UV must survive a round trip");

    // Through GLB (glTF convention) and back to OBJ the original value must return.
    const std::string glb = tmp("uv.glb");
    const std::string out = tmp("uv_back.obj");
    CHECK(pv::MeshConverter::convert(obj, glb).ok, "OBJ to GLB failed");
    CHECK(pv::MeshConverter::convert(glb, out).ok, "GLB to OBJ failed");
    std::ifstream f(fs::u8path(out));
    std::string line;
    bool found = false;
    while (std::getline(f, line)) {
        if (line.rfind("vt 0 0.25", 0) == 0) found = true;
    }
    CHECK(found, "OBJ written from GLB must keep the original v");
}

static void testStlBinaryWithTrailingBytes() {
    std::string err;
    const std::string p = tmp("padded.stl");
    CHECK(writeStl(p, makeQuad(), err), "writeStl failed: " + err);
    std::ofstream(fs::u8path(p), std::ios::binary | std::ios::app) << "xx";
    FlatMesh m;
    CHECK(readStl(p, m, err), "binary STL with trailing bytes failed: " + err);
    CHECK(m.indices.size() == 6, "padded STL: expected 6 indices");
}

static void testStlZeroNormalsAreComputed() {
    const std::string in = tmp("zero_n.stl");
    std::ofstream(fs::u8path(in))
        << "solid t\nfacet normal 0 0 0\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\n"
           "endloop\nendfacet\nendsolid t\n";
    const std::string out = tmp("zero_n.ply");
    CHECK(pv::MeshConverter::convert(in, out).ok, "STL to PLY failed");
    FlatMesh m;
    std::string err;
    CHECK(readPly(out, m, err), "readPly failed: " + err);
    CHECK(!m.normals.empty() && m.normals[0].z == 1.0f, "zero STL normals must be replaced by face normals");
}

// A stand-in "Blender" that never finishes in time: cancelling must stop the export.
static void testBlendExportCanBeCancelled() {
    const std::string fake = tmp("slow_blender.bat");
    std::ofstream(fs::u8path(fake)) << "@ping -n 30 127.0.0.1 >nul\n";
    const std::string previous = pv::MeshConverter::blenderOverride();
    pv::MeshConverter::setBlenderOverride(fake);
    pv::MeshConverter::setCancelRequested(true);
    const auto start = std::chrono::steady_clock::now();
    const pv::ConvertResult r = pv::MeshConverter::convert(tmp("scene.blend"), tmp("cancelled.obj"));
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start);
    pv::MeshConverter::setCancelRequested(false);
    pv::MeshConverter::setBlenderOverride(previous);
    CHECK(!r.ok && r.error == "Conversion cancelled.", "cancelled export must say so: " + r.error);
    CHECK(seconds.count() < 15, "cancel must not wait for the export to finish");
}

// Real export, run only where Blender is installed. The second run replaces an existing file.
static void testBlendExportWithInstalledBlender() {
    if (pv::MeshConverter::findBlender().empty()) {
        std::cout << "[skip] Blender is not installed; .blend export check skipped.\n";
        return;
    }
    const std::string in = (fs::path(__FILE__).parent_path() / "assets" / "cube.blend").u8string();
    const std::string glb = tmp("cube.glb");
    for (int run = 0; run < 2; ++run) {
        const pv::ConvertResult r = pv::MeshConverter::convert(in, glb);
        CHECK(r.ok, "cube.blend to GLB failed: " + r.error);
    }
    CHECK(!fs::exists(fs::u8path(glb + ".part")), "no partial file may be left behind");
    const pv::ConvertResult obj = pv::MeshConverter::convert(in, tmp("cube.obj"));
    CHECK(obj.ok && obj.triangleCount > 0, "cube.blend to OBJ failed: " + obj.error);
}

// A list whose count type is unknown consumes no bytes, so a huge element count would spin.
static void testPlyUnknownListCountTypeIsRejected() {
    const std::string p = tmp("spin.ply");
    std::ofstream(fs::u8path(p), std::ios::binary)
        << "ply\nformat binary_little_endian 1.0\nelement face 9000000000000000000\n"
           "property list bogus int vertex_indices\nend_header\n";
    FlatMesh m;
    std::string err;
    CHECK(!readPly(p, m, err) && err.find("type") != std::string::npos, "unknown PLY list count type: " + err);
}

static void testFailedWriteKeepsExistingOutput() {
    const std::string in = tmp("keep_in.obj");
    std::string err;
    CHECK(writeObj(in, makeQuad(), err), "writeObj failed: " + err);
    const std::string out = tmp("keep_out.stl");
    std::ofstream(fs::u8path(out), std::ios::binary) << "original";
    fs::create_directories(fs::u8path(out + ".part"));  // blocks the temporary file
    const pv::ConvertResult r = pv::MeshConverter::convert(in, out);
    CHECK(!r.ok && fs::file_size(fs::u8path(out)) == 8, "a failed write must leave the old output alone");
    fs::remove_all(fs::u8path(out + ".part"));
}

static void testNonFiniteVerticesAreRejected() {
    const std::string in = tmp("inf.obj");
    std::ofstream(fs::u8path(in)) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";
    const std::string ply = tmp("inf.ply");
    std::ofstream(fs::u8path(ply))
        << "ply\nformat ascii 1.0\nelement vertex 3\nproperty double x\nproperty double y\nproperty double z\n"
           "element face 1\nproperty list uchar int vertex_indices\nend_header\n1e39 0 0\n1 0 0\n0 1 0\n3 0 1 2\n";
    CHECK(pv::MeshConverter::convert(in, tmp("finite.glb")).ok, "finite mesh converts");
    CHECK(!pv::MeshConverter::convert(ply, tmp("inf.glb")).ok, "a non-finite position must not be written to GLB");
}

// A textured quad keeps its material and texture in every format that can store them.
static void testMaterialsSurviveConversion() {
    const fs::path dir = fs::temp_directory_path() / "pv_conv_test_mat";
    fs::remove_all(dir);
    fs::create_directories(dir / "out");
    // 1x1 red PNG.
    const unsigned char png[] = {
        0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x01,
        0x00,0x00,0x00,0x01,0x08,0x02,0x00,0x00,0x00,0x90,0x77,0x53,0xDE,0x00,0x00,0x00,0x0C,0x49,0x44,0x41,
        0x54,0x08,0xD7,0x63,0xF8,0xCF,0xC0,0x00,0x00,0x03,0x01,0x01,0x00,0x18,0xDD,0x8D,0xB0,0x00,0x00,0x00,
        0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
    std::ofstream(dir / "red.png", std::ios::binary).write(reinterpret_cast<const char*>(png), sizeof(png));
    std::ofstream(dir / "quad.mtl") << "newmtl red\nKd 1 0 0\nmap_Kd red.png\n";
    std::ofstream(dir / "quad.obj") << "mtllib quad.mtl\nv 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl red\nf 1/1 2/2 3/3 4/4\n";
    const std::string in = (dir / "quad.obj").u8string();

    for (const char* ext : {"glb", "gltf", "fbx", "dae", "obj", "3ds", "3mf", "x3d"}) {
        const fs::path out = dir / "out" / (std::string("model.") + ext);
        for (int run = 0; run < 2; ++run) {  // the second run replaces the first
            const pv::ConvertResult r = pv::MeshConverter::convert(in, out.u8string());
            CHECK(r.ok, std::string("textured OBJ to ") + ext + " failed: " + r.error);
        }
        CHECK(fs::exists(out) && fs::file_size(out) > 0, std::string("no output for ") + ext);
    }
    CHECK(fs::exists(dir / "out" / "model_textures" / "texture0.png"), "texture file must be written");
    for (const char* ext : {"x", "off", "ac", "amf", "ase", "b3d", "cob", "dxf", "hmp", "ifc", "iqm", "irr", "irrmesh", "lwo", "lws", "md2", "md3", "md5mesh", "mdc", "mdl", "ms3d", "ndo", "nff", "pmx", "q3o", "q3s", "sib", "smd", "ter", "xgl", "zgl"}) {
        const fs::path out = dir / "out" / (std::string("all.") + ext);
        const pv::ConvertResult r = pv::MeshConverter::convert(in, out.u8string());
        CHECK(r.ok, std::string("textured OBJ to ") + ext + " failed: " + r.error);
        if (!r.ok) continue;
        const pv::LoadResult loaded = pv::ModelLoader::loadFromFile(out.u8string());
        CHECK(loaded.ok, std::string("textured ") + ext + " does not read back: " + loaded.error);
    }
    for (const auto& entry : fs::directory_iterator(dir / "out")) {
        CHECK(entry.path().extension() != ".parts", "no staging folder may be left behind");
    }
    // A single-object model used to come out of the 3MF writer empty.
    for (const char* ext : {"3mf", "dae", "3ds"}) {
        const pv::ConvertResult r = pv::MeshConverter::convert(
            (dir / "out" / (std::string("model.") + ext)).u8string(), tmp(std::string("back_") + ext + ".stl"));
        CHECK(r.ok && r.triangleCount == 2, std::string(ext) + " output must read back: " + r.error);
    }
    // The GLB holds the image itself, so it converts on without the source folder.
    const fs::path alone = dir / "alone";
    fs::create_directories(alone);
    fs::copy_file(dir / "out" / "model.glb", alone / "model.glb");
    const pv::ConvertResult back = pv::MeshConverter::convert((alone / "model.glb").u8string(),
                                                              (alone / "back.obj").u8string());
    CHECK(back.ok && fs::exists(alone / "back_textures" / "texture0.png"), "GLB must embed the texture: " + back.error);

    if (pv::MeshConverter::findBlender().empty()) {
        std::cout << "[skip] Blender is not installed; USD, Alembic and BLEND output skipped.\n";
        return;
    }
    for (const char* ext : {"usd", "usdz", "abc", "blend"}) {
        const fs::path out = dir / "out" / (std::string("scene.") + ext);
        const pv::ConvertResult r = pv::MeshConverter::convert(in, out.u8string());
        CHECK(r.ok && fs::exists(out), std::string("textured OBJ to ") + ext + " failed: " + r.error);
    }
    const pv::ConvertResult viaGlb = pv::MeshConverter::convert((dir / "out" / "model.3mf").u8string(),
                                                                (dir / "out" / "from3mf.blend").u8string());
    CHECK(viaGlb.ok, "3MF to BLEND (through GLB) failed: " + viaGlb.error);
}

// The replace prompt must name the side files a conversion writes, not only the main file.
static void testExistingSideFilesAreReported() {
    // Destroying a controller asks running conversions to stop: undo that for the later tests.
    struct ResetCancel { ~ResetCancel() { pv::MeshConverter::setCancelRequested(false); } } resetCancel;
    const fs::path dir = fs::u8path(tmp("sidefiles"));
    fs::remove_all(dir);
    fs::create_directories(dir / "model_textures");
    std::ofstream(dir / "model.mtl") << "x";
    std::ofstream(dir / "model.bin") << "x";

    const pv::ConverterController controller;
    const auto found = [&](const std::string& name) {
        return controller.existingOutputs(QStringLiteral("in.stl"),
                                          QString::fromStdString((dir / name).u8string()), false).join(u',');
    };
    CHECK(found("model.obj") == QStringLiteral("model.mtl,model_textures"), "OBJ side files not reported");
    CHECK(found("model.gltf") == QStringLiteral("model.bin,model_textures"), "glTF side files not reported");
    CHECK(found("model.glb").isEmpty(), "GLB writes no side files");
    CHECK(found("model.stl").isEmpty(), "STL writes no side files");
    fs::remove_all(dir);
}

// Cancel shows at once that it was heard, and still counts when the files are already written
// but the result has not reached the window yet.
static void testControllerCancel() {
    int argc = 1;
    char name[] = "pv_converter_tests";
    char* argv[] = {name, nullptr};
    QCoreApplication app(argc, argv);
    struct ResetCancel { ~ResetCancel() { pv::MeshConverter::setCancelRequested(false); } } resetCancel;
    const fs::path dir = fs::u8path(tmp("cancel"));
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "t.obj") << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";

    pv::ConverterController controller;
    QString error;
    bool finished = false;
    QObject::connect(&controller, &pv::ConverterController::finished, [&](const QString& e, const QString&) {
        error = e;
        finished = true;
    });
    const fs::path out = dir / "out.stl";
    CHECK(controller.startConvert(QString::fromStdString((dir / "t.obj").u8string()),
                                  QString::fromStdString(out.u8string())).isEmpty(), "conversion did not start");
    // No events are processed here, so the worker finishes but its result stays queued.
    std::this_thread::sleep_for(std::chrono::seconds(1));
    CHECK(fs::exists(out), "output should be written before cancelling");
    CHECK(controller.busy() && !controller.cancelling(), "should be busy and not yet cancelling");
    controller.cancel();
    CHECK(controller.cancelling(), "cancel must be visible at once");
    CHECK(controller.stage().startsWith(QStringLiteral("Cancelling")), "stage must say it is cancelling");
    QElapsedTimer timer;
    timer.start();
    while (!finished && timer.elapsed() < 10000) QCoreApplication::processEvents();
    CHECK(error == QStringLiteral("Conversion cancelled."), "late cancel was dropped: " + error.toStdString());
    CHECK(!controller.cancelling(), "cancelling must clear when the run ends");
    fs::remove_all(dir);
}

static void testUpperCaseAsciiStl() {
    const std::string p = tmp("upper.stl");
    std::ofstream(fs::u8path(p)) << "SOLID A\nFACET NORMAL 0 0 1\nOUTER LOOP\nVERTEX 0 0 0\n"
                                    "VERTEX 1 0 0\nVERTEX 0 1 0\nENDLOOP\nENDFACET\nENDSOLID A\n";
    FlatMesh m;
    std::string err;
    CHECK(readStl(p, m, err) && m.indices.size() == 3, "upper-case STL not converted: " + err);
    const pv::LoadResult loaded = pv::ModelLoader::loadFromFile(p);
    CHECK(loaded.ok, "upper-case STL not loaded: " + loaded.error);
}

static void testObjBadFaceIndexIsReported() {
    const std::string p = tmp("badindex.obj");
    std::ofstream(fs::u8path(p)) << "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\nf 1 2 9\n";
    const pv::LoadResult loaded = pv::ModelLoader::loadFromFile(p);
    CHECK(loaded.ok && loaded.model, "OBJ with one bad face should still load: " + loaded.error);
    if (!loaded.model) return;
    CHECK(loaded.model->stats.triangleCount == 1, "the bad face should be left out");
    CHECK(!loaded.model->warnings.empty(), "the bad face should be reported");
}

// Each written format must read back with the same size, place, facing direction and colour.
// The tetrahedron has a different extent on every axis, so a swapped or mirrored axis shows.
static void testExtraOutputsRoundTrip() {
    const fs::path dir = fs::u8path(tmp("extra"));
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "t.mtl") << "newmtl red\nKd 1 0 0\n";
    std::ofstream(dir / "t.obj") << "mtllib t.mtl\nv 1 2 3\nv 3 2 3\nv 1 5 3\nv 1 2 7\nusemtl red\n"
        "f 1 3 2\nf 1 2 4\nf 1 4 3\nf 2 3 4\n";
    struct Shape { float lo[3], hi[3]; double volume; };
    const auto measure = [](const std::string& path, Shape& out) {
        const pv::LoadResult loaded = pv::ModelLoader::loadFromFile(path);
        if (!loaded.ok || !loaded.model) return loaded.error.empty() ? std::string("not loaded") : loaded.error;
        const auto worlds = loaded.model->evaluateNodeWorldMatrices(-1, 0.0f);
        out = {{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}, 0.0};
        for (const auto& mesh : loaded.model->meshes) {
            const pv::Mat4 xf = mesh.nodeIndex >= 0 ? worlds[static_cast<size_t>(mesh.nodeIndex)] : pv::Mat4::identity();
            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                pv::Vec3 p[3];
                for (int k = 0; k < 3; ++k) {
                    p[k] = xf.transformPoint(mesh.vertices[mesh.indices[i + k]].position);
                    const float c[3] = {p[k].x, p[k].y, p[k].z};
                    for (int a = 0; a < 3; ++a) {
                        out.lo[a] = std::min(out.lo[a], c[a]);
                        out.hi[a] = std::max(out.hi[a], c[a]);
                    }
                }
                const pv::Vec3 n = pv::Vec3::cross(p[1], p[2]);
                out.volume += (double(p[0].x) * n.x + double(p[0].y) * n.y + double(p[0].z) * n.z) / 6.0;
            }
        }
        return std::string();
    };
    Shape want{};
    CHECK(measure((dir / "t.obj").u8string(), want).empty(), "source tetrahedron did not load");
    for (const char* ext : {"off", "ac", "nff", "ase", "dxf", "smd", "amf",
                            "x", "xgl", "zgl", "irrmesh", "irr", "md5mesh", "cob", "md2", "ms3d", "md3", "mdc", "mdl", "ifc", "pmx", "ndo", "sib", "q3s", "q3o", "lws", "lwo", "b3d", "iqm"}) {
        const std::string out = (dir / (std::string("out.") + ext)).u8string();
        const pv::ConvertResult r = pv::MeshConverter::convert((dir / "t.obj").u8string(), out);
        CHECK(r.ok, std::string("to ") + ext + ": " + r.error);
        if (!r.ok) continue;
        Shape got{};
        const std::string problem = measure(out, got);
        CHECK(problem.empty(), std::string(ext) + " does not read back: " + problem);
        if (!problem.empty()) continue;
        for (int a = 0; a < 3; ++a) {
            CHECK(std::abs(got.lo[a] - want.lo[a]) < 0.1f && std::abs(got.hi[a] - want.hi[a]) < 0.1f,
                  std::string(ext) + " axis " + std::to_string(a) + ": " + std::to_string(got.lo[a]) + ".." +
                      std::to_string(got.hi[a]));
        }
        CHECK(std::abs(got.volume - want.volume) < 0.2, std::string(ext) + " volume " + std::to_string(got.volume) +
                                                            " want " + std::to_string(want.volume));
    }
}

// Terrain formats keep a height map: only check that a sloped surface reads back with relief.
static void testTerrainOutputs() {
    const fs::path dir = fs::u8path(tmp("terrain"));
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "hill.obj") << "v 0 0 0\nv 10 0 0\nv 10 0 10\nv 0 0 10\nv 5 3 5\n"
        "f 1 5 2\nf 2 5 3\nf 3 5 4\nf 4 5 1\n";
    for (const char* ext : {"ter", "hmp"}) {
        const std::string out = (dir / (std::string("hill.") + ext)).u8string();
        const pv::ConvertResult r = pv::MeshConverter::convert((dir / "hill.obj").u8string(), out);
        CHECK(r.ok, std::string("to ") + ext + ": " + r.error);
        if (!r.ok) continue;
        const pv::LoadResult loaded = pv::ModelLoader::loadFromFile(out);
        CHECK(loaded.ok && loaded.model, std::string(ext) + " does not read back: " + loaded.error);
        if (!loaded.model) continue;
        CHECK(loaded.model->stats.triangleCount > 1000, std::string(ext) + " has too few triangles");
        float low = 1e30f, high = -1e30f;
        for (const auto& mesh : loaded.model->meshes) {
            const auto worlds = loaded.model->evaluateNodeWorldMatrices(-1, 0.0f);
            const pv::Mat4 xf = mesh.nodeIndex >= 0 ? worlds[static_cast<size_t>(mesh.nodeIndex)] : pv::Mat4::identity();
            for (const auto& v : mesh.vertices) {
                const pv::Vec3 p = xf.transformPoint(v.position);
                low = std::min(low, p.z);
                high = std::max(high, p.z);
            }
        }
        CHECK(high - low > 0.1f, std::string(ext) + " lost the relief: " + std::to_string(high - low));
    }
}

int main() {
    testTerrainOutputs();
    testExtraOutputsRoundTrip();
    testUpperCaseAsciiStl();
    testControllerCancel();
    testObjBadFaceIndexIsReported();
    testExistingSideFilesAreReported();
    testMaterialsSurviveConversion();
    testBlendExportWithInstalledBlender();
    testBlendExportCanBeCancelled();
    testStlZeroNormalsAreComputed();
    testUvConvention();
    testStlBinaryWithTrailingBytes();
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
    testFailedWriteKeepsExistingOutput();
    testNonFiniteVerticesAreRejected();
    testPlyUnknownListCountTypeIsRejected();
    if (g_failures == 0) {
        std::cout << "All converter tests passed.\n";
        return 0;
    }
    std::cerr << g_failures << " converter test(s) failed.\n";
    return 1;
}
