#include "MeshConverter.h"
#include "MeshConverterInternal.h"
#include "ModelLoader.h"

#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <vector>

namespace fs = std::filesystem;

namespace pv {

using namespace convert_detail;

namespace {

std::string g_blenderOverride;
std::atomic<bool> g_cancel{false};
constexpr int kBlenderTimeoutMs = 10 * 60 * 1000; // a .blend export that runs longer is stuck

// Runs inside Blender to export the scene to GLB. Blender is run headless with
// --factory-startup, so the user's own preferences and add-ons do not affect it.
const char* kBlendExportScript =
    "import bpy, sys\n"
    "out = sys.argv[sys.argv.index('--') + 1]\n"
    "bpy.ops.export_scene.gltf(filepath=out, export_format='GLB')\n";

// Blender Foundation installs to Program Files\Blender Foundation\Blender X.Y\blender.exe.
std::string findInDefaultBlenderFolders() {
    const char* roots[] = {"C:/Program Files/Blender Foundation", "C:/Program Files (x86)/Blender Foundation"};
    for (const char* root : roots) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) continue;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            const fs::path exe = entry.path() / "blender.exe";
            if (fs::is_regular_file(exe, ec)) return exe.u8string();
        }
    }
    return {};
}

std::string lowerExtension(const std::string& path) {
    std::string ext = fs::u8path(path).extension().u8string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext;
}

// Flattens every mesh of a loaded scene into one world-space triangle mesh (rest pose).
bool flattenScene(const SceneModel& model, FlatMesh& out, std::string& err) {
    const std::vector<Mat4> worlds = model.evaluateNodeWorldMatrices(-1, 0.0f);
    for (const MeshData& mesh : model.meshes) {
        const Mat4 xf = (mesh.nodeIndex >= 0 && static_cast<size_t>(mesh.nodeIndex) < worlds.size())
            ? worlds[static_cast<size_t>(mesh.nodeIndex)]
            : Mat4::identity();
        const uint32_t base = static_cast<uint32_t>(out.positions.size());
        for (const Vertex& v : mesh.vertices) {
            out.positions.push_back(xf.transformPoint(v.position));
            out.normals.push_back(xf.transformDirection(v.normal).normalized());
            out.uvs.push_back(v.uv);
        }
        for (uint32_t idx : mesh.indices) {
            if (idx >= mesh.vertices.size()) {
                err = "Mesh '" + mesh.name + "' has an index out of range";
                return false;
            }
            out.indices.push_back(base + idx);
        }
    }
    out.hasNormals = !out.normals.empty();
    out.hasUVs = !out.uvs.empty();
    return true;
}

} // namespace

bool MeshConverter::isReadableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return ext == ".obj" || ext == ".stl" || ext == ".ply" || ext == ".gltf" || ext == ".glb" || ext == ".fbx" ||
           ext == ".blend";
}

bool MeshConverter::isWritableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return ext == ".obj" || ext == ".stl" || ext == ".ply" || ext == ".glb";
}

bool MeshConverter::isBlendExtension(const std::string& path) {
    return lowerExtension(path) == ".blend";
}

std::string MeshConverter::supportedFormatsText() {
    return "Read: OBJ, STL, PLY, glTF, GLB, FBX (and BLEND with Blender installed). Write: OBJ, STL, PLY, GLB.";
}

void MeshConverter::setBlenderOverride(const std::string& exePath) {
    g_blenderOverride = exePath;
}

std::string MeshConverter::blenderOverride() {
    return g_blenderOverride;
}

void MeshConverter::setCancelRequested(bool cancel) {
    g_cancel.store(cancel);
}

std::string MeshConverter::findBlender() {
    if (!g_blenderOverride.empty() && QFileInfo::exists(QString::fromStdString(g_blenderOverride))) {
        return g_blenderOverride;
    }
    // qEnvironmentVariable reads the wide-character value, so non-ASCII paths survive.
    const QString env = qEnvironmentVariable("PV_BLENDER_PATH");
    if (!env.isEmpty() && QFileInfo::exists(env)) return env.toStdString();
    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("blender"));
    if (!onPath.isEmpty()) return onPath.toStdString();
    return findInDefaultBlenderFolders();
}

