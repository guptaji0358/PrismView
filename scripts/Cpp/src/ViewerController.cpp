#include "ViewerController.h"
#include "TriangleOrder.h"
#include "CoreBridge.h"
#include "Picking.h"
#include "ModelLoader.h"

#include <QClipboard>
#include <QCollator>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr int kMaxRecentFiles = 10;

QString fmtVec3(const pv::Vec3& v) {
    return QString("%1, %2, %3")
        .arg(v.x, 0, 'f', 2)
        .arg(v.y, 0, 'f', 2)
        .arg(v.z, 0, 'f', 2);
}

QSettings makeAppSettings() {
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
                     QStringLiteral("PrismView"), QStringLiteral("PrismView"));
}
} // namespace

ViewerController::ViewerController(QObject* parent)
    : QObject(parent) {
    restorePersistedSettings();

    m_animTimer.setInterval(16);
    connect(&m_animTimer, &QTimer::timeout, this, &ViewerController::onAnimationTick);

    m_turntableTimer.setInterval(16);
    connect(&m_turntableTimer, &QTimer::timeout, this, &ViewerController::onTurntableTick);

    m_zoomTimer.setInterval(16);
    connect(&m_zoomTimer, &QTimer::timeout, this, &ViewerController::onZoomTick);

    m_fileTimer.setInterval(700);
    connect(&m_fileTimer, &QTimer::timeout, this, &ViewerController::checkModelFile);
    m_fileTimer.start();

    connect(&m_envWatcher, &QFutureWatcher<pv::HdrLoadResult>::finished, this, [this]() {
        if (m_envWatched == m_envRequest) applyEnvironment(m_envWatcher.result());
    });

    connect(&m_loadWatcher, &QFutureWatcher<AsyncLoadOutcome>::finished, this, [this]() {
        const AsyncLoadOutcome out = m_loadWatcher.result();
        // Discard stale results if another load or close occurred.
        if (out.generation != pv::CoreBridge::currentGeneration()) {
            return;
        }
        m_isLoading = false;
        emit loadingChanged();

        if (!out.ok || !out.model) {
            m_errorMessage = out.error.isEmpty() ? QStringLiteral("Failed to load model.") : out.error;
            m_statusMessage = QStringLiteral("Load failed.");
            emit errorChanged();
            emit statusChanged();
            return;
        }

        if (!out.model->filePath.empty()) {
            pv::CoreBridge::addRecentFile(out.model->filePath);
            persistCurrentSettings();
            emit recentFilesChanged();
        }
        applyLoadedModel(out.model, out.generation == m_keepViewGeneration);
    });
}

ViewerController::~ViewerController() {
    pv::CoreBridge::nextGeneration(); // Invalidate any in-flight async load
    if (m_loadWatcher.isRunning()) {
        m_loadWatcher.waitForFinished();
    }
    if (m_envWatcher.isRunning()) {
        m_envWatcher.waitForFinished();
    }
    m_animTimer.stop();
    m_turntableTimer.stop();
    m_zoomTimer.stop();
}

QStringList ViewerController::deduplicateRecents(const QStringList& paths, int maxItems) {
    QStringList result;
    const int limit = std::max(0, maxItems);
    for (const QString& raw : paths) {
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) continue;
        bool exists = false;
        for (const QString& item : result) {
            if (item.compare(trimmed, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            result.append(trimmed);
            if (result.size() >= limit) break;
        }
    }
    return result;
}

ViewerController::SettingsData ViewerController::loadSettings(QSettings& settings) {
    SettingsData data;
    data.recentFiles = deduplicateRecents(settings.value(QStringLiteral("recentFiles")).toStringList(), kMaxRecentFiles);
    data.backgroundPreset = std::clamp(settings.value(QStringLiteral("view/backgroundPreset"), 0).toInt(), 0, 3);
    data.showGrid = settings.value(QStringLiteral("view/showGrid"), true).toBool();
    data.showAxes = settings.value(QStringLiteral("view/showAxes"), true).toBool();
    data.inspectorOpen = settings.value(QStringLiteral("ui/inspectorOpen"), true).toBool();
    data.unitSystem = std::clamp(settings.value(QStringLiteral("view/unitSystem"), 0).toInt(), 0, 2);
    const QString theme = settings.value(QStringLiteral("ui/activeTheme"), QStringLiteral("prism_dark")).toString().trimmed();
    data.activeTheme = theme.isEmpty() ? QStringLiteral("prism_dark") : theme;
    data.fontScale = std::clamp(settings.value(QStringLiteral("ui/fontScale"), 1.0).toDouble(), 0.8, 1.5);
    data.autoReload = settings.value(QStringLiteral("ui/autoReload"), true).toBool();
    return data;
}

void ViewerController::saveSettings(QSettings& settings, const SettingsData& data) {
    settings.setValue(QStringLiteral("recentFiles"), deduplicateRecents(data.recentFiles, kMaxRecentFiles));
    settings.setValue(QStringLiteral("view/backgroundPreset"), std::clamp(data.backgroundPreset, 0, 3));
    settings.setValue(QStringLiteral("view/showGrid"), data.showGrid);
    settings.setValue(QStringLiteral("view/showAxes"), data.showAxes);
    settings.setValue(QStringLiteral("ui/inspectorOpen"), data.inspectorOpen);
    settings.setValue(QStringLiteral("view/unitSystem"), std::clamp(data.unitSystem, 0, 2));
    settings.setValue(QStringLiteral("ui/activeTheme"), data.activeTheme.trimmed().isEmpty() ? QStringLiteral("prism_dark") : data.activeTheme);
    settings.setValue(QStringLiteral("ui/fontScale"), std::clamp(data.fontScale, 0.8, 1.5));
    settings.setValue(QStringLiteral("ui/autoReload"), data.autoReload);
    settings.sync();
}

QString ViewerController::formatBoundsVec(const pv::Vec3& v, int unitSystem) {
    const double scale = (unitSystem == 1) ? 100.0 : ((unitSystem == 2) ? 1000.0 : 1.0);
    const int prec = (unitSystem == 2) ? 0 : ((unitSystem == 1) ? 1 : 2);
    const QString suffix = (unitSystem == 1) ? QStringLiteral(" cm")
        : ((unitSystem == 2) ? QStringLiteral(" mm") : QStringLiteral(" m"));
    return QString("%1, %2, %3%4")
        .arg(v.x * scale, 0, 'f', prec)
        .arg(v.y * scale, 0, 'f', prec)
        .arg(v.z * scale, 0, 'f', prec)
        .arg(suffix);
}

QString ViewerController::formatDimensions(const pv::Vec3& size, int unitSystem) {
    const double scale = (unitSystem == 1) ? 100.0 : ((unitSystem == 2) ? 1000.0 : 1.0);
    const int prec = (unitSystem == 2) ? 0 : ((unitSystem == 1) ? 1 : 2);
    const QString suffix = (unitSystem == 1) ? QStringLiteral(" cm")
        : ((unitSystem == 2) ? QStringLiteral(" mm") : QStringLiteral(" m"));
    return QString("%1 × %2 × %3%4")
        .arg(size.x * scale, 0, 'f', prec)
        .arg(size.y * scale, 0, 'f', prec)
        .arg(size.z * scale, 0, 'f', prec)
        .arg(suffix);
}

double ViewerController::advanceAnimationTime(
    double curTime,
    double dt,
    double duration,
    bool loop,
    bool rangeEnabled,
    double rangeStart,
    double rangeEnd,
    bool& stopped) {
    stopped = false;
    if (duration <= 1e-4) {
        stopped = true;
        return 0.0;
    }
    const bool useRange = rangeEnabled && (rangeEnd > rangeStart + 1e-4);
    const double start = useRange ? std::clamp(rangeStart, 0.0, duration) : 0.0;
    const double end = useRange ? std::clamp(rangeEnd, start, duration) : duration;
    const double span = end - start;
    if (span <= 1e-4) {
        stopped = true;
        return start;
    }
    double next = curTime + dt;
    if (next < start) next = start;
    if (next >= end) {
        if (loop) {
            next = start + std::fmod(next - start, span);
        } else {
            next = end;
            stopped = true;
        }
    }
    return next;
}

QString ViewerController::ensurePngPath(const QString& pathOrUrl) {
    QString p = pathOrUrl.trimmed();
    if (p.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        p = QDir::toNativeSeparators(QUrl(p).toLocalFile()).trimmed();
    }
    if (p.isEmpty()) return {};
    if (!p.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive)) {
        p += QStringLiteral(".png");
    }
    return p;
}

