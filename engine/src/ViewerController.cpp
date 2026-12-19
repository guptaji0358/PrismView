#include "ViewerController.h"
#include "CoreBridge.h"
#include "ModelLoader.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>

namespace {
QString fmtVec3(const pv::Vec3& v) {
    return QString("%1, %2, %3")
        .arg(v.x, 0, 'f', 2)
        .arg(v.y, 0, 'f', 2)
        .arg(v.z, 0, 'f', 2);
}
} // namespace

ViewerController::ViewerController(QObject* parent)
    : QObject(parent) {
    m_animTimer.setInterval(16);
    connect(&m_animTimer, &QTimer::timeout, this, &ViewerController::onAnimationTick);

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
            emit recentFilesChanged();
        }
        applyLoadedModel(out.model);
    });
}

ViewerController::~ViewerController() {
    pv::CoreBridge::nextGeneration(); // Invalidate any in-flight async load
    if (m_loadWatcher.isRunning()) {
        m_loadWatcher.waitForFinished();
    }
    m_animTimer.stop();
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
            outcome.model = std::shared_ptr<pv::SceneModel>(std::move(res.model));
        }
        return outcome;
    });
    m_loadWatcher.setFuture(future);
}

void ViewerController::loadReferenceCube() {
    pv::CoreBridge::nextGeneration();
    m_isLoading = false;
    m_errorMessage.clear();
    emit loadingChanged();
    emit errorChanged();

    auto cube = std::shared_ptr<pv::SceneModel>(pv::ModelLoader::createProceduralTestCube());
    applyLoadedModel(cube);
}

void ViewerController::applyLoadedModel(std::shared_ptr<pv::SceneModel> model) {
    m_animTimer.stop();
    m_isPlaying = false;
    m_currentAnimationIndex = 0;
    m_animationTime = 0.0;

    {
        QMutexLocker lock(&m_mutex);
        m_activeModel = std::move(model);
        m_hiddenNodes.assign(m_activeModel ? m_activeModel->nodes.size() : 0, false);
        m_sceneRevision++;
        if (m_activeModel) {
            m_camera.fitToBounds(m_activeModel->bounds, m_viewportAspect);
        }
    }

    m_statusMessage = m_activeModel
        ? QString("Loaded %1 (%2 tris)").arg(modelName()).arg(triangleCount())
        : QStringLiteral("Ready.");
    emit modelChanged();
    emit animationChanged();
    emit statusChanged();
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
        row["name"] = QString::fromUtf8(m_activeModel->nodes[n].name.c_str());
        row["hidden"] = n < m_hiddenNodes.size() && m_hiddenNodes[n];
        list.append(row);
    }
    return list;
}

void ViewerController::setNodeHidden(int nodeIndex, bool hidden) {
    if (nodeIndex < 0 || static_cast<size_t>(nodeIndex) >= m_hiddenNodes.size()) return;
    if (m_hiddenNodes[static_cast<size_t>(nodeIndex)] == hidden) return;
    m_hiddenNodes[static_cast<size_t>(nodeIndex)] = hidden;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::showAllNodes() {
    if (std::find(m_hiddenNodes.begin(), m_hiddenNodes.end(), true) == m_hiddenNodes.end()) return;
    std::fill(m_hiddenNodes.begin(), m_hiddenNodes.end(), false);
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::closeModel() {
    pv::CoreBridge::nextGeneration(); // Cancel any pending async load
    m_isLoading = false;
    m_animTimer.stop();
    m_isPlaying = false;
    m_currentAnimationIndex = 0;
    m_animationTime = 0.0;
    m_errorMessage.clear();

    {
        QMutexLocker lock(&m_mutex);
        m_activeModel.reset();
        m_hiddenNodes.clear();
        m_sceneRevision++;
    }

    m_statusMessage = QStringLiteral("Model closed — GPU resources released.");
    emit loadingChanged();
    emit errorChanged();
    emit modelChanged();
    emit animationChanged();
    emit statusChanged();
    emit requestViewportUpdate();
}

void ViewerController::clearError() {
    if (!m_errorMessage.isEmpty()) {
        m_errorMessage.clear();
        emit errorChanged();
    }
}

void ViewerController::orbit(float deltaX, float deltaY) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.orbit(deltaX, deltaY);
    }
    emit requestViewportUpdate();
}

void ViewerController::pan(float deltaX, float deltaY, float viewportHeight) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.pan(deltaX, deltaY, viewportHeight);
    }
    emit requestViewportUpdate();
}

void ViewerController::zoom(float wheelSteps) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.zoom(wheelSteps);
    }
    emit requestViewportUpdate();
}

void ViewerController::resetCamera() {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.reset();
        if (m_activeModel) {
            // Frame using the real viewport aspect, not a hardcoded 16:9.
            m_camera.fitToBounds(m_activeModel->bounds, m_viewportAspect);
        }
    }
    emit requestViewportUpdate();
}

void ViewerController::fitModel(float viewportWidth, float viewportHeight) {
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
    emit requestViewportUpdate();
}

void ViewerController::setCameraPreset(int presetIndex) {
    {
        QMutexLocker lock(&m_mutex);
        m_camera.applyPreset(static_cast<pv::CameraPreset>(presetIndex));
    }
    emit requestViewportUpdate();
}

void ViewerController::togglePlayPause() {
    if (!hasAnimations()) return;
    m_isPlaying = !m_isPlaying;
    if (m_isPlaying) {
        m_animTimer.start();
    } else {
        m_animTimer.stop();
    }
    emit animationChanged();
}

void ViewerController::stopAnimation() {
    m_isPlaying = false;
    m_animTimer.stop();
    m_animationTime = 0.0;
    emit animationChanged();
    emit requestViewportUpdate();
}

void ViewerController::onAnimationTick() {
    const double dur = animationDuration();
    if (!m_isPlaying || dur <= 1e-4) {
        m_isPlaying = false;
        m_animTimer.stop();
        emit animationChanged();
        return;
    }
    m_animationTime += 0.016 * m_playbackSpeed;
    if (m_animationTime >= dur) {
        if (m_loopPlayback) {
            m_animationTime = std::fmod(m_animationTime, dur);
        } else {
            m_animationTime = dur;
            m_isPlaying = false;
            m_animTimer.stop();
        }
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
    return fmtVec3(m_activeModel->bounds.min);
}

QString ViewerController::boundsMaxText() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || !m_activeModel->bounds.valid()) return QStringLiteral("—");
    return fmtVec3(m_activeModel->bounds.max);
}

QString ViewerController::dimensionsText() const {
    QMutexLocker lock(&m_mutex);
    if (!m_activeModel || !m_activeModel->bounds.valid()) return QStringLiteral("—");
    const pv::Vec3 s = m_activeModel->bounds.size();
    return QString("%1 × %2 × %3")
        .arg(s.x, 0, 'f', 2)
        .arg(s.y, 0, 'f', 2)
        .arg(s.z, 0, 'f', 2);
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

void ViewerController::setBackgroundPreset(int preset) {
    if (m_backgroundPreset == preset) return;
    m_backgroundPreset = preset;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowGrid(bool show) {
    if (m_showGrid == show) return;
    m_showGrid = show;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
}

void ViewerController::setShowAxes(bool show) {
    if (m_showAxes == show) return;
    m_showAxes = show;
    emit viewSettingsChanged();
    emit requestViewportUpdate();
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
    emit animationChanged();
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
