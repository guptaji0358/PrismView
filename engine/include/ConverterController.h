#pragma once

#include <QObject>
#include <QString>

namespace pv {

// QML-facing wrapper around MeshConverter. Exposed as the "converter" context property.
class ConverterController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString formatsText READ formatsText CONSTANT)
    Q_PROPERTY(bool blenderAvailable READ blenderAvailable NOTIFY blenderChanged)
    Q_PROPERTY(QString blenderPath READ blenderPath NOTIFY blenderChanged)

public:
    explicit ConverterController(QObject* parent = nullptr);

    QString formatsText() const;
    bool blenderAvailable() const;
    QString blenderPath() const;

    // Converts input to output (local paths or file:// URLs). Returns "" on success or the error text.
    Q_INVOKABLE QString convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

    // Lets the user point at blender.exe when it is not found automatically.
    // Returns "" when the path is accepted, otherwise the reason it is not.
    Q_INVOKABLE QString setBlenderPath(const QString& pathOrUrl);

signals:
    void blenderChanged();

private:
    static QString toLocalPath(const QString& pathOrUrl);
};

} // namespace pv