void ViewerController::restorePersistedSettings() {
    QSettings settings = makeAppSettings();
    const SettingsData data = loadSettings(settings);
    m_backgroundPreset = data.backgroundPreset;
    m_showGrid = data.showGrid;
    m_showAxes = data.showAxes;
    m_inspectorOpen = data.inspectorOpen;
    m_unitSystem = data.unitSystem;
    m_activeTheme = data.activeTheme;
    m_fontScale = data.fontScale;
    m_autoReload = data.autoReload;

    pv::CoreBridge::clearRecentFiles();
    for (auto it = data.recentFiles.crbegin(); it != data.recentFiles.crend(); ++it) {
        pv::CoreBridge::addRecentFile(it->toUtf8().toStdString());
    }
}

void ViewerController::persistCurrentSettings() const {
    QSettings settings = makeAppSettings();
    SettingsData data;
    data.recentFiles = recentFiles();
    data.backgroundPreset = m_backgroundPreset;
    data.showGrid = m_showGrid;
    data.showAxes = m_showAxes;
    data.inspectorOpen = m_inspectorOpen;
    data.unitSystem = m_unitSystem;
    data.activeTheme = m_activeTheme;
    data.fontScale = m_fontScale;
    data.autoReload = m_autoReload;
    saveSettings(settings, data);
}

QString ViewerController::normalizePath(const QString& pathOrUrl) const {
    if (pathOrUrl.startsWith("file:", Qt::CaseInsensitive)) {
        const QUrl url(pathOrUrl);
        return QDir::toNativeSeparators(url.toLocalFile());
    }
    return pathOrUrl;
}

void ViewerController::openModel(const QString& filePathOrUrl) {
    const QString path = normalizePath(filePathOrUrl).trimmed();
    if (path.isEmpty()) return;

    m_requestedPath = path;
    m_loadedStamp = fileStamp(path);
    m_seenStamp = m_loadedStamp;
    m_errorMessage.clear();
    emit errorChanged();

    const uint64_t gen = pv::CoreBridge::nextGeneration();
    m_isLoading = true;
    m_statusMessage = QString("Loading %1...").arg(QFileInfo(path).fileName());
    emit loadingChanged();
    emit statusChanged();

    const std::string utf8Path = path.toUtf8().toStdString();
    auto future = QtConcurrent::run([gen, utf8Path]() -> AsyncLoadOutcome {
        AsyncLoadOutcome outcome;
        outcome.generation = gen;
        pv::LoadResult res = pv::ModelLoader::loadFromFile(utf8Path);
        outcome.ok = res.ok;
        outcome.error = QString::fromStdString(res.error);
        if (res.ok && res.model) {
            // An exception that leaves this worker is rethrown on the UI thread and ends the app.
            try {
                pv::optimizeTriangleOrder(*res.model);
                outcome.model = std::shared_ptr<pv::SceneModel>(std::move(res.model));
            } catch (const std::exception&) {
                outcome.ok = false;
                outcome.error = QStringLiteral("Not enough memory to load this model.");
            }
        }
        return outcome;
    });
    m_loadWatcher.setFuture(future);
}

