#pragma once

#include "ModelFormatFilters.h"

#include "ModelLoader.h"
#include "OrbitCamera.h"
#include "SceneData.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QSettings>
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
    Q_PROPERTY(QStringList openNameFilters READ openNameFilters CONSTANT)

    // Read-only model inspection properties
    Q_PROPERTY(QString modelName READ modelName NOTIFY modelChanged)
    Q_PROPERTY(QString modelPath READ modelPath NOTIFY modelChanged)
    // False for the built-in sample, which has no file behind it.
    Q_PROPERTY(bool hasModelFile READ hasModelFile NOTIFY modelChanged)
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
    Q_PROPERTY(bool wireframeOverlay READ wireframeOverlay WRITE setWireframeOverlay NOTIFY viewSettingsChanged)
    Q_PROPERTY(int debugMode READ debugMode WRITE setDebugMode NOTIFY viewSettingsChanged)
    Q_PROPERTY(int lightingPreset READ lightingPreset WRITE setLightingPreset NOTIFY lightingChanged)
    Q_PROPERTY(double exposure READ exposure WRITE setExposure NOTIFY lightingChanged)
    Q_PROPERTY(double lightAzimuth READ lightAzimuth WRITE setLightAzimuth NOTIFY lightingChanged)
    Q_PROPERTY(double lightElevation READ lightElevation WRITE setLightElevation NOTIFY lightingChanged)
    Q_PROPERTY(bool showGroundShadow READ showGroundShadow WRITE setShowGroundShadow NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool showBoundingBox READ showBoundingBox WRITE setShowBoundingBox NOTIFY viewSettingsChanged)
    Q_PROPERTY(int unitSystem READ unitSystem WRITE setUnitSystem NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool hasMorphTargets READ hasMorphTargets NOTIFY modelChanged)
    Q_PROPERTY(QVariantList morphTargets READ morphTargets NOTIFY morphChanged)
    Q_PROPERTY(bool hasEnvironment READ hasEnvironment NOTIFY lightingChanged)
    Q_PROPERTY(QString environmentName READ environmentName NOTIFY lightingChanged)
    Q_PROPERTY(double envIntensity READ envIntensity WRITE setEnvIntensity NOTIFY lightingChanged)
    Q_PROPERTY(double envRotation READ envRotation WRITE setEnvRotation NOTIFY lightingChanged)
    Q_PROPERTY(bool showSkybox READ showSkybox WRITE setShowSkybox NOTIFY lightingChanged)
    Q_PROPERTY(int backgroundPreset READ backgroundPreset WRITE setBackgroundPreset NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool showGrid READ showGrid WRITE setShowGrid NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool showAxes READ showAxes WRITE setShowAxes NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool orthographic READ orthographic WRITE setOrthographic NOTIFY viewSettingsChanged)
    Q_PROPERTY(bool inspectorOpen READ inspectorOpen WRITE setInspectorOpen NOTIFY uiSettingsChanged)
    Q_PROPERTY(QString activeTheme READ activeTheme WRITE setActiveTheme NOTIFY uiSettingsChanged)
    Q_PROPERTY(double fontScale READ fontScale WRITE setFontScale NOTIFY uiSettingsChanged)
    // Per-part visibility (mesh-bearing nodes): [{index, name, hidden}]
    // The list changes with the model; hide/show only bumps hiddenRevision, so the list keeps its scroll position.
    Q_PROPERTY(QVariantList nodeVisibility READ nodeVisibility NOTIFY modelChanged)
    Q_PROPERTY(int hiddenRevision READ hiddenRevision NOTIFY hiddenNodesChanged)

    // Load the open file again when it changes on disk.
    Q_PROPERTY(bool autoReload READ autoReload WRITE setAutoReload NOTIFY uiSettingsChanged)

    // Measure between two points picked on the surface, and a cutting plane (view-only).
    Q_PROPERTY(bool measureActive READ measureActive WRITE setMeasureActive NOTIFY measureChanged)
    Q_PROPERTY(QString measureText READ measureText NOTIFY measureChanged)
    Q_PROPERTY(int sectionAxis READ sectionAxis WRITE setSectionAxis NOTIFY sectionChanged)
    Q_PROPERTY(double sectionPosition READ sectionPosition WRITE setSectionPosition NOTIFY sectionChanged)
    Q_PROPERTY(bool sectionFlip READ sectionFlip WRITE setSectionFlip NOTIFY sectionChanged)

    // Turntable auto-rotate & camera orientation
    Q_PROPERTY(bool turntableEnabled READ turntableEnabled WRITE setTurntableEnabled NOTIFY turntableChanged)
    Q_PROPERTY(double turntableSpeed READ turntableSpeed WRITE setTurntableSpeed NOTIFY turntableChanged)
    Q_PROPERTY(double cameraYaw READ cameraYaw NOTIFY cameraChanged)
    Q_PROPERTY(double cameraPitch READ cameraPitch NOTIFY cameraChanged)

    // Animation playback
    Q_PROPERTY(bool hasAnimations READ hasAnimations NOTIFY modelChanged)
    Q_PROPERTY(QStringList animationNames READ animationNames NOTIFY modelChanged)
    Q_PROPERTY(int currentAnimationIndex READ currentAnimationIndex WRITE setCurrentAnimationIndex NOTIFY animationChanged)
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY animationChanged)
    Q_PROPERTY(bool loopPlayback READ loopPlayback WRITE setLoopPlayback NOTIFY animationChanged)
    Q_PROPERTY(double playbackSpeed READ playbackSpeed WRITE setPlaybackSpeed NOTIFY animationChanged)
    Q_PROPERTY(double animationTime READ animationTime WRITE setAnimationTime NOTIFY animationChanged)
    Q_PROPERTY(double animationDuration READ animationDuration NOTIFY modelChanged)
    Q_PROPERTY(double animationFps READ animationFps CONSTANT)
    Q_PROPERTY(int currentFrame READ currentFrame NOTIFY animationChanged)
    Q_PROPERTY(int totalFrames READ totalFrames NOTIFY modelChanged)
    Q_PROPERTY(bool loopRangeEnabled READ loopRangeEnabled NOTIFY animationChanged)
    Q_PROPERTY(double loopStart READ loopStart NOTIFY animationChanged)
    Q_PROPERTY(double loopEnd READ loopEnd NOTIFY animationChanged)

