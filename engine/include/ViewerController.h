#pragma once

#include "OrbitCamera.h"
#include "SceneData.h"

#include <QFutureWatcher>
#include <QMutex>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <memory>

class ViewerController : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool hasModel READ hasModel NOTIFY modelChanged)
    Q_PROPERTY(bool isLoading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(QString coreVersion READ coreVersion CONSTANT)

    // Read-only model inspection properties
    Q_PROPERTY(QString modelName READ modelName NOTIFY modelChanged)
    Q_PROPERTY(QString modelPath READ modelPath NOTIFY modelChanged)
    Q_PROPERTY(QString formatLabel READ formatLabel NOTIFY modelChanged)
    Q_PROPERTY(QString fileSizeFormatted READ fileSizeFormatted NOTIFY modelChanged)
    Q_PROPERTY(qulonglong vertexCount READ vertexCount NOTIFY modelChanged)
    Q_PROPERTY(qulonglong triangleCount READ triangleCount NOTIFY modelChanged)
    Q_PROPERTY(int meshCount READ meshCount NOTIFY modelChanged)
    Q_PROPERTY(int materialCount READ materialCount NOTIFY modelChanged)
    Q_PROPERTY(int textureCount READ textureCount NOTIFY modelChanged)
    Q_PROPERTY(QString boundsMinText READ boundsMinText NOTIFY modelChanged)
    Q_PROPERTY(QString boundsMaxText READ boundsMaxText NOTIFY modelChanged)
    Q_PROPERTY(QString dimensionsText READ dimensionsText NOTIFY modelChanged)
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY modelChanged)
    Q_PROPERTY(QStringList recentFiles READ recentFiles NOTIFY recentFilesChanged)
    Q_PROPERTY(QStringList textureSummaries READ textureSummaries NOTIFY modelChanged)

    // Viewport & rendering settings
    Q_PROPERTY(int shadingMode READ shadingMode WRITE setShadingMode NOTIFY viewSettingsChanged)
    Q_PROPERTY(int backgroundPreset READ backgroundPreset WRITE setBackgroundPreset NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool showGrid READ showGrid WRITE setShowGrid NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool showAxes READ showAxes WRITE setShowAxes NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool orthographic READ orthographic WRITE setOrthographic NOTIFY viewSettingsChanged)
    // Per-part visibility (mesh-bearing nodes): [{index, name, hidden}]
    Q_PROPERTY(QVariantList nodeVisibility READ nodeVisibility NOTIFY viewSettingsChanged)

    // Animation playback
    Q_PROPERTY(bool hasAnimations READ hasAnimations NOTIFY modelChanged)
    Q_PROPERTY(QStringList animationNames READ animationNames NOTIFY modelChanged)
    Q_PROPERTY(int currentAnimationIndex READ currentAnimationIndex WRITE setCurrentAnimationIndex NOTIFY animationChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY animationChanged)
    Q_PROPERTY(bool loopPlayback READ loopPlayback WRITE setLoopPlayback NOTIFY animationChanged)
    Q_PROPERTY(double playbackSpeed READ playbackSpeed WRITE setPlaybackSpeed NOTIFY animationChanged)
    Q_PROPERTY(double animationTime READ animationTime WRITE setAnimationTime NOTIFY animationChanged)
    Q_PROPERTY(double animationDuration READ animationDuration NOTIFY modelChanged)