QString ViewerController::fileStamp(const QString& path) {
    const QFileInfo info(path);
    if (!info.isFile()) return {};
    return QStringLiteral("%1/%2").arg(info.size()).arg(info.lastModified().toMSecsSinceEpoch());
}

void ViewerController::setAutoReload(bool enabled) {
    if (m_autoReload == enabled) return;
    m_autoReload = enabled;
    persistCurrentSettings();
    emit uiSettingsChanged();
}

void ViewerController::checkModelFile() {
    if (!m_autoReload || m_isLoading || m_requestedPath.isEmpty()) return;
    const QString stamp = fileStamp(m_requestedPath);
    // An exporter may still be writing, or may be replacing the file: wait until two checks agree.
    const bool settled = stamp == m_seenStamp;
    m_seenStamp = stamp;
    if (!settled || stamp.isEmpty() || stamp == m_loadedStamp) return;
    openModel(QString(m_requestedPath));
    m_keepViewGeneration = pv::CoreBridge::currentGeneration();
}

void ViewerController::loadReferenceCube() {
    m_requestedPath.clear();
    pv::CoreBridge::nextGeneration();
    m_isLoading = false;
    m_errorMessage.clear();
    emit loadingChanged();
    emit errorChanged();

    auto cube = std::shared_ptr<pv::SceneModel>(pv::ModelLoader::createProceduralTestCube());
    applyLoadedModel(cube);
}

void ViewerController::applyLoadedModel(std::shared_ptr<pv::SceneModel> model, bool keepView) {
    cancelZoom();
    m_animTimer.stop();
    m_isPlaying = false;
    m_currentAnimationIndex = 0;
    m_animationTime = 0.0;
    m_loopRangeEnabled = false;
    m_loopStart = 0.0;
    m_loopEnd = 0.0;

    {
        QMutexLocker lock(&m_mutex);
        m_activeModel = std::move(model);
        m_hiddenNodes.assign(m_activeModel ? m_activeModel->nodes.size() : 0, false);
        m_morphOverrides.clear();
        if (m_activeModel) {
            m_morphOverrides.resize(m_activeModel->meshes.size());
            for (size_t i = 0; i < m_activeModel->meshes.size(); ++i) {
                const size_t tCount = m_activeModel->meshes[i].morphTargets.size();
                m_morphOverrides[i].assign(tCount, std::numeric_limits<float>::quiet_NaN());
            }
            if (!m_activeModel->animations.empty()) {
                m_loopEnd = static_cast<double>(m_activeModel->animations[0].duration);
            }
        }
        m_sceneRevision++;
        m_measurePoints.clear();
        if (!keepView) m_sectionAxis = 0;
        if (m_activeModel && !keepView) {
            m_camera.fitToBounds(m_activeModel->bounds, m_viewportAspect);
        }
    }

    m_statusMessage = m_activeModel
        ? QString("Loaded %1 (%2 tris)").arg(modelName()).arg(triangleCount())
        : QStringLiteral("Ready.");
    emit modelChanged();
    emit measureChanged();
    emit sectionChanged();
    emit morphChanged();
    emit animationChanged();
    emit statusChanged();
    emit cameraChanged();
    syncTurntableTimer();
    emit requestViewportUpdate();
}

QVariantList ViewerController::nodeVisibility() const {
    QVariantList list;
    if (!m_activeModel) return list;
    const size_t nodeCount = m_activeModel->nodes.size();
    std::vector<bool> listed(nodeCount, false);
    for (const auto& mesh : m_activeModel->meshes) {
        if (mesh.nodeIndex < 0 || static_cast<size_t>(mesh.nodeIndex) >= nodeCount) continue;
        const size_t n = static_cast<size_t>(mesh.nodeIndex);
        if (listed[n]) continue;
        listed[n] = true;
        QVariantMap row;
        row["index"] = mesh.nodeIndex;
        const std::string& nodeName = m_activeModel->nodes[n].name;
        QString name = QString::fromUtf8((nodeName.empty() ? mesh.name : nodeName).c_str());
        if (name.isEmpty()) name = QStringLiteral("Part %1").arg(list.size() + 1);
        row["name"] = name;
        list.append(row);
    }
    return list;
}

void ViewerController::setNodeHidden(int nodeIndex, bool hidden) {
    if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= m_hiddenNodes.size()) return;
    if (m_hiddenNodes[static_cast<size_t>(nodeIndex)] == hidden) return;
    m_hiddenNodes[static_cast<size_t>(nodeIndex)] = hidden;
    ++m_hiddenRevision;
    emit hiddenNodesChanged();
    emit requestViewportUpdate();
}

void ViewerController::showAllNodes() {
    if (std::find(m_hiddenNodes.begin(), m_hiddenNodes.end(), true) == m_hiddenNodes.end()) return;
    std::fill(m_hiddenNodes.begin(), m_hiddenNodes.end(), false);
    ++m_hiddenRevision;
    emit hiddenNodesChanged();
    emit requestViewportUpdate();
}

void ViewerController::closeModel() {
    m_requestedPath.clear();
    cancelZoom();
    pv::CoreBridge::nextGeneration(); // Cancel any pending async load
    m_isLoading = false;
    m_animTimer.stop();
    m_isPlaying = false;
    m_currentAnimationIndex = 0;
    m_animationTime = 0.0;
    m_loopRangeEnabled = false;
    m_loopStart = 0.0;
    m_loopEnd = 0.0;
    m_errorMessage.clear();

    {
        QMutexLocker lock(&m_mutex);
        m_activeModel.reset();
        m_hiddenNodes.clear();
        m_morphOverrides.clear();
        m_sceneRevision++;
        m_measurePoints.clear();
        m_sectionAxis = 0;
    }

    m_statusMessage = QStringLiteral("Model closed — GPU resources released.");
    emit loadingChanged();
    emit errorChanged();
    emit modelChanged();
    emit measureChanged();
    emit sectionChanged();
    emit morphChanged();
    emit animationChanged();
    emit statusChanged();
    syncTurntableTimer();
    emit requestViewportUpdate();
}