// Exports a .blend to a temporary GLB with headless Blender, then returns the GLB path.
// Caller removes the returned folder.
static bool exportBlendToGlb(const std::string& blendPath, const std::string& blenderExe,
                             QString& outGlb, QString& outTempDir, std::string& err) {
    outTempDir = QDir::tempPath() + QStringLiteral("/pv_blend_") + QUuid::createUuid().toString(QUuid::Id128);
    if (!QDir().mkpath(outTempDir)) {
        err = "Could not create a temporary folder for the Blender export.";
        return false;
    }
    const QString scriptPath = outTempDir + QStringLiteral("/export_glb.py");
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Text)) {
        err = "Could not write the Blender export script.";
        return false;
    }
    script.write(kBlendExportScript);
    script.close();

    outGlb = outTempDir + QStringLiteral("/scene.glb");
    const QStringList args = {
        QStringLiteral("--background"), QStringLiteral("--factory-startup"), QStringLiteral("--disable-autoexec"),
        QString::fromStdString(blendPath),
        QStringLiteral("--python"), scriptPath,
        QStringLiteral("--"), outGlb
    };
    QProcess blender;
    blender.setProcessChannelMode(QProcess::ForwardedChannels);
    blender.start(QString::fromStdString(blenderExe), args);
    if (!blender.waitForStarted()) {
        err = "Could not start Blender: " + blenderExe;
        return false;
    }
    const QDeadlineTimer deadline(kBlenderTimeoutMs);
    while (!blender.waitForFinished(200) && blender.state() != QProcess::NotRunning) {
        if (g_cancel.load() || deadline.hasExpired()) {
            err = g_cancel.load() ? "Conversion cancelled." : "Blender took too long to export " + blendPath + ".";
            blender.kill();
            blender.waitForFinished(5000);
            return false;
        }
    }
    const int code = blender.exitStatus() == QProcess::NormalExit ? blender.exitCode() : -1;
    if (code != 0 || !QFileInfo::exists(outGlb)) {
        err = "Blender could not export " + blendPath + " (exit code " + std::to_string(code) + ").";
        return false;
    }
    return true;
}

static ConvertResult convertUnguarded(const std::string& inputPath, const std::string& outputPath,
                                      const MeshConverter::ProgressFn& progress);

ConvertResult MeshConverter::convert(const std::string& inputPath, const std::string& outputPath,
                                     const ProgressFn& progress) {
    // Runs on the converter's worker thread: an escaped exception would end the process.
    try {
        return convertUnguarded(inputPath, outputPath, progress);
    } catch (const std::exception& e) {
        ConvertResult failed;
        failed.error = "Could not convert " + inputPath + ": " + e.what();
        return failed;
    }
}

