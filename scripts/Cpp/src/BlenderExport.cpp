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
    "if ext == 'blend':\n"
    "    bpy.ops.wm.open_mainfile(filepath=src, use_scripts=False)\n"
    "else:\n"
    "    bpy.ops.wm.read_factory_settings(use_empty=True)\n"
    "    if ext == 'abc':\n"
    "        bpy.ops.wm.alembic_import(filepath=src)\n"
    "    else:\n"
    "        bpy.ops.wm.usd_import(filepath=src)\n"
    "bpy.ops.export_scene.gltf(filepath=out, export_format='GLB')\n";

} // namespace

bool exportToGlbWithBlender(const std::string& inputPath, const std::string& blenderExe,
                            const std::function<bool()>& cancelled, QString& outGlb, QString& outTempDir,
                            std::string& err) {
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
    script.write(kExportScript);
    script.close();

    outGlb = outTempDir + QStringLiteral("/scene.glb");
    const QStringList args = {
        QStringLiteral("--background"), QStringLiteral("--factory-startup"), QStringLiteral("--disable-autoexec"),
        QStringLiteral("--python-exit-code"), QStringLiteral("1"),
        QStringLiteral("--python"), scriptPath,
        QStringLiteral("--"), QFileInfo(QString::fromStdString(inputPath)).absoluteFilePath(), outGlb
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
    if (code != 0 || !QFileInfo::exists(outGlb)) {
        err = "Blender could not export " + inputPath + " (exit code " + std::to_string(code) + ").";
        return false;
    }
    return true;
}

} // namespace pv
