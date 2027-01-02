#include "MeshConverter.h"
#include "BlenderExport.h"
#include "ModelFormats.h"
#include "MeshConverterInternal.h"
#include "ModelLoader.h"
#include "SceneConvert.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QVersionNumber>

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

// Blender Foundation installs to Program Files\Blender Foundation\Blender X.Y\blender.exe.
std::string findInDefaultBlenderFolders() {
    const char* roots[] = {"C:/Program Files/Blender Foundation", "C:/Program Files (x86)/Blender Foundation"};
    // Several versions can sit side by side: take the newest, not the first listed.
    QString best;
    QVersionNumber bestVersion;
    for (const char* root : roots) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) continue;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            const fs::path exe = entry.path() / "blender.exe";
            if (!fs::is_regular_file(exe, ec)) continue;
            // The folder is named "Blender X.Y".
            const QString folder = QString::fromStdString(entry.path().filename().u8string());
            const QVersionNumber version = QVersionNumber::fromString(folder.section(QLatin1Char(' '), -1));
            if (best.isEmpty() || version > bestVersion) {
                best = QString::fromStdString(exe.u8string());
                bestVersion = version;
            }
        }
    }
    return best.toStdString();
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

// Outputs that only Blender can write.
bool needsBlenderToWrite(const std::string& ext) {
    return ext == ".usd" || ext == ".usda" || ext == ".usdc" || ext == ".usdz" || ext == ".abc" || ext == ".blend";
}

bool blenderCanRead(const std::string& ext) {
    return ext == ".glb" || ext == ".gltf" || ext == ".fbx" || ext == ".obj" || ext == ".stl" || ext == ".ply" ||
           (!ext.empty() && formats::isBlenderInput(ext.substr(1)));
}

// Copies one Blender result and its side files to the target.
bool publishBlenderFile(const QString& outFile, const std::string& outputPath, std::string& err) {
    const fs::path target = fs::u8path(outputPath);
    // Copy beside the target first, so a failed copy leaves an existing file alone.
    fs::path staging = target;
    staging += ".parts";
    std::error_code ec;
    fs::remove_all(staging, ec);
    fs::copy(fs::u8path(QFileInfo(outFile).absolutePath().toStdString()), staging, fs::copy_options::recursive, ec);
    bool ok = !ec;
    if (ok) ok = publishStaged(staging, target, err);
    else err = "Could not write " + outputPath;
    fs::remove_all(staging, ec);
    return ok;
}

// Writes the outputs with one Blender run, which keeps materials, textures, animation and all objects.
std::vector<ConvertResult> writeWithBlender(const std::string& inputPath, const std::vector<std::string>& outputs,
                                            const std::string& blender) {
    std::vector<ConvertResult> results(outputs.size());
    const auto cancelled = [] { return g_cancel.load(); };
    std::string source = inputPath;
    std::string err;
    // Blender cannot open the other formats: hand them over as GLB.
    QTemporaryDir intermediate;
    if (!blenderCanRead(lowerExtension(inputPath))) {
        source = (intermediate.path() + QStringLiteral("/scene.glb")).toStdString();
        size_t vertices = 0, triangles = 0;
        if (!intermediate.isValid()) err = "Could not create a temporary folder.";
        else convertScene(inputPath, source, vertices, triangles, err);
        if (!err.empty()) {
            for (ConvertResult& r : results) r.error = err;
            return results;
        }
    }

    QStringList names, files;
    for (const std::string& output : outputs) {
        names << QString::fromStdString(fs::u8path(output).filename().u8string());
    }
    QString tempDir;
    convertWithBlender(source, blender, names, cancelled, files, tempDir, err);
    for (size_t i = 0; i < outputs.size(); ++i) {
        ConvertResult& r = results[i];
        const int at = static_cast<int>(i);
        if (at < files.size() && QFileInfo::exists(files[at])) {
            r.ok = publishBlenderFile(files[at], outputs[i], r.error);
        } else {
            r.error = err.empty() ? "Blender could not export " + outputs[i] : err;
        }
    }
    if (!tempDir.isEmpty()) QDir(tempDir).removeRecursively();
    return results;
}

} // namespace