static ConvertResult convertUnguarded(const std::string& inputPath, const std::string& outputPath,
                                      const MeshConverter::ProgressFn& progress) {
    ConvertResult result;
    auto report = [&](int step, const std::string& label) {
        if (progress) progress(step, MeshConverter::kProgressSteps, label);
    };
    if (!MeshConverter::isReadableExtension(inputPath)) {
        result.error = "Unsupported input format: " + inputPath + ". " + MeshConverter::supportedFormatsText();
        return result;
    }
    if (!MeshConverter::isWritableExtension(outputPath)) {
        result.error = "Unsupported output format: " + outputPath + ". " + MeshConverter::supportedFormatsText();
        return result;
    }

    FlatMesh mesh;
    const std::string inExt = lowerExtension(inputPath);
    const std::string outExt = lowerExtension(outputPath);
    report(1, inExt == ".blend" ? "Exporting " + fs::u8path(inputPath).filename().u8string() + " with Blender"
                                : "Reading " + fs::u8path(inputPath).filename().u8string());
    if (inExt == ".obj") {
        if (!readObj(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".stl") {
        if (!readStl(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".ply") {
        if (!readPly(inputPath, mesh, result.error)) return result;
    } else {
        std::string loadPath = inputPath;
        QString tempDir;
        if (inExt == ".blend") {
            // Optional path: needs an installed Blender. The caller checks MeshConverter::findBlender() first.
            const std::string blender = MeshConverter::findBlender();
            if (blender.empty()) {
                result.error = "Blender not found. Install Blender or choose blender.exe to convert .blend files.";
                result.blenderMissing = true;
                return result;
            }
            QString glb;
            if (!exportBlendToGlb(inputPath, blender, glb, tempDir, result.error)) {
                QDir(tempDir).removeRecursively();
                return result;
            }
            if (outExt == ".glb") {
                // Blender's own GLB keeps materials, textures, animations and all objects.
                // Flattening to geometry would drop them, so copy the file as-is.
                // Copy beside the target first, so a failed copy leaves an existing file alone.
                const fs::path target = fs::u8path(outputPath);
                fs::path partial = target;
                partial += ".part";
                std::error_code ec;
                fs::copy_file(fs::u8path(glb.toStdString()), partial, fs::copy_options::overwrite_existing, ec);
                if (!ec) fs::rename(partial, target, ec);
                const bool copied = !ec;
                if (!copied) fs::remove(partial, ec);
                QDir(tempDir).removeRecursively();
                if (!copied) {
                    result.error = "Could not write " + outputPath;
                    return result;
                }
                report(3, "Writing glb file");
                result.ok = true;
                return result;
            }
            loadPath = glb.toStdString();
        }
        LoadResult loaded = ModelLoader::loadFromFile(loadPath);
        if (!loaded.ok || !loaded.model) {
            result.error = loaded.error.empty() ? "Failed to load " + inputPath : loaded.error;
        } else if (!flattenScene(*loaded.model, mesh, result.error)) {
            result.error = result.error.empty() ? "Failed to read " + inputPath : result.error;
        }
        if (!tempDir.isEmpty()) QDir(tempDir).removeRecursively();
        if (!result.error.empty()) return result;
    }

    report(2, "Preparing mesh");
    if (mesh.indices.empty() || mesh.indices.size() % 3 != 0) {
        result.error = "Input has no triangles: " + inputPath;
        return result;
    }

    // The writers index positions directly, so a bad face index in the input must stop here.
    for (const uint32_t index : mesh.indices) {
        if (index >= mesh.positions.size()) {
            result.error = "Input has a face that refers to a missing vertex: " + inputPath;
            return result;
        }
    }

    for (const Vec3& p : mesh.positions) {
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {
            result.error = "Input has a vertex that is not a finite number: " + inputPath;
            return result;
        }
    }

    // STL files often store "0 0 0" normals, and OBJ faces may omit them: use the face normal.
    if (mesh.hasNormals) {
        std::vector<bool> missing(mesh.normals.size(), false);
        for (size_t i = 0; i < mesh.normals.size(); ++i) {
            missing[i] = mesh.normals[i].lengthSquared() < 1e-10f;
        }
        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const uint32_t a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
            const Vec3 n = Vec3::cross(mesh.positions[b] - mesh.positions[a], mesh.positions[c] - mesh.positions[a]);
            for (const uint32_t k : {a, b, c}) {
                if (missing[k]) mesh.normals[k] += n;
            }
        }
        for (size_t i = 0; i < mesh.normals.size(); ++i) {
            if (!missing[i]) continue;
            Vec3& n = mesh.normals[i];
            n = n.lengthSquared() > 0.0f ? n.normalized() : Vec3{0.0f, 1.0f, 0.0f};
        }
    }

    report(3, "Writing " + outExt.substr(1) + " file");
    // Write beside the target and rename, so a failed write leaves an existing file alone.
    const std::string partial = outputPath + ".part";
    bool wrote = false;
    if (outExt == ".obj") wrote = writeObj(partial, mesh, result.error);
    else if (outExt == ".stl") wrote = writeStl(partial, mesh, result.error);
    else if (outExt == ".ply") wrote = writePly(partial, mesh, result.error);
    else if (outExt == ".glb") wrote = writeGlb(partial, mesh, result.error);
    std::error_code ec;
    if (wrote) fs::rename(fs::u8path(partial), fs::u8path(outputPath), ec);
    if (!wrote || ec) {
        std::error_code ignored;
        if (fs::is_regular_file(fs::u8path(partial), ignored)) fs::remove(fs::u8path(partial), ignored);
        result.error = "Could not write " + outputPath;
        return result;
    }

    result.ok = true;
    result.vertexCount = mesh.positions.size();
    result.triangleCount = mesh.indices.size() / 3;
    return result;
}

} // namespace pv