public:
    QStringList openNameFilters() const { return pv::formats::nameFilters(); }
    struct SettingsData {
        QStringList recentFiles;
        int backgroundPreset = 0;
        bool showGrid = true;
        bool showAxes = true;
        bool inspectorOpen = true;
        int unitSystem = 0; // 0 = m, 1 = cm, 2 = mm
        QString activeTheme = QStringLiteral("prism_dark");
        double fontScale = 1.0;
        bool autoReload = true;
    };

    explicit ViewerController(QObject* parent = nullptr);
    ~ViewerController() override;

    // Testable helpers (no GUI / %APPDATA% side effects)
    static SettingsData loadSettings(QSettings& settings);
    static void saveSettings(QSettings& settings, const SettingsData& data);
    static QString ensurePngPath(const QString& pathOrUrl);
    static QStringList deduplicateRecents(const QStringList& paths, int maxItems = 10);
    static QString formatBoundsVec(const pv::Vec3& v, int unitSystem);
    static QString formatDimensions(const pv::Vec3& size, int unitSystem);
    // The part of a pending wheel zoom to apply after `dtSec`, so a wheel notch
    // glides instead of jumping. The parts add up to exactly `pendingSteps`.
    static float wheelZoomShare(float pendingSteps, float dtSec);
    static double advanceAnimationTime(
        double curTime,
        double dt,
        double duration,
        bool loop,
        bool rangeEnabled,
        double rangeStart,
        double rangeEnd,
        bool& stopped);

    // The model file `step` places after `currentPath` in its folder (natural
    // name order, wrapping around). Empty when the folder holds no other model.
    static QString siblingModelPath(const QString& currentPath, int step);

    // Called from QML
    Q_INVOKABLE void openModel(const QString& filePathOrUrl);
    Q_INVOKABLE void loadReferenceCube();
    Q_INVOKABLE void closeModel();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void clearRecentFiles();

    // File actions (the model file is only read)
    Q_INVOKABLE void reloadModel();
    Q_INVOKABLE void openSibling(int step);
    Q_INVOKABLE void showInFileManager();
    Q_INVOKABLE void copyModelPath();

    // Screenshot / render capture (view-only)
    Q_INVOKABLE void saveScreenshot(const QString& filePathOrUrl, bool transparentBg);
    Q_INVOKABLE void copyScreenshotToClipboard(bool transparentBg);
    void handleCapturedImage(const QImage& img, const QString& savePath, bool copyToClipboard);

    // HDR environment lighting (read-only)
    // Blocks until loaded: for the command line, which captures a screenshot right after.
    Q_INVOKABLE void loadEnvironmentHdr(const QString& filePathOrUrl);
    // Decodes on a worker thread so the window keeps responding.
    Q_INVOKABLE void loadEnvironmentHdrAsync(const QString& filePathOrUrl);
    Q_INVOKABLE void clearEnvironmentHdr();

    // Camera controls
    Q_INVOKABLE void orbit(float deltaX, float deltaY);
    Q_INVOKABLE void pan(float deltaX, float deltaY, float viewportHeight);
    Q_INVOKABLE void zoom(float wheelSteps);
    Q_INVOKABLE void resetCamera();
    Q_INVOKABLE void fitModel(float viewportWidth, float viewportHeight);
    Q_INVOKABLE void setCameraPreset(int presetIndex);
    Q_INVOKABLE void setViewportDragging(bool dragging);

    // Part visibility (view-only; nothing in the file is changed)
    Q_INVOKABLE void setNodeHidden(int nodeIndex, bool hidden);
    Q_INVOKABLE void showAllNodes();
    Q_INVOKABLE bool isPartHidden(int nodeIndex) const {
        return nodeIndex >= 0 && static_cast<size_t>(nodeIndex) < m_hiddenNodes.size() && m_hiddenNodes[static_cast<size_t>(nodeIndex)];
    }
    int hiddenRevision() const { return m_hiddenRevision; }

    // x, y are in the viewport item's coordinates; width and height are its size.
    Q_INVOKABLE void pickMeasurePoint(double x, double y, double width, double height);
    // The picked points on screen: [{x, y, visible}].
    Q_INVOKABLE QVariantList measureScreenPoints(double width, double height) const;
    Q_INVOKABLE void clearMeasure();

    bool measureActive() const { return m_measureActive; }
    void setMeasureActive(bool active);
    QString measureText() const;
    int sectionAxis() const { return m_sectionAxis; }
    void setSectionAxis(int axis);
    double sectionPosition() const { return m_sectionPosition; }
    void setSectionPosition(double position);
    bool sectionFlip() const { return m_sectionFlip; }
    void setSectionFlip(bool flip);
    pv::Vec4 sectionClip() const;

    // Animation controls
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stopAnimation();
    Q_INVOKABLE void stepFrame(int deltaFrames);
    // While true (seek bar held), playback ticks do not advance the time.
    Q_INVOKABLE void setScrubbing(bool scrubbing) { m_scrubbing = scrubbing; }
    Q_INVOKABLE void setLoopPointA();
    Q_INVOKABLE void setLoopPointB();
    Q_INVOKABLE void clearLoopRange();

    // Morph target preview controls (view-only playback; never edits source files)
    Q_INVOKABLE void setMorphWeightOverride(int meshIndex, int targetIndex, double weight);
    Q_INVOKABLE void resetMorphWeights();

    // Property getters
    bool hasModel() const { return m_activeModel != nullptr; }
    bool isLoading() const { return m_isLoading; }
    QString errorMessage() const { return m_errorMessage; }
    QString statusMessage() const { return m_statusMessage; }
    QString coreVersion() const;

    QString modelName() const;
    QString modelPath() const;
    bool hasModelFile() const;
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
    bool wireframeOverlay() const { return m_wireframeOverlay; }
    void setWireframeOverlay(bool enabled);
    int debugMode() const { return m_debugMode; }
    void setDebugMode(int mode);
    int lightingPreset() const { return m_lightingPreset; }
    void setLightingPreset(int preset);
    double exposure() const { return m_exposure; }
    void setExposure(double ev);
    double lightAzimuth() const { return m_lightAzimuth; }
    void setLightAzimuth(double deg);
    double lightElevation() const { return m_lightElevation; }
    void setLightElevation(double deg);
    bool showGroundShadow() const { return m_showGroundShadow; }
    void setShowGroundShadow(bool show);
    bool showBoundingBox() const { return m_showBoundingBox; }
    void setShowBoundingBox(bool show);
    int unitSystem() const { return m_unitSystem; }
    void setUnitSystem(int unit);
    bool hasMorphTargets() const;
    QVariantList morphTargets() const;
    std::vector<std::vector<float>> morphOverridesSnapshot() const;
    bool hasEnvironment() const;
    QString environmentName() const;
    double envIntensity() const { return m_envIntensity; }
    void setEnvIntensity(double intensity);
    double envRotation() const { return m_envRotation; }
    void setEnvRotation(double deg);
    bool showSkybox() const { return m_showSkybox; }
    void setShowSkybox(bool show);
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
    bool inspectorOpen() const { return m_inspectorOpen; }
    void setInspectorOpen(bool open);
    bool autoReload() const { return m_autoReload; }
    void setAutoReload(bool enabled);
    // One look at the open file. A change is loaded once the file has stopped changing.
    void checkModelFile();
    QString activeTheme() const { return m_activeTheme; }
    void setActiveTheme(const QString& themeId);
    double fontScale() const { return m_fontScale; }
    void setFontScale(double scale);

    bool turntableEnabled() const { return m_turntableEnabled; }
    void setTurntableEnabled(bool enabled);
    double turntableSpeed() const { return m_turntableSpeed; }
    void setTurntableSpeed(double degPerSec);
    double cameraYaw() const;
    double cameraPitch() const;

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
    double animationFps() const { return 30.0; }
    int currentFrame() const;
    int totalFrames() const;
    bool loopRangeEnabled() const { return m_loopRangeEnabled; }
    double loopStart() const { return m_loopStart; }
    double loopEnd() const { return m_loopEnd; }

    // Render-thread snapshot helpers
    pv::OrbitCamera cameraSnapshot() const;
    std::shared_ptr<pv::SceneModel> activeModelShared() const;
    uint64_t sceneRevision() const { return m_sceneRevision; }
    std::shared_ptr<pv::EnvironmentMap> activeEnvironmentShared() const;
    uint64_t environmentRevision() const { return m_envRevision; }

