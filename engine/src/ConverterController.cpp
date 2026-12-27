#include "ConverterController.h"
#include "MeshConverter.h"

#include <QFileInfo>
#include <QMetaObject>
#include <QUrl>

namespace pv {

ConverterController::ConverterController(QObject* parent) : QObject(parent) {}

ConverterController::~ConverterController() {
    joinWorker();
}

void ConverterController::joinWorker() {
    if (worker_.joinable()) worker_.join();
}

QString ConverterController::formatsText() const {
    return QString::fromStdString(MeshConverter::supportedFormatsText());
}

int ConverterController::stepCount() const {
    return MeshConverter::kProgressSteps;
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
    if (QFileInfo(in).absoluteFilePath() == QFileInfo(out).absoluteFilePath()) {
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
    if (busy_.load()) return QStringLiteral("A conversion is already running.");
    const QString in = toLocalPath(inputPathOrUrl);
    const QString out = toLocalPath(outputPathOrUrl);
    const QString problem = validate(in, out);
    if (!problem.isEmpty()) return problem;

    // The previous worker has already finished (busy_ is false), so joining cannot block for long.
    joinWorker();
    busy_.store(true);
    step_ = 0;
    stage_ = QStringLiteral("Starting");
    emit progressChanged();

    const std::string inPath = in.toStdString();
    const std::string outPath = out.toStdString();
    worker_ = std::thread([this, inPath, outPath]() {
        const auto progress = [this](int step, int, const std::string& label) {
            const QString text = QString::fromStdString(label);
            QMetaObject::invokeMethod(this, [this, step, text]() {
                step_ = step;
                stage_ = text;
                emit progressChanged();
            }, Qt::QueuedConnection);
        };
        const ConvertResult r = MeshConverter::convert(inPath, outPath, progress);
        const QString error = r.ok ? QString()
            : QString::fromStdString(r.error.empty() ? std::string("Conversion failed.") : r.error);
        const QString outputPath = QString::fromStdString(outPath);
        QMetaObject::invokeMethod(this, [this, error, outputPath]() {
            busy_.store(false);
            step_ = 0;
            stage_.clear();
            emit progressChanged();
            emit finished(error, outputPath);
        }, Qt::QueuedConnection);
    });
    return QString();
}

} // namespace pv