void ViewerController::setMeasureActive(bool active) {
    if (m_measureActive == active) return;
    m_measureActive = active;
    m_measurePoints.clear();
    emit measureChanged();
}

void ViewerController::clearMeasure() {
    if (m_measurePoints.empty()) return;
    m_measurePoints.clear();
    emit measureChanged();
}

void ViewerController::pickMeasurePoint(double x, double y, double width, double height) {
    if (!m_measureActive || !m_activeModel || width <= 0.0 || height <= 0.0) return;
    const float ndcX = static_cast<float>(x / width * 2.0 - 1.0);
    const float ndcY = static_cast<float>(1.0 - y / height * 2.0);
    pv::PoseView pose;
    pose.animationIndex = m_currentAnimationIndex;
    pose.timeSec = static_cast<float>(m_animationTime);
    pose.hiddenNodes = &m_hiddenNodes;
    pose.morphOverrides = &m_morphOverrides;
    pose.clip = sectionClip();
    pv::Vec3 hit;
    if (!pv::pickSurface(*m_activeModel, pose,
                         pv::cameraRay(m_camera, static_cast<float>(width / height), ndcX, ndcY), hit)) {
        return;
    }
    // A third click starts a new measurement.
    if (m_measurePoints.size() >= 2) m_measurePoints.clear();
    m_measurePoints.push_back(hit);
    emit measureChanged();
}

QVariantList ViewerController::measureScreenPoints(double width, double height) const {
    QVariantList list;
    if (width <= 0.0 || height <= 0.0) return list;
    for (const pv::Vec3& point : m_measurePoints) {
        float ndcX = 0.0f, ndcY = 0.0f;
        const bool visible = pv::projectToNdc(m_camera, static_cast<float>(width / height), point, ndcX, ndcY);
        QVariantMap row;
        row["x"] = (ndcX + 1.0) * 0.5 * width;
        row["y"] = (1.0 - ndcY) * 0.5 * height;
        row["visible"] = visible;
        list.append(row);
    }
    return list;
}

QString ViewerController::measureText() const {
    if (!m_measureActive) return {};
    if (m_measurePoints.empty()) return QStringLiteral("Click a point on the model");
    if (m_measurePoints.size() == 1) return QStringLiteral("Click the second point");
    const double metres = (m_measurePoints[1] - m_measurePoints[0]).length();
    const double scale = m_unitSystem == 1 ? 100.0 : (m_unitSystem == 2 ? 1000.0 : 1.0);
    const QString suffix = m_unitSystem == 1 ? QStringLiteral(" cm")
        : (m_unitSystem == 2 ? QStringLiteral(" mm") : QStringLiteral(" m"));
    return QString::number(metres * scale, 'f', m_unitSystem == 2 ? 1 : (m_unitSystem == 1 ? 2 : 3)) + suffix;
}

void ViewerController::setSectionAxis(int axis) {
    const int next = std::clamp(axis, 0, 3);
    if (m_sectionAxis == next) return;
    m_sectionAxis = next;
    emit sectionChanged();
    emit requestViewportUpdate();
}

void ViewerController::setSectionPosition(double position) {
    const double next = std::clamp(position, 0.0, 1.0);
    if (m_sectionPosition == next) return;
    m_sectionPosition = next;
    emit sectionChanged();
    emit requestViewportUpdate();
}

void ViewerController::setSectionFlip(bool flip) {
    if (m_sectionFlip == flip) return;
    m_sectionFlip = flip;
    emit sectionChanged();
    emit requestViewportUpdate();
}

pv::Vec4 ViewerController::sectionClip() const {
    if (!m_activeModel) return {0.0f, 0.0f, 0.0f, 0.0f};
    return pv::sectionPlane(m_activeModel->bounds, m_sectionAxis, static_cast<float>(m_sectionPosition), m_sectionFlip);
}

void ViewerController::clearError() {
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorChanged();
    }
}

void ViewerController::clearRecentFiles() {
    pv::CoreBridge::clearRecentFiles();
    persistCurrentSettings();
    emit recentFilesChanged();
}

void ViewerController::saveScreenshot(const QString& filePathOrUrl, bool transparentBg) {
    const QString targetPath = ensurePngPath(filePathOrUrl);
    if (targetPath.isEmpty()) {
        m_errorMessage = QStringLiteral("Invalid screenshot output path.");
        emit errorChanged();
        return;
    }
    emit screenshotRequested(targetPath, false, transparentBg);
}

void ViewerController::copyScreenshotToClipboard(bool transparentBg) {
    emit screenshotRequested(QString(), true, transparentBg);
}

void ViewerController::handleCapturedImage(const QImage& img, const QString& savePath, bool copyToClipboard) {
    if (img.isNull()) {
        m_errorMessage = QStringLiteral("Failed to capture viewport image.");
        emit errorChanged();
        return;
    }
    if (copyToClipboard) {
        if (QClipboard* cb = QGuiApplication::clipboard()) {
            cb->setImage(img);
            m_statusMessage = QStringLiteral("Viewport screenshot copied to clipboard.");
            emit statusChanged();
        }
    }
    if (!savePath.isEmpty()) {
        const QFileInfo fi(savePath);
        if (!fi.dir().exists()) {
            fi.dir().mkpath(QStringLiteral("."));
        }
        if (img.save(savePath, "PNG")) {
            m_statusMessage = QString("Saved screenshot: %1").arg(fi.fileName());
            emit statusChanged();
            emit screenshotSaved(savePath);
        } else {
            m_errorMessage = QString("Failed to write PNG file: %1").arg(savePath);
            emit errorChanged();
        }
    }
}

void ViewerController::orbit(float deltaX, float deltaY) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.orbit(deltaX, deltaY);
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::pan(float deltaX, float deltaY, float viewportHeight) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.pan(deltaX, deltaY, viewportHeight);
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

