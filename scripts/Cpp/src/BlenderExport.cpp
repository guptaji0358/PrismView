#include "BlenderExport.h"

#include <QDeadlineTimer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QUuid>

namespace pv {
namespace {

constexpr int kBlenderTimeoutMs = 10 * 60 * 1000; // an export that runs longer is stuck

// Runs inside Blender. The input and output paths arrive as arguments, never as script text.
// Blender is run with --factory-startup, so the user's preferences and add-ons do not affect it.
const char* kExportScript =
    "import bpy, sys\n"
    "src, out = sys.argv[sys.argv.index('--') + 1:]\n"
    "ext = src.rsplit('.', 1)[-1].lower()\n"
    "to = out.rsplit('.', 1)[-1].lower()\n"
    "if ext == 'blend':\n"
    "    bpy.ops.wm.open_mainfile(filepath=src, use_scripts=False)\n"
    "else:\n"
    "    bpy.ops.wm.read_factory_settings(use_empty=True)\n"
    "    if ext == 'abc':\n"
    "        bpy.ops.wm.alembic_import(filepath=src)\n"
    "    elif ext in ('glb', 'gltf'):\n"
    "        bpy.ops.import_scene.gltf(filepath=src)\n"
    "    elif ext == 'fbx':\n"
    "        bpy.ops.import_scene.fbx(filepath=src)\n"
    "    elif ext == 'obj':\n"
    "        bpy.ops.wm.obj_import(filepath=src)\n"
    "    elif ext == 'stl':\n"
    "        bpy.ops.wm.stl_import(filepath=src)\n"
    "    elif ext == 'ply':\n"
    "        bpy.ops.wm.ply_import(filepath=src)\n"
    "    else:\n"
    "        bpy.ops.wm.usd_import(filepath=src)\n"
    "if to == 'glb':\n"
    "    bpy.ops.export_scene.gltf(filepath=out, export_format='GLB')\n"
    "elif to == 'fbx':\n"
    "    bpy.ops.export_scene.fbx(filepath=out, path_mode='COPY', embed_textures=True)\n"
    "elif to == 'abc':\n"
    "    bpy.ops.wm.alembic_export(filepath=out)\n"
    "elif to == 'blend':\n"
    "    try:\n"
    "        bpy.ops.file.pack_all()\n"
    "    except RuntimeError:\n"
    "        pass\n"
    "    bpy.ops.wm.save_as_mainfile(filepath=out, copy=True)\n"
    "else:\n"
    "    bpy.ops.wm.usd_export(filepath=out, export_animation=True)\n";

} // namespace

bool convertWithBlender(const std::string& inputPath, const std::string& blenderExe, const QString& outName,
                        const std::function<bool()>& cancelled, QString& outFile, QString& outTempDir,
                        std::string& err) {
    outTempDir = QDir::tempPath() + QStringLiteral("/pv_blend_") + QUuid::createUuid().toString(QUuid::Id128);
    if (!QDir().mkpath(outTempDir)) {
        err = "Could not create a temporary folder for the Blender export.";
        return false;
    }
    const QString scriptPath = outTempDir + QStringLiteral("/convert.py");
    QFile script(scriptPath);
    if (!script.open(QIODevice::WriteOnly | QIODevice::Text)) {
        err = "Could not write the Blender export script.";
        return false;
    }
    script.write(kExportScript);
    script.close();

    outFile = outTempDir + QStringLiteral("/out/") + outName;
    QDir().mkpath(outTempDir + QStringLiteral("/out"));
    const QStringList args = {
        QStringLiteral("--background"), QStringLiteral("--factory-startup"), QStringLiteral("--disable-autoexec"),
        QStringLiteral("--python-exit-code"), QStringLiteral("1"),
        QStringLiteral("--python"), scriptPath,
        QStringLiteral("--"), QFileInfo(QString::fromStdString(inputPath)).absoluteFilePath(), outFile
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
        const bool stop = cancelled && cancelled();
        if (stop || deadline.hasExpired()) {
            err = stop ? "Conversion cancelled." : "Blender took too long to export " + inputPath + ".";
            blender.kill();
            blender.waitForFinished(5000);
            return false;
        }
    }
    const int code = blender.exitStatus() == QProcess::NormalExit ? blender.exitCode() : -1;
    if (code != 0 || !QFileInfo::exists(outFile)) {
        err = "Blender could not export " + inputPath + " (exit code " + std::to_string(code) + ").";
        return false;
    }
    return true;
}

bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err) {
    return convertWithBlender(inputPath, blenderExe, QStringLiteral("scene.glb"), cancelled, outGlb, outTempDir, err);
}

} // namespace pv