signals:
    void modelChanged();
    void loadingChanged();
    void errorChanged();
    void statusChanged();
    void viewSettingsChanged();
    void hiddenNodesChanged();
    void lightingChanged();
    void uiSettingsChanged();
    void turntableChanged();
    void cameraChanged();
    void animationChanged();
    void morphChanged();
    void recentFilesChanged();
    void measureChanged();
    void sectionChanged();
    void requestViewportUpdate();
    void screenshotRequested(const QString& savePath, bool copyToClipboard, bool transparentBg);
    void screenshotSaved(const QString& savePath);

private:
    struct AsyncLoadOutcome {
        uint64_t generation = 0;
        bool ok = false;
        std::shared_ptr<pv::SceneModel> model;
        QString error;
    };

    void applyLoadedModel(std::shared_ptr<pv::SceneModel> model, bool keepView = false);
    void onAnimationTick();
    void onTurntableTick();
    void onZoomTick();
    void cancelZoom();
    void syncTurntableTimer();
    void persistCurrentSettings() const;
    void restorePersistedSettings();
    QString normalizePath(const QString& pathOrUrl) const;
    // Size and modification time; empty while the file is missing.
    static QString fileStamp(const QString& path);

    // Last file asked for, so Next/Previous move on while a load runs or after it fails.
    QString m_requestedPath;
    mutable QMutex m_mutex;
    std::shared_ptr<pv::SceneModel> m_activeModel;
    std::shared_ptr<pv::EnvironmentMap> m_activeEnv;
    pv::OrbitCamera m_camera;
    float m_viewportAspect = 16.0f / 9.0f; // last known viewport aspect (width / height)
    uint64_t m_sceneRevision = 0;
    uint64_t m_envRevision = 0;

    bool m_isLoading = false;
    QString m_errorMessage;
    QString m_statusMessage = "Ready — Open a 3D model (GLB, glTF, FBX, OBJ, STL, PLY) or drag & drop.";

    int m_shadingMode = 0;      // MaterialPreview
    bool m_wireframeOverlay = false;
    int m_debugMode = 0;        // None
    int m_lightingPreset = 0;   // Neutral
    double m_exposure = 0.0;    // EV stops
    double m_lightAzimuth = 35.0;
    double m_lightElevation = 48.0;
    bool m_showGroundShadow = true;
    bool m_showBoundingBox = false;
    int m_unitSystem = 0; // 0 = m, 1 = cm, 2 = mm
    double m_envIntensity = 1.0;
    double m_envRotation = 0.0;
    bool m_showSkybox = false;
    int m_backgroundPreset = 0; // DarkStudio
    bool m_showGrid = true;
    bool m_showAxes = true;
    bool m_inspectorOpen = true;
    QString m_activeTheme = QStringLiteral("prism_dark");
    double m_fontScale = 1.0;
    std::vector<bool> m_hiddenNodes; // indexed by node; cleared on every model change
    int m_hiddenRevision = 0;
    std::vector<std::vector<float>> m_morphOverrides; // NaN = use default/animation

    bool m_turntableEnabled = false;
    double m_turntableSpeed = 30.0; // degrees/sec
    bool m_viewportDragging = false;
    QTimer m_turntableTimer;
    QElapsedTimer m_turntableClock;

    float m_pendingZoomSteps = 0.0f;
    QTimer m_zoomTimer;
    QElapsedTimer m_zoomClock;

    int m_currentAnimationIndex = 0;
    bool m_isPlaying = false;
    bool m_scrubbing = false;
    bool m_loopPlayback = true;
    bool m_loopRangeEnabled = false;
    double m_loopStart = 0.0;
    double m_loopEnd = 0.0;
    double m_playbackSpeed = 1.0;
    double m_animationTime = 0.0;
    QTimer m_animTimer;
    QElapsedTimer m_animClock; // real time between animation ticks

    bool m_measureActive = false;
    std::vector<pv::Vec3> m_measurePoints; // at most two, in world space
    int m_sectionAxis = 0; // 0 = off, 1 = X, 2 = Y, 3 = Z
    double m_sectionPosition = 0.5;
    bool m_sectionFlip = false;

    bool m_autoReload = true;
    QString m_loadedStamp; // stamp of the file when its load started
    QString m_seenStamp;   // stamp at the previous check
    uint64_t m_keepViewGeneration = 0; // load that keeps the camera
    QTimer m_fileTimer;

    QFutureWatcher<AsyncLoadOutcome> m_loadWatcher;
    void applyEnvironment(const pv::HdrLoadResult& res);
    QFutureWatcher<pv::HdrLoadResult> m_envWatcher;
    uint64_t m_envRequest = 0; // newest request; older results are dropped
    uint64_t m_envWatched = 0; // request the watcher is waiting for
};