float ViewerController::wheelZoomShare(float pendingSteps, float dtSec) {
    constexpr float kEaseSeconds = 0.045f;
    const float share = pendingSteps * (1.0f - std::exp(-std::max(dtSec, 0.0f) / kEaseSeconds));
    // Finish once what would be left is too small to see (about 0.3 % of the distance).
    return std::abs(pendingSteps - share) < 0.02f ? pendingSteps : share;
}

void ViewerController::zoom(float wheelSteps) {
    m_pendingZoomSteps += wheelSteps;
    if (!m_zoomTimer.isActive()) {
        m_zoomClock.start();
        m_zoomTimer.start();
    }
}

void ViewerController::cancelZoom() {
    m_pendingZoomSteps = 0.0f;
    m_zoomTimer.stop();
}

void ViewerController::onZoomTick() {
    const float dt = std::min(static_cast<float>(m_zoomClock.restart()) / 1000.0f, 0.1f);
    const float share = wheelZoomShare(m_pendingZoomSteps, dt);
    m_pendingZoomSteps -= share;
    if (m_pendingZoomSteps == 0.0f) m_zoomTimer.stop();
    if (share == 0.0f) return;
    {
        QMutexLocker lock(&m_mutex);
        m_camera.zoom(share);
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::resetCamera() {
    cancelZoom();
    {
        QMutexLocker lock(&m_mutex);
        m_camera.reset();
        if (m_activeModel) {
            // Frame using the real viewport aspect, not a hardcoded 16:9.
            m_camera.fitToBounds(m_activeModel->bounds, m_viewportAspect);
        }
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::fitModel(float viewportWidth, float viewportHeight) {
    cancelZoom();
    // Ignore degenerate sizes (e.g. before the item is laid out) and keep the last valid aspect.
    const float aspect = (viewportHeight > 1.0f && viewportWidth > 1.0f)
        ? (viewportWidth / viewportHeight)
        : m_viewportAspect;
    {
        QMutexLocker lock(&m_mutex);
        m_viewportAspect = aspect; // remembered for loads/resets that happen before the next fit
        if (m_activeModel) {
            m_camera.fitToBounds(m_activeModel->bounds, aspect);
        } else {
            m_camera.reset();
        }
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::setCameraPreset(int presetIndex) {
    cancelZoom();
    {
        QMutexLocker lock(&m_mutex);
        m_camera.applyPreset(static_cast<pv::CameraPreset>(presetIndex));
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::setViewportDragging(bool dragging) {
    if (m_viewportDragging == dragging) return;
    m_viewportDragging = dragging;
    syncTurntableTimer();
}

void ViewerController::syncTurntableTimer() {
    const bool shouldRun = m_turntableEnabled && hasModel() && !m_viewportDragging;
    if (shouldRun) {
        if (!m_turntableTimer.isActive()) {
            m_turntableClock.restart();
            m_turntableTimer.start();
        }
    } else if (m_turntableTimer.isActive()) {
        m_turntableTimer.stop();
    }
}

void ViewerController::onTurntableTick() {
    if (!m_turntableEnabled || !hasModel() || m_viewportDragging) {
        m_turntableTimer.stop();
        return;
    }
    const qint64 elapsedMs = m_turntableClock.restart();
    const float dt = std::clamp(static_cast<float>(elapsedMs) / 1000.0f, 0.0f, 0.1f);
    if (dt <= 0.0f) return;
    {
        QMutexLocker lock(&m_mutex);
        m_camera.rotateYaw(static_cast<float>(m_turntableSpeed) * dt);
    }
    emit cameraChanged();
    emit requestViewportUpdate();
}

void ViewerController::togglePlayPause() {
    if (!hasAnimations()) return;
    m_isPlaying = !m_isPlaying;
    if (m_isPlaying) {
        m_animClock.start();
        m_animTimer.start();
    } else {
        m_animTimer.stop();
    }
    emit animationChanged();
}

void ViewerController::stopAnimation() {
    m_isPlaying = false;
    m_animTimer.stop();
    m_animationTime = m_loopRangeEnabled ? m_loopStart : 0.0;
    emit animationChanged();
    emit requestViewportUpdate();
}

void ViewerController::stepFrame(int deltaFrames) {
    const double dur = animationDuration();
    if (dur <= 1e-4) return;
    m_isPlaying = false;
    m_animTimer.stop();
    const double step = static_cast<double>(deltaFrames) / animationFps();
    m_animationTime = std::clamp(m_animationTime + step, 0.0, dur);
    emit animationChanged();
    emit requestViewportUpdate();
}

void ViewerController::setLoopPointA() {
    const double dur = animationDuration();
    if (dur <= 1e-4) return;
    m_loopStart = std::clamp(m_animationTime, 0.0, dur);
    if (m_loopEnd <= m_loopStart + 1e-4) m_loopEnd = dur;
    m_loopRangeEnabled = (m_loopEnd > m_loopStart + 1e-4);
    emit animationChanged();
}

void ViewerController::setLoopPointB() {
    const double dur = animationDuration();
    if (dur <= 1e-4) return;
    m_loopEnd = std::clamp(m_animationTime, 0.0, dur);
    if (m_loopEnd <= m_loopStart + 1e-4) m_loopStart = 0.0;
    m_loopRangeEnabled = (m_loopEnd > m_loopStart + 1e-4);
    emit animationChanged();
}

void ViewerController::clearLoopRange() {
    m_loopRangeEnabled = false;
    m_loopStart = 0.0;
    m_loopEnd = animationDuration();
    emit animationChanged();
}

int ViewerController::currentFrame() const {
    return static_cast<int>(std::llround(m_animationTime * animationFps()));
}

int ViewerController::totalFrames() const {
    return static_cast<int>(std::llround(animationDuration() * animationFps()));
}

void ViewerController::onAnimationTick() {
    const double dur = animationDuration();
    if (!m_isPlaying || dur <= 1e-4) {
        m_isPlaying = false;
        m_animTimer.stop();
        emit animationChanged();
        return;
    }
    // Ticks arrive late under a heavy scene, so advance by the time that passed.
    const double elapsedSec = std::min(static_cast<double>(m_animClock.restart()) / 1000.0, 0.1);
    if (m_scrubbing) return;
    bool stopped = false;
    m_animationTime = advanceAnimationTime(
        m_animationTime,
        elapsedSec * m_playbackSpeed,
        dur,
        m_loopPlayback,
        m_loopRangeEnabled,
        m_loopStart,
        m_loopEnd,
        stopped);
    if (stopped) {
        m_isPlaying = false;
        m_animTimer.stop();
    }
    emit animationChanged();
    emit requestViewportUpdate();
}

QString ViewerController::coreVersion() const {
    return QString::fromStdString(pv::CoreBridge::version());
}

QString ViewerController::modelName() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? QString::fromStdString(m_activeModel->fileName) : QString();
}

QString ViewerController::modelPath() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? QString::fromStdString(m_activeModel->filePath) : QString();
}

bool ViewerController::hasModelFile() const {
    const QString path = modelPath();
    return !path.isEmpty() && QFileInfo(path).isAbsolute();
}

QString ViewerController::siblingModelPath(const QString& currentPath, int step) {
    if (currentPath.isEmpty() || step == 0) return {};
    const QFileInfo current(currentPath);
    const QDir dir = current.absoluteDir();
    QStringList names = dir.entryList(pv::formats::wildcards(), QDir::Files);
    // The current file keeps its place in the order even if it has since been removed.
    const bool present = names.contains(current.fileName(), Qt::CaseInsensitive);
    if (!present) names.append(current.fileName());

    QCollator order;
    order.setNumericMode(true);
    order.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(names.begin(), names.end(), order);

    qsizetype index = 0;
    while (index < names.size() && names[index].compare(current.fileName(), Qt::CaseInsensitive) != 0) ++index;
    if (!present) {
        names.removeAt(index);
        if (step > 0) --index;
    }
    if (names.isEmpty() || (present && names.size() == 1)) return {};

    const qsizetype count = names.size();
    const qsizetype next = ((index + step) % count + count) % count;
    return QDir::toNativeSeparators(dir.absoluteFilePath(names[next]));
}

void ViewerController::reloadModel() {
    if (hasModelFile()) openModel(modelPath());
}

void ViewerController::openSibling(int step) {
    if (!hasModelFile()) return;
    const QString next = siblingModelPath(m_requestedPath.isEmpty() ? modelPath() : m_requestedPath, step);
    if (!next.isEmpty()) openModel(next);
}

void ViewerController::showInFileManager() {
    if (!hasModelFile()) return;
    const QString path = QDir::toNativeSeparators(modelPath());
    if (!QProcess::startDetached(QStringLiteral("explorer.exe"), {QStringLiteral("/select,"), path})) {
        m_errorMessage = QStringLiteral("Could not open File Explorer.");
        emit errorChanged();
    }
}

void ViewerController::copyModelPath() {
    if (!hasModelFile()) return;
    if (QClipboard* cb = QGuiApplication::clipboard()) {
        cb->setText(QDir::toNativeSeparators(modelPath()));
        m_statusMessage = QStringLiteral("Copied file path.");
        emit statusChanged();
    }
}

QString ViewerController::formatLabel() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? QString::fromStdString(m_activeModel->formatLabel) : QStringLiteral("—");
}

QString ViewerController::fileSizeFormatted() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel) return QStringLiteral("—");
    return QString::fromStdString(pv::CoreBridge::formatBytes(m_activeModel->fileSizeBytes));
}

qulonglong ViewerController::vertexCount() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? static_cast<qulonglong>(m_activeModel->stats.vertexCount) : 0;
}

qulonglong ViewerController::triangleCount() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? static_cast<qulonglong>(m_activeModel->stats.triangleCount) : 0;
}

int ViewerController::meshCount() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? static_cast<int>(m_activeModel->stats.meshCount) : 0;
}

