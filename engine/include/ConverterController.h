#pragma once

#include <QObject>
#include <QString>

#include <atomic>
#include <thread>

namespace pv {

// QML-facing wrapper around MeshConverter. Exposed as the "converter" context property.
// Conversion runs on a worker thread so the window keeps responding; progress and the
// final result arrive as queued signals on the GUI thread.
class ConverterController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString formatsText READ formatsText CONSTANT)
    Q_PROPERTY(bool blenderAvailable READ blenderAvailable NOTIFY blenderChanged)
    Q_PROPERTY(QString blenderPath READ blenderPath NOTIFY blenderChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY progressChanged)
    Q_PROPERTY(int step READ step NOTIFY progressChanged)
    Q_PROPERTY(int stepCount READ stepCount CONSTANT)
    Q_PROPERTY(QString stage READ stage NOTIFY progressChanged)

public:
    explicit ConverterController(QObject* parent = nullptr);
    ~ConverterController() override;

    QString formatsText() const;
    bool blenderAvailable() const;
    QString blenderPath() const;
    bool busy() const { return busy_.load(); }
    int step() const { return step_; }
    int stepCount() const;
    QString stage() const { return stage_; }

    // Synchronous conversion (used by tests and scripts). Returns "" on success or the error text.
    Q_INVOKABLE QString convert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

    // Starts a conversion on a worker thread. Returns "" when started, otherwise the reason it cannot start.
    // The outcome arrives in finished().
    Q_INVOKABLE QString startConvert(const QString& inputPathOrUrl, const QString& outputPathOrUrl);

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
    QString validate(const QString& in, const QString& out) const;
    void joinWorker();

    std::thread worker_;
    std::atomic<bool> busy_{false};
    int step_ = 0;
    QString stage_;
};

} // namespace pv