public:
    explicit ViewerController(QObject* parent = nullptr);
    ~ViewerController() override;

    // Called from QML
    Q_INVOKABLE void openModel(const QString& filePathOrUrl);
    Q_INVOKABLE void loadReferenceCube();
    Q_INVOKABLE void closeModel();
    Q_INVOKABLE void clearError();

    // Camera controls
    Q_INVOKABLE void orbit(float deltaX, float deltaY);
    Q_INVOKABLE void pan(float deltaX, float deltaY, float viewportHeight);
    Q_INVOKABLE void zoom(float wheelSteps);
    Q_INVOKABLE void resetCamera();
    Q_INVOKABLE void fitModel(float viewportWidth, float viewportHeight);
    Q_INVOKABLE void setCameraPreset(int presetIndex);

    // Part visibility (view-only; nothing in the file is changed)
    Q_INVOKABLE void setNodeHidden(int nodeIndex, bool hidden);
    Q_INVOKABLE void showAllNodes();

    // Animation controls
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stopAnimation();

    // Property getters
    bool hasModel() const { return m_activeModel != nullptr; }
    bool isLoading() const { return m_isLoading; }
    QString errorMessage() const { return m_errorMessage; }
    QString statusMessage() const { return m_statusMessage; }
    QString coreVersion() const;

    QString modelName() const;
    QString modelPath() const;
    QString formatLabel() const;
    QString fileSizeFormatted() const;
    qulonglong vertexCount() const;
    qulonglong triangleCount() const;
    int meshCount() const;
    int materialCount() const;
    int textureCount() const;
    QString boundsMinText() const;
    QString boundsMaxText() const;
    QString dimensionsText() const;
    QStringList warnings() const;
    QStringList recentFiles() const;
    QStringList textureSummaries() const;

    int shadingMode() const { return m_shadingMode; }
    void setShadingMode(int mode);
    int backgroundPreset() const { return m_backgroundPreset; }
    void setBackgroundPreset(int preset);
    bool showGrid() const { return m_showGrid; }
    void setShowGrid(bool show);
    bool showAxes() const { return m_showAxes; }
    void setShowAxes(bool show);
    bool orthographic() const { return m_camera.isOrthographic(); }
    QVariantList nodeVisibility() const;
    std::vector<bool> hiddenNodeMask() const { return m_hiddenNodes; }
    void setOrthographic(bool ortho);

    bool hasAnimations() const;
    QStringList animationNames() const;
    int currentAnimationIndex() const { return m_currentAnimationIndex; }
    void setCurrentAnimationIndex(int index);
    bool isPlaying() const { return m_isPlaying; }
    bool loopPlayback() const { return m_loopPlayback; }
    void setLoopPlayback(bool loop);
    double playbackSpeed() const { return m_playbackSpeed; }
    void setPlaybackSpeed(double speed);
    double animationTime() const { return m_animationTime; }
    void setAnimationTime(double t);
    double animationDuration() const;

    // Render-thread snapshot helpers
    pv::OrbitCamera cameraSnapshot() const;
    std::shared_ptr<pv::SceneModel> activeModelShared() const;
    uint64_t sceneRevision() const { return m_sceneRevision; }

signals:
    void modelChanged();
    void loadingChanged();
    void errorChanged();
    void statusChanged();
    void viewSettingsChanged();
    void animationChanged();
    void recentFilesChanged();
    void requestViewportUpdate();

private:
    struct AsyncLoadOutcome {
        uint64_t generation = 0;
        bool ok = false;
        std::shared_ptr<pv::SceneModel> model;
        QString error;
    };

    void applyLoadedModel(std::shared_ptr<pv::SceneModel> model);
    void onAnimationTick();
    QString normalizePath(const QString& pathOrUrl) const;

    mutable QMutex m_mutex;
    std::shared_ptr<pv::SceneModel> m_activeModel;
    pv::OrbitCamera m_camera;
    float m_viewportAspect = 16.0f / 9.0f; // last known viewport aspect (width / height)
    uint64_t m_sceneRevision = 0;

    bool m_isLoading = false;
    QString m_errorMessage;
    QString m_statusMessage = "Ready — Open a 3D model (GLB, glTF, OBJ, STL) or drag & drop.";

    int m_shadingMode = 0;      // MaterialPreview
    int m_backgroundPreset = 0; // DarkStudio
    bool m_showGrid = true;
    bool m_showAxes = true;
    std::vector<bool> m_hiddenNodes; // indexed by node; cleared on every model change

    int m_currentAnimationIndex = 0;
    bool m_isPlaying = false;
    bool m_loopPlayback = true;
    double m_playbackSpeed = 1.0;
    double m_animationTime = 0.0;
    QTimer m_animTimer;

    QFutureWatcher<AsyncLoadOutcome> m_loadWatcher;
};