int ViewerController::materialCount() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? static_cast<int>(m_activeModel->stats.materialCount) : 0;
}

int ViewerController::textureCount() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel ? static_cast<int>(m_activeModel->stats.textureCount) : 0;
}

QString ViewerController::boundsMinText() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || !m_activeModel->bounds.valid()) return QStringLiteral("—");
    return formatBoundsVec(m_activeModel->bounds.min, m_unitSystem);
}

QString ViewerController::boundsMaxText() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || !m_activeModel->bounds.valid()) return QStringLiteral("—");
    return formatBoundsVec(m_activeModel->bounds.max, m_unitSystem);
}

QString ViewerController::dimensionsText() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || !m_activeModel->bounds.valid()) return QStringLiteral("—");
    return formatDimensions(m_activeModel->bounds.size(), m_unitSystem);
}

QStringList ViewerController::warnings() const {
    QMutexLocker lock(&m_mutex);
    QStringList out;
    if (m_activeModel) {
        for (const auto& w : m_activeModel->warnings) {
            out.append(QString::fromStdString(w));
        }
    }
    return out;
}

QStringList ViewerController::recentFiles() const {
    QStringList out;
    for (const auto& s : pv::CoreBridge::recentFiles()) {
        out.append(QString::fromStdString(s));
    }
    return out;
}

QStringList ViewerController::textureSummaries() const {
    QMutexLocker lock(&m_mutex);
    QStringList out;
    if (m_activeModel) {
        for (const auto& t : m_activeModel->textures) {
            out.append(QString("%1 (%2×%3)")
                           .arg(QString::fromStdString(t.name))
                           .arg(t.width)
                           .arg(t.height));
        }
    }
    return out;
}