bool MeshConverter::writesWithBlender(const std::string& inputPath, const std::string& outputPath) {
    const std::string ext = lowerExtension(outputPath);
    return needsBlenderToWrite(ext) || ext == ".fbx" || (isBlendExtension(inputPath) && ext == ".glb");
}

std::vector<ConvertResult> MeshConverter::convertTogetherWithBlender(const std::string& inputPath,
                                                                     const std::vector<std::string>& outputs) {
    try {
        return writeWithBlender(inputPath, outputs, findBlender());
    } catch (const std::exception& e) {
        ConvertResult failed;
        failed.error = "Could not convert " + inputPath + ": " + e.what();
        return std::vector<ConvertResult>(outputs.size(), failed);
    }
}

bool MeshConverter::isReadableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    if (ext.empty()) return false;
    const std::string bare = ext.substr(1);
    return formats::contains(formats::kNative, bare) || formats::contains(formats::kAssimp, bare) ||
           formats::contains(formats::kBlender, bare);
}

bool MeshConverter::isWritableExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return ext == ".stl" || ext == ".ply" || isSceneOutput(ext) || needsBlenderToWrite(ext);
}

bool MeshConverter::isBlendExtension(const std::string& path) {
    const std::string ext = lowerExtension(path);
    return !ext.empty() && formats::isBlenderInput(ext.substr(1));
}

std::string MeshConverter::supportedFormatsText() {
    return "Read: OBJ, STL, PLY, glTF, GLB, FBX, DAE, 3DS, 3MF and more (BLEND, USD and Alembic need Blender). "
           "Write: every format that can be read; USD, Alembic and BLEND need Blender. "
           "Older formats keep shape, colour and texture only; HMP and TER keep a height map.";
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
    const bool viaBlender = MeshConverter::isBlendExtension(inputPath);
    const std::string inName = fs::u8path(inputPath).filename().u8string();

    // Blender writes its own formats, FBX when it is installed, and GLB from its own inputs.
    const bool wantsBlender = MeshConverter::writesWithBlender(inputPath, outputPath);
    const std::string blender = (viaBlender || wantsBlender) ? MeshConverter::findBlender() : std::string();
    if (blender.empty() && (viaBlender || needsBlenderToWrite(outExt))) {
        result.error = "Blender not found. Install Blender or choose blender.exe to convert " +
                       (viaBlender ? inExt : outExt) + " files.";
        result.blenderMissing = true;
        return result;
    }
    if (wantsBlender && !blender.empty()) {
        report(1, "Converting " + inName + " with Blender");
        result = writeWithBlender(inputPath, {outputPath}, blender).front();
        if (result.ok) report(3, "Writing " + outExt.substr(1) + " file");
        return result;
    }

    report(1, viaBlender ? "Exporting " + inName + " with Blender" : "Reading " + inName);

    // Formats with materials: STL and PLY keep the geometry-only path below.
    if (isSceneOutput(outExt)) {
        std::string source = inputPath;
        QString glbDir;
        bool ok = true;
        if (viaBlender) {
            QString glb;
            ok = exportToGlbWithBlender(inputPath, blender, [] { return g_cancel.load(); }, glb, glbDir, result.error);
            source = glb.toStdString();
        }
        if (ok) {
            report(2, "Writing " + outExt.substr(1) + " file");
            ok = convertScene(source, outputPath, result.vertexCount, result.triangleCount, result.error);
        }
        if (!glbDir.isEmpty()) QDir(glbDir).removeRecursively();
        result.ok = ok;
        if (ok) report(3, "Saved " + outExt.substr(1) + " file");
        return result;
    }

    if (inExt == ".obj") {
        if (!readObj(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".stl") {
        if (!readStl(inputPath, mesh, result.error)) return result;
    } else if (inExt == ".ply") {
        if (!readPly(inputPath, mesh, result.error)) return result;
    } else {
        std::string loadPath = inputPath;
        QString tempDir;
        if (viaBlender) {
            QString glb;
            if (!exportToGlbWithBlender(inputPath, blender, [] { return g_cancel.load(); }, glb, tempDir, result.error)) {
                QDir(tempDir).removeRecursively();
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
    if (outExt == ".stl") wrote = writeStl(partial, mesh, result.error);
    else if (outExt == ".ply") wrote = writePly(partial, mesh, result.error);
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
