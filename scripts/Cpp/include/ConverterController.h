#pragma once

#include "ModelFormatFilters.h"

#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

namespace pv {

// QML-facing wrapper around MeshConverter. Exposed as the "converter" context property.
// Conversion runs on a worker thread so the window keeps responding; progress and the
// final result arrive as queued signals on the GUI thread.
class ConverterController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString formatsText READ formatsText CONSTANT)
    Q_PROPERTY(QStringList openNameFilters READ openNameFilters CONSTANT)
    Q_PROPERTY(QStringList readableExts READ readableExts CONSTANT)
    Q_PROPERTY(QStringList blenderExts READ blenderExts CONSTANT)
    Q_PROPERTY(bool blenderAvailable READ blenderAvailable NOTIFY blenderChanged)
    Q_PROPERTY(QString blenderPath READ blenderPath NOTIFY blenderChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY progressChanged)
    Q_PROPERTY(bool cancelling READ cancelling NOTIFY progressChanged)
    Q_PROPERTY(int step READ step NOTIFY progressChanged)
    Q_PROPERTY(int stepCount READ stepCount NOTIFY progressChanged)
    Q_PROPERTY(QString stage READ stage NOTIFY progressChanged)

public:
    explicit ConverterController(QObject* parent = nullptr);
    ~ConverterController() override;

    QString formatsText() const;
    QStringList openNameFilters() const { return formats::nameFilters(); }
    QStringList readableExts() const {
        QStringList out = formats::wildcards();
        for (QString& ext : out) ext.remove(0, 2); // "*.obj" -> "obj"
        return out;
    }
    QStringList blenderExts() const {
        QStringList out;
        for (const char* ext : formats::kBlender) out << QLatin1String(ext);
        return out;
    }
    bool blenderAvailable() const;
    QString blenderPath() const;
    bool busy() const { return busy_.load(); }
    // True from cancel() until the run ends: outputs already being written still finish.
    bool cancelling() const { return busy_.load() && cancel_.load(); }
    int step() const { return step_; }
    int stepCount() const;
    QString stage() const;

    // Synchronous conversion (used by tests and scripts). Returns "" on success or the error text.
    Q_INVOKABLE QString convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

    // Starts a conversion on a worker thread. Returns "" when started, otherwise the reason it cannot start.
    // The outcome arrives in finished().
    Q_INVOKABLE QString startConvert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

    // Converts the input to every writable format (OBJ, STL, PLY, GLB) inside "<name>-models/".
    // The "-models" folder goes into parentDirOrUrl, or next to the input when it is empty.
    // Same return and finished() contract as startConvert(); finished() reports the folder.
    Q_INVOKABLE QString startConvertAll(const QString& inputPathOrUrl, const QString& parentDirOrUrl = QString());

    // Stops a running conversion: at once inside a Blender step, otherwise before the next output.
    Q_INVOKABLE void cancel();

    // Files the next conversion would replace, so the window can ask first. outputOrDir is the
    // output file, or for allFormats the same parent folder startConvertAll() takes.
    Q_INVOKABLE QStringList existingOutputs(const QString& inputPathOrUrl, const QString& outputOrDir,
                                            bool allFormats) const;

    // Lets the user point at blender.exe when it is not found automatically.
    // Returns "" when the path is accepted, otherwise the reason it is not.
    Q_INVOKABLE QString setBlenderPath(const QString& pathOrUrl);

signals:
    void blenderChanged();
    void progressChanged();
    // error is "" on success.
    void finished(const QString& error, const QString& outputPath);

private:
    static QString toLocalPath(const QString& pathOrUrl);
    static QString allFormatsFolder(const QString& in, const QString& parentDirOrUrl);
    QString validate(const QString& in, const QString& out) const;
    // Runs the conversion of `in` into each path in `outs` on one worker thread.
    QString launch(const QString& in, const std::vector<std::string>& outs, const QString& result);
    void joinWorker();

    std::thread worker_;
    std::atomic<bool> busy_{false};
    std::atomic<bool> cancel_{false};
    int step_ = 0;
    int stepCount_ = 3; // MeshConverter::kProgressSteps per output file
    QString stage_;
};

} // namespace pv