void ViewerController::setShadingMode(int mode) {
    if (m_shadingMode == mode) return;
    m_shadingMode = mode;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setWireframeOverlay(bool enabled) {
    if (m_wireframeOverlay == enabled) return;
    m_wireframeOverlay = enabled;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setDebugMode(int mode) {
    const int clamped = std::clamp(mode, 0, 4);
    if (m_debugMode == clamped) return;
    m_debugMode = clamped;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setLightingPreset(int preset) {
    const int clamped = std::clamp(preset, 0, 2);
    if (m_lightingPreset == clamped) return;
    m_lightingPreset = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setExposure(double ev) {
    const double clamped = std::clamp(ev, -2.5, 2.5);
    if (std::abs(m_exposure - clamped) < 1e-4) return;
    m_exposure = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setLightAzimuth(double deg) {
    const double clamped = std::clamp(deg, -180.0, 180.0);
    if (std::abs(m_lightAzimuth - clamped) < 1e-3) return;
    m_lightAzimuth = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setLightElevation(double deg) {
    const double clamped = std::clamp(deg, 5.0, 85.0);
    if (std::abs(m_lightElevation - clamped) < 1e-3) return;
    m_lightElevation = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowGroundShadow(bool show) {
    if (m_showGroundShadow == show) return;
    m_showGroundShadow = show;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowBoundingBox(bool show) {
    if (m_showBoundingBox == show) return;
    m_showBoundingBox = show;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setUnitSystem(int unit) {
    const int clamped = std::clamp(unit, 0, 2);
    if (m_unitSystem == clamped) return;
    m_unitSystem = clamped;
    persistCurrentSettings();
    emit measureChanged();
    emit viewSettingsChanged();
    emit modelChanged();
}

bool ViewerController::hasMorphTargets() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel && m_activeModel->hasMorphTargets();
}

QVariantList ViewerController::morphTargets() const {
    QVariantList list;
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel) return list;
    for (size_t mi = 0; mi < m_activeModel->meshes.size(); ++mi) {
        const auto& mesh = m_activeModel->meshes[mi];
        if (mesh.morphTargets.empty()) continue;
        const std::vector<float> eff = m_activeModel->evaluateMorphWeights(
            static_cast<int>(mi), m_currentAnimationIndex, static_cast<float>(m_animationTime), m_morphOverrides);
        for (size_t ti = 0; ti < mesh.morphTargets.size(); ++ti) {
            QVariantMap row;
            row["meshIndex"] = static_cast<int>(mi);
            row["targetIndex"] = static_cast<int>(ti);
            row["label"] = QString::fromStdString(mesh.morphTargets[ti].name);
            row["weight"] = ti < eff.size() ? static_cast<double>(eff[ti]) : 0.0;
            list.append(row);
        }
    }
    return list;
}

void ViewerController::setMorphWeightOverride(int meshIndex, int targetIndex, double weight) {
    {
        QMutexLocker lock(&m_mutex);
        if (meshIndex < 0 || static_cast<size_t>(meshIndex) >= m_morphOverrides.size()) return;
        auto& ov = m_morphOverrides[static_cast<size_t>(meshIndex)];
        if (targetIndex < 0 || static_cast<size_t>(targetIndex) >= ov.size()) return;
        ov[static_cast<size_t>(targetIndex)] = static_cast<float>(std::clamp(weight, 0.0, 1.0));
    }
    emit morphChanged();
    emit requestViewportUpdate();
}

void ViewerController::resetMorphWeights() {
    {
        QMutexLocker lock(&m_mutex);
        for (auto& ov : m_morphOverrides) {
            std::fill(ov.begin(), ov.end(), std::numeric_limits<float>::quiet_NaN());
        }
    }
    emit morphChanged();
    emit requestViewportUpdate();
}

std::vector<std::vector<float>> ViewerController::morphOverridesSnapshot() const {
    QMutexLocker lock(&m_mutex);
    return m_morphOverrides;
}

void ViewerController::loadEnvironmentHdr(const QString& filePathOrUrl) {
    const QString path = normalizePath(filePathOrUrl).trimmed();
    if (path.isEmpty()) return;

    ++m_envRequest;
    applyEnvironment(pv::ModelLoader::loadHdrEnvironment(path.toUtf8().toStdString()));
}

void ViewerController::loadEnvironmentHdrAsync(const QString& filePathOrUrl) {
    const QString path = normalizePath(filePathOrUrl).trimmed();
    if (path.isEmpty()) return;

    m_envWatched = ++m_envRequest;
    m_statusMessage = QString("Loading %1...").arg(QFileInfo(path).fileName());
    emit statusChanged();
    const std::string utf8Path = path.toUtf8().toStdString();
    m_envWatcher.setFuture(QtConcurrent::run([utf8Path] { return pv::ModelLoader::loadHdrEnvironment(utf8Path); }));
}

void ViewerController::applyEnvironment(const pv::HdrLoadResult& res) {
    if (!res.ok || !res.env) {
        m_errorMessage = QString::fromStdString(res.error.empty() ? "Failed to load HDR environment map." : res.error);
        emit errorChanged();
        return;
    }

    {
        QMutexLocker lock(&m_mutex);
        m_activeEnv = res.env;
        m_envRevision++;
    }
    m_statusMessage = QString("Loaded HDR environment: %1 (%2×%3)")
        .arg(QString::fromStdString(res.env->fileName))
        .arg(res.env->width)
        .arg(res.env->height);
    emit lightingChanged();
    emit statusChanged();
    emit requestViewportUpdate();
}

void ViewerController::clearEnvironmentHdr() {
    ++m_envRequest; // a load still running must not bring the environment back
    bool hadEnv = false;
    {
        QMutexLocker lock(&m_mutex);
        if (m_activeEnv) {
            m_activeEnv.reset();
            m_envRevision++;
            hadEnv = true;
        }
    }
    m_showSkybox = false;
    if (hadEnv) {
        m_statusMessage = QStringLiteral("HDR environment cleared.");
        emit statusChanged();
    }
    emit lightingChanged();
    emit requestViewportUpdate();
}

bool ViewerController::hasEnvironment() const {
    QMutexLocker lock(&m_mutex);
    return m_activeEnv != nullptr;
}

QString ViewerController::environmentName() const {
    QMutexLocker lock(&m_mutex);
    return m_activeEnv ? QString::fromStdString(m_activeEnv->fileName) : QStringLiteral("Studio Rig");
}

void ViewerController::setEnvIntensity(double intensity) {
    const double clamped = std::clamp(intensity, 0.0, 3.0);
    if (std::abs(m_envIntensity - clamped) < 1e-4) return;
    m_envIntensity = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setEnvRotation(double deg) {
    const double clamped = std::clamp(deg, 0.0, 360.0);
    if (std::abs(m_envRotation - clamped) < 1e-3) return;
    m_envRotation = clamped;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowSkybox(bool show) {
    if (m_showSkybox == show) return;
    m_showSkybox = show;
    emit lightingChanged();
    emit requestViewportUpdate();
}

void ViewerController::setBackgroundPreset(int preset) {
    const int clamped = std::clamp(preset, 0, 3);
    if (m_backgroundPreset == clamped) return;
    m_backgroundPreset = clamped;
    persistCurrentSettings();
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowGrid(bool show) {
    if (m_showGrid == show) return;
    m_showGrid = show;
    persistCurrentSettings();
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowAxes(bool show) {
    if (m_showAxes == show) return;
    m_showAxes = show;
    persistCurrentSettings();
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setInspectorOpen(bool open) {
    if (m_inspectorOpen == open) return;
    m_inspectorOpen = open;
    persistCurrentSettings();
    emit uiSettingsChanged();
}

void ViewerController::setActiveTheme(const QString& themeId) {
    const QString cleaned = themeId.trimmed();
    if (cleaned.isEmpty() || m_activeTheme == cleaned) return;
    m_activeTheme = cleaned;
    persistCurrentSettings();
    emit uiSettingsChanged();
}

void ViewerController::setFontScale(double scale) {
    const double clamped = std::clamp(scale, 0.8, 1.5);
    if (qFuzzyCompare(m_fontScale, clamped)) return;
    m_fontScale = clamped;
    persistCurrentSettings();
    emit uiSettingsChanged();
}

void ViewerController::setTurntableEnabled(bool enabled) {
    if (m_turntableEnabled == enabled) return;
    m_turntableEnabled = enabled;
    syncTurntableTimer();
    emit turntableChanged();
}

void ViewerController::setTurntableSpeed(double degPerSec) {
    const double clamped = std::clamp(degPerSec, 5.0, 120.0);
    if (std::abs(m_turntableSpeed - clamped) < 1e-3) return;
    m_turntableSpeed = clamped;
    emit turntableChanged();
}

double ViewerController::cameraYaw() const {
    QMutexLocker lock(&m_mutex);
    return static_cast<double>(m_camera.yawDegrees());
}

double ViewerController::cameraPitch() const {
    QMutexLocker lock(&m_mutex);
    return static_cast<double>(m_camera.pitchDegrees());
}

void ViewerController::setOrthographic(bool ortho) {
    bool changed = false;
    {
        QMutexLocker lock(&m_mutex);
        if (m_camera.isOrthographic() != ortho) {
            m_camera.setOrthographic(ortho);
            changed = true;
        }
    }
    if (changed) {
        emit viewSettingsChanged();
        emit requestViewportUpdate();
    }
}

bool ViewerController::hasAnimations() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel && !m_activeModel->animations.empty();
}

QStringList ViewerController::animationNames() const {
    QMutexLocker lock(&m_mutex);
    QStringList out;
    if (m_activeModel) {
        for (const auto& clip : m_activeModel->animations) {
            out.append(QString::fromStdString(clip.name));
        }
    }
    return out;
}

void ViewerController::setCurrentAnimationIndex(int index) {
    if (m_currentAnimationIndex == index) return;
    m_currentAnimationIndex = std::max(0, index);
    m_animationTime = 0.0;
    m_loopRangeEnabled = false;
    m_loopStart = 0.0;
    m_loopEnd = animationDuration();
    emit animationChanged();
    emit morphChanged();
    emit requestViewportUpdate();
}

void ViewerController::setLoopPlayback(bool loop) {
    if (m_loopPlayback == loop) return;
    m_loopPlayback = loop;
    emit animationChanged();
}

void ViewerController::setPlaybackSpeed(double speed) {
    const double clamped = std::clamp(speed, 0.1, 4.0);
    if (std::abs(m_playbackSpeed - clamped) < 1e-4) return;
    m_playbackSpeed = clamped;
    emit animationChanged();
}

void ViewerController::setAnimationTime(double t) {
    const double clamped = std::clamp(t, 0.0, std::max(animationDuration(), 0.0));
    if (std::abs(m_animationTime - clamped) < 1e-4) return;
    m_animationTime = clamped;
    emit animationChanged();
    emit morphChanged();
    emit requestViewportUpdate();
}

double ViewerController::animationDuration() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || m_activeModel->animations.empty()) return 0.0;
    const size_t idx = std::min(static_cast<size_t>(std::max(0, m_currentAnimationIndex)), m_activeModel->animations.size() - 1);
    return static_cast<double>(m_activeModel->animations[idx].duration);
}

pv::OrbitCamera ViewerController::cameraSnapshot() const {
    QMutexLocker lock(&m_mutex);
    return m_camera;
}

std::shared_ptr<pv::SceneModel> ViewerController::activeModelShared() const {
    QMutexLocker lock(&m_mutex);
    return m_activeModel;
}

std::shared_ptr<pv::EnvironmentMap> ViewerController::activeEnvironmentShared() const {
    QMutexLocker lock(&m_mutex);
    return m_activeEnv;
}
