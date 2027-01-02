#include "ConverterController.h"
#include "ConvertBatch.h"
#include "MeshConverter.h"

#include <QDir>
#include <QFileInfo>
#include <QMetaObject>
#include <QUrl>

#include <algorithm>

namespace pv {

namespace {
// Formats written by "convert to all formats", in the order they are shown.
// The ones only Blender can write are added when Blender is installed.
std::vector<const char*> allFormatExts() {
    std::vector<const char*> exts = {"obj", "stl", "ply", "glb", "gltf", "fbx", "dae", "3ds", "3mf", "x3d",
                                     "x", "off", "ac", "amf", "ase", "b3d", "cob", "dxf", "hmp", "ifc", "iqm",
                                     "irr", "irrmesh", "lwo", "lws", "md2", "md3", "md5mesh", "mdc", "mdl", "ms3d", "ndo",
                                     "nff", "pmx", "q3o", "q3s", "sib", "smd", "ter", "xgl", "zgl"};
    if (!MeshConverter::findBlender().empty()) exts.insert(exts.end(), {"usd", "usdz", "abc", "blend"});
    return exts;
}
// Files and folders a conversion writes beside its main output and replaces without further checks.
QStringList sideOutputs(const QString& out) {
    const QFileInfo info(out);
    const QString ext = info.suffix().toLower();
    const QString base = info.path() + QLatin1Char('/') + info.completeBaseName();
    QStringList paths;
    if (ext == QLatin1String("obj")) paths << base + QStringLiteral(".mtl");
    if (ext == QLatin1String("gltf")) paths << base + QStringLiteral(".bin");
    // Formats that keep images as files of their own.
    if (ext == QLatin1String("irr")) paths << base + QStringLiteral(".irrmesh");
    if (ext == QLatin1String("lws")) paths << base + QStringLiteral(".lwo");
    // Every format but these keeps images as files of their own.
    static const QStringList untextured = {QStringLiteral("glb"), QStringLiteral("stl"), QStringLiteral("ply"),
        QStringLiteral("usd"), QStringLiteral("usda"), QStringLiteral("usdc"), QStringLiteral("usdz"),
        QStringLiteral("abc"), QStringLiteral("blend")};
    if (!untextured.contains(ext)) paths << base + QStringLiteral("_textures");
    return paths;
}
} // namespace

ConverterController::ConverterController(QObject* parent) : QObject(parent) {}

ConverterController::~ConverterController() {
    MeshConverter::setCancelRequested(true); // do not keep the app open behind a Blender export
    joinWorker();
}

void ConverterController::cancel() {
    if (!busy_.load()) return;
    cancel_.store(true);
    MeshConverter::setCancelRequested(true);
    emit progressChanged();
}

void ConverterController::joinWorker() {
    if (worker_.joinable()) worker_.join();
}

QString ConverterController::formatsText() const {
    return QString::fromStdString(MeshConverter::supportedFormatsText());
}

QString ConverterController::stage() const {
    // Progress still arrives from outputs that cannot be stopped: keep saying what is happening.
    return cancelling() ? QStringLiteral("Cancelling: waiting for files already being written") : stage_;
}

int ConverterController::stepCount() const {
    return stepCount_;
}

bool ConverterController::blenderAvailable() const {
    return !MeshConverter::findBlender().empty();
}

QString ConverterController::blenderPath() const {
    return QString::fromStdString(MeshConverter::findBlender());
}

QString ConverterController::setBlenderPath(const QString& pathOrUrl) {
    const QString path = toLocalPath(pathOrUrl);
    if (path.isEmpty()) {
        MeshConverter::setBlenderOverride(std::string());
        emit blenderChanged();
        return QString();
    }
    if (!QFileInfo(path).isFile()) {
        return QStringLiteral("That file does not exist.");
    }
    MeshConverter::setBlenderOverride(path.toStdString());
    emit blenderChanged();
    return QString();
}

QString ConverterController::toLocalPath(const QString& pathOrUrl) {
    if (pathOrUrl.startsWith(QStringLiteral("file:"))) {
        return QUrl(pathOrUrl).toLocalFile();
    }
    return pathOrUrl;
}

QString ConverterController::validate(const QString& in, const QString& out) const {
    if (in.isEmpty()) {
        return QStringLiteral("Choose an input file first.");
    }
    if (out.isEmpty()) {
        return QStringLiteral("Choose where to save the converted file.");
    }
    // Windows paths ignore case, so "Model.obj" and "model.obj" are one file.
    if (QFileInfo(in).absoluteFilePath().compare(QFileInfo(out).absoluteFilePath(), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Input and output must be different files.");
    }
    return QString();
}

QString ConverterController::convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl) {
    const QString in = toLocalPath(inputPathOrUrl);
    const QString out = toLocalPath(outputPathOrUrl);
    const QString problem = validate(in, out);
    if (!problem.isEmpty()) return problem;

    const ConvertResult r = MeshConverter::convert(in.toStdString(), out.toStdString());
    if (!r.ok) {
        return QString::fromStdString(r.error.empty() ? std::string("Conversion failed.") : r.error);
    }
    return QString();
}

QString ConverterController::startConvert(const QString& inputPathOrUrl, const QString& outputPathOrUrl) {
    const QString in = toLocalPath(inputPathOrUrl);
    const QString out = toLocalPath(outputPathOrUrl);
    const QString problem = validate(in, out);
    if (!problem.isEmpty()) return problem;
    return launch(in, {out.toStdString()}, out);
}

QString ConverterController::startConvertAll(const QString& inputPathOrUrl, const QString& parentDirOrUrl) {
    const QString in = toLocalPath(inputPathOrUrl);
    if (in.isEmpty()) return QStringLiteral("Choose an input file first.");
    if (!MeshConverter::isReadableExtension(in.toStdString())) {
        return QStringLiteral("Unsupported input format. ") + QString::fromStdString(MeshConverter::supportedFormatsText());
    }

    // Every format goes into "<name>-models/" in the chosen parent folder (default: next to the input),
    // e.g. model.glb -> model-models/model.obj.
    const QFileInfo info(in);
    const QString folder = allFormatsFolder(in, parentDirOrUrl);
    if (!QDir().mkpath(folder)) {
        return QStringLiteral("Could not create the folder ") + folder + QStringLiteral(".");
    }

    std::vector<std::string> outs;
    for (const char* ext : allFormatExts()) {
        const QString out = folder + QLatin1Char('/') + info.completeBaseName() + QLatin1Char('.') + QLatin1String(ext);
        const QString problem = validate(in, out);
        if (!problem.isEmpty()) return problem;
        outs.push_back(out.toStdString());
    }
    return launch(in, outs, folder);
}

QString ConverterController::allFormatsFolder(const QString& in, const QString& parentDirOrUrl) {
    const QFileInfo info(in);
    const QString parent = parentDirOrUrl.isEmpty() ? info.absolutePath() : toLocalPath(parentDirOrUrl);
    return parent + QLatin1Char('/') + info.completeBaseName() + QStringLiteral("-models");
}

QStringList ConverterController::existingOutputs(const QString& inputPathOrUrl, const QString& outputOrDir,
                                                 bool allFormats) const {
    const QString in = toLocalPath(inputPathOrUrl);
    QStringList outs;
    if (allFormats) {
        const QString base = allFormatsFolder(in, outputOrDir) + QLatin1Char('/') + QFileInfo(in).completeBaseName();
        for (const char* ext : allFormatExts()) outs << base + QLatin1Char('.') + QLatin1String(ext);
    } else {
        outs << toLocalPath(outputOrDir);
    }
    QStringList existing;
    for (const QString& out : outs) {
        for (const QString& path : QStringList{out} + sideOutputs(out)) {
            if (QFileInfo::exists(path)) existing << QFileInfo(path).fileName();
        }
    }
    return existing;
}

QString ConverterController::launch(const QString& in, const std::vector<std::string>& outs, const QString& result) {
    if (busy_.load()) return QStringLiteral("A conversion is already running.");

    // The previous worker has already finished (busy_ is false), so joining cannot block for long.
    joinWorker();
    cancel_.store(false);
    MeshConverter::setCancelRequested(false);
    busy_.store(true);
    step_ = 0;
    stepCount_ = static_cast<int>(outs.size()) * MeshConverter::kProgressSteps;
    stage_ = QStringLiteral("Starting");
    emit progressChanged();

    const std::string inPath = in.toStdString();
    const QString resultPath = result;
    worker_ = std::thread([this, inPath, outs, resultPath]() {
        const bool multi = outs.size() > 1;
        const auto progress = [this](int done, const std::string& label) {
            const QString stage = QString::fromStdString(label);
            QMetaObject::invokeMethod(this, [this, done, stage]() {
                step_ = std::max(step_, done); // reports from several threads may arrive out of order
                stage_ = stage;
                emit progressChanged();
            }, Qt::QueuedConnection);
        };
        const std::vector<ConvertResult> results = convertBatch(inPath, outs, cancel_, progress);

        QString error;
        QStringList failed;
        for (size_t i = 0; i < outs.size(); ++i) {
            if (results[i].ok) continue;
            const QString reason = QString::fromStdString(
                results[i].error.empty() ? std::string("Conversion failed.") : results[i].error);
            if (!multi) {
                error = reason;
                break;
            }
            failed << QFileInfo(QString::fromStdString(outs[i])).suffix().toUpper() + QStringLiteral(": ") + reason;
        }
        if (error.isEmpty() && !failed.isEmpty()) {
            error = QStringLiteral("%1 of %2 formats were not written. ").arg(failed.size()).arg(outs.size()) +
                    failed.first();
        }
        QMetaObject::invokeMethod(this, [this, error, resultPath]() {
            // Checked on the GUI thread, so that a Cancel pressed while this call was queued still counts.
            const QString outcome = cancel_.load() ? QStringLiteral("Conversion cancelled.") : error;
            busy_.store(false);
            step_ = 0;
            stepCount_ = MeshConverter::kProgressSteps;
            stage_.clear();
            emit progressChanged();
            emit finished(outcome, resultPath);
        }, Qt::QueuedConnection);
    });
    return QString();
}

} // namespace pv
