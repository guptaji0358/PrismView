#include "ConverterController.h"
#include "MeshConverter.h"

#include <QFileInfo>
#include <QUrl>

namespace pv {

ConverterController::ConverterController(QObject* parent) : QObject(parent) {}

QString ConverterController::formatsText() const {
    return QString::fromStdString(MeshConverter::supportedFormatsText());
}

QString ConverterController::toLocalPath(const QString& pathOrUrl) {
    if (pathOrUrl.startsWith(QStringLiteral("file:"))) {
        return QUrl(pathOrUrl).toLocalFile();
    }
    return pathOrUrl;
}

QString ConverterController::convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl) {
    const QString in = toLocalPath(inputPathOrUrl);
    const QString out = toLocalPath(outputPathOrUrl);
    if (in.isEmpty()) {
        return QStringLiteral("Choose an input file first.");
    }
    if (out.isEmpty()) {
        return QStringLiteral("Choose where to save the converted file.");
    }
    if (QFileInfo(in).absoluteFilePath() == QFileInfo(out).absoluteFilePath()) {
        return QStringLiteral("Input and output must be different files.");
    }

    const ConvertResult r = MeshConverter::convert(in.toStdString(), out.toStdString());
    if (!r.ok) {
        return QString::fromStdString(r.error.empty() ? std::string("Conversion failed.") : r.error);
    }
    return QString();
}

} // namespace pv
