#pragma once

#include <QObject>
#include <QString>

namespace pv {

// QML-facing wrapper around MeshConverter. Exposed as the "converter" context property.
class ConverterController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString formatsText READ formatsText CONSTANT)

public:
    explicit ConverterController(QObject* parent = nullptr);

    QString formatsText() const;

    // Converts input to output (local paths or file:// URLs). Returns "" on success or the error text.
    Q_INVOKABLE QString convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

private:
    static QString toLocalPath(const QString& pathOrUrl);
};

} // namespace pv
