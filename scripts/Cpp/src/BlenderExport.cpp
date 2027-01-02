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
    "import bpy, os, sys, traceback\n"
    "src, *outs = sys.argv[sys.argv.index('--') + 1:]\n"
    "ext = src.rsplit('.', 1)[-1].lower()\n"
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
    "def save(out):\n"
    "    to = out.rsplit('.', 1)[-1].lower()\n"
    "    if to == 'glb':\n"
    "        bpy.ops.export_scene.gltf(filepath=out, export_format='GLB')\n"
    "    elif to == 'fbx':\n"
    "        bpy.ops.export_scene.fbx(filepath=out, path_mode='COPY', embed_textures=True)\n"
    "    elif to == 'abc':\n"
    "        bpy.ops.wm.alembic_export(filepath=out)\n"
    "    elif to == 'blend':\n"
    "        try:\n"
    "            bpy.ops.file.pack_all()\n"
    "        except RuntimeError:\n"
    "            pass\n"
    "        bpy.ops.wm.save_as_mainfile(filepath=out, copy=True)\n"
    "    else:\n"
    "        bpy.ops.wm.usd_export(filepath=out, export_animation=True)\n"
    // .blend goes last: packing changes the open scene. One failed format does not stop the rest.
    "failed = False\n"
    "for out in sorted(outs, key=lambda o: o.lower().endswith('.blend')):\n"
    "    try:\n"
    "        save(out)\n"
    "    except Exception:\n"
    "        traceback.print_exc()\n"
    "        if os.path.exists(out):\n"
    "            os.remove(out)\n"
    "        failed = True\n"
    "sys.exit(1 if failed else 0)\n";

} // namespace

bool convertWithBlender(const std::string& inputPath, const std::string& blenderExe, const QStringList& outNames,
                        const std::function<bool()>& cancelled, QStringList& outFiles, QString& outTempDir,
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

    QStringList args = {
        QStringLiteral("--background"), QStringLiteral("--factory-startup"), QStringLiteral("--disable-autoexec"),
        QStringLiteral("--python-exit-code"), QStringLiteral("1"),
        QStringLiteral("--python"), scriptPath,
        QStringLiteral("--"), QFileInfo(QString::fromStdString(inputPath)).absoluteFilePath()
    };
    // A folder for each output: formats write side files with the same names.
    outFiles.clear();
    for (int i = 0; i < outNames.size(); ++i) {
        const QString folder = outTempDir + QStringLiteral("/out") + QString::number(i);
        QDir().mkpath(folder);
        outFiles << folder + QLatin1Char('/') + outNames[i];
        args << outFiles.back();
    }
    QProcess blender;
    blender.setProcessChannelMode(QProcess::ForwardedChannels);
    blender.start(QString::fromStdString(blenderExe), args);
    if (!blender.waitForStarted()) {
        err = "Could not start Blender: " + blenderExe;
        return false;
    }
    const QDeadlineTimer deadline(qint64(kBlenderTimeoutMs) * outNames.size());
    while (!blender.waitForFinished(200) && blender.state() != QProcess::NotRunning) {
        const bool stop = cancelled && cancelled();
        if (stop || deadline.hasExpired()) {
            err = stop ? "Conversion cancelled." : "Blender took too long to export " + inputPath + ".";
            blender.kill();
            blender.waitForFinished(5000);
            outFiles.clear(); // what Blender left may be half written
            return false;
        }
    }
    const int code = blender.exitStatus() == QProcess::NormalExit ? blender.exitCode() : -1;
    if (blender.exitStatus() != QProcess::NormalExit) outFiles.clear();
    bool complete = true;
    for (const QString& file : outFiles) complete = complete && QFileInfo::exists(file);
    if (code != 0 || !complete) {
        err = "Blender could not export " + inputPath + " (exit code " + std::to_string(code) + ").";
        return false;
    }
    return true;
}

bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err) {
    QStringList files;
    const bool ok = convertWithBlender(inputPath, blenderExe, {QStringLiteral("scene.glb")}, cancelled, files,
                                       outTempDir, err);
    if (!files.isEmpty()) outGlb = files.front();
    return ok;
}

} // namespace pv
