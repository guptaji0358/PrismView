#include "ViewportItem.h"
#include "Accumulator.h"
#include "Renderer.h"
#include "ViewerController.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QMetaObject>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QPointer>

namespace {

class ViewportFboRenderer : public QQuickFramebufferObject::Renderer {
public:
    ViewportFboRenderer() = default;
    ~ViewportFboRenderer() override {
        m_accumulator.shutdown();
        m_renderer.shutdown();
    }

    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::CombinedDepthStencil);
        format.setSamples(4);
        auto* msaaFbo = new QOpenGLFramebufferObject(size, format);
        if (msaaFbo->isValid()) {
            return msaaFbo;
        }
        // Intel UHD / driver paths may reject multisampled FBOs; fall back to single-sample.
        qWarning() << "4x MSAA framebuffer unavailable; falling back to 1x.";
        delete msaaFbo;
        format.setSamples(0);
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject* item) override {
        auto* vp = static_cast<ViewportItem*>(item);
        m_item = vp;
        m_sample = 0; // Something changed: start the sample set again.
        ViewerController* ctrl = vp->controller();
        if (!ctrl) {
            m_hasModel = false;
            return;
        }
        m_camera = ctrl->cameraSnapshot();
        m_settings.shadingMode = static_cast<pv::ShadingMode>(ctrl->shadingMode());
        m_settings.bgPreset = static_cast<pv::BackgroundPreset>(ctrl->backgroundPreset());
        m_settings.debugMode = static_cast<pv::DebugMode>(ctrl->debugMode());
        m_settings.lightingPreset = static_cast<pv::LightingPreset>(ctrl->lightingPreset());
        m_settings.exposureEv = static_cast<float>(ctrl->exposure());
        m_settings.lightAzimuthDeg = static_cast<float>(ctrl->lightAzimuth());
        m_settings.lightElevationDeg = static_cast<float>(ctrl->lightElevation());
        m_settings.showGrid = ctrl->showGrid();
        m_settings.showAxes = ctrl->showAxes();
        m_settings.wireframeOverlay = ctrl->wireframeOverlay();
        m_settings.showGroundShadow = ctrl->showGroundShadow();
        m_settings.showBoundingBox = ctrl->showBoundingBox();
        m_settings.envIntensity = static_cast<float>(ctrl->envIntensity());
        m_settings.envRotationDeg = static_cast<float>(ctrl->envRotation());
        m_settings.showSkybox = ctrl->showSkybox();
        m_settings.clip = ctrl->sectionClip();
        m_hiddenNodes = ctrl->hiddenNodeMask();
        m_morphOverrides = ctrl->morphOverridesSnapshot();
        m_animationIndex = ctrl->currentAnimationIndex();
        m_animationTime = ctrl->animationTime();

        const ViewportItem::CaptureRequest req = vp->takePendingCapture();
        if (req.pending) {
            m_pendingCapture = req;
        }

        const uint64_t sceneRev = ctrl->sceneRevision();
        if (sceneRev != m_syncedRevision) {
            m_syncedRevision = sceneRev;
            m_pendingScene = ctrl->activeModelShared();
            m_sceneDirty = true;
        }

        const uint64_t envRev = ctrl->environmentRevision();
        if (envRev != m_syncedEnvRevision) {
            m_syncedEnvRevision = envRev;
            m_pendingEnv = ctrl->activeEnvironmentShared();
            m_envDirty = true;
        }
        m_hasModel = (m_pendingScene != nullptr);
    }

    void render() override {
        if (!m_initialized) {
            m_initialized = m_renderer.initialize();
            m_canAccumulate = m_initialized && m_accumulator.initialize();
        }
        if (!m_initialized) return;

        if (m_sceneDirty) {
            if (m_pendingScene) {
                QElapsedTimer uploadTimer;
                uploadTimer.start();
                m_renderer.uploadScene(m_pendingScene);
                if (m_telemetry) {
                    const double uploadMs = static_cast<double>(uploadTimer.nsecsElapsed()) * 1e-6;
                    qInfo().noquote() << QStringLiteral("[telemetry] scene upload ms=%1 textures=%2 cpuBytes=%3 gpuBytes=%4")
                                             .arg(uploadMs, 0, 'f', 2)
                                             .arg(m_pendingScene->textures.size())
                                             .arg(m_pendingScene->stats.estimatedCpuMemoryBytes)
                                             .arg(m_renderer.estimatedGpuMemoryBytes());
                    m_framesSinceUpload = 0;
                }
            } else {
                m_renderer.releaseScene();
            }
            m_sceneDirty = false;
        }

        if (m_envDirty) {
            if (m_pendingEnv) {
                m_renderer.uploadEnvironment(*m_pendingEnv);
            } else {
                m_renderer.releaseEnvironment();
            }
            m_envDirty = false;
        }

        if (m_renderer.hasPendingUploads()) {
            QElapsedTimer chunkTimer;
            chunkTimer.start();
            m_renderer.uploadPendingResources(pv::Renderer::kTextureUploadsPerFrame,
                                              pv::Renderer::kMeshUploadBytesPerFrame);
            if (m_telemetry) {
                qInfo().noquote() << QStringLiteral("[telemetry] upload chunk ms=%1 pending=%2")
                                         .arg(static_cast<double>(chunkTimer.nsecsElapsed()) * 1e-6, 0, 'f', 2)
                                         .arg(m_renderer.hasPendingUploads() ? 1 : 0);
            }
            if (m_renderer.hasPendingUploads() && m_item) {
                // Keep frames coming until every mesh and texture is resident.
                QPointer<ViewportItem> target = m_item;
                QMetaObject::invokeMethod(
                    target.data(),
                    [target]() {
                        if (target) target->update();
                    },
                    Qt::QueuedConnection);
            }
        }

        const QSize sz = framebufferObject()->size();
        const GLuint target = framebufferObject()->handle();
        const auto drawFrame = [&](bool transparentBg, int sample) {
            pv::RenderSettings s = m_settings;
            s.transparentBg = transparentBg;
            s.sampleIndex = sample;
            pv::Accumulator::jitter(sample, sz.width(), sz.height(), s.jitterNdcX, s.jitterNdcY);
            m_renderer.render(
                sz.width(),
                sz.height(),
                m_camera,
                m_pendingScene.get(),
                s,
                m_hiddenNodes,
                m_animationIndex,
                m_animationTime,
                m_morphOverrides);
        };

        if (m_pendingCapture.pending) {
            const ViewportItem::CaptureRequest req = m_pendingCapture;
            m_pendingCapture = ViewportItem::CaptureRequest{};

            // A screenshot gets the full sample set before it is read back.
            drawFrame(req.transparentBg, 0);
            if (m_canAccumulate) {
                m_accumulator.begin(target, sz.width(), sz.height());
                for (int i = 1; i < pv::Accumulator::kSamples; ++i) {
                    drawFrame(req.transparentBg, i);
                    m_accumulator.add(target, i);
                }
            }
            m_sample = pv::Accumulator::kSamples;
            QImage captured = framebufferObject()->toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
            if (req.transparentBg) {
                // Re-render opaque backdrop immediately so the live viewport never flashes.
                drawFrame(false, 0);
                m_sample = 1;
                update();
            }

            if (m_item) {
                QPointer<ViewportItem> target = m_item;
                QMetaObject::invokeMethod(
                    target.data(),
                    [target, captured, req]() {
                        if (target) {
                            target->deliverCapturedImage(captured, req.savePath, req.copyToClipboard);
                        }
                    },
                    Qt::QueuedConnection);
            }
            return;
        }

        if (m_sample < pv::Accumulator::kSamples) {
            if (m_sample == 0) {
                drawFrame(false, 0);
            } else {
                // The framebuffer still holds sample 0 when the second one starts.
                if (m_sample == 1) m_accumulator.begin(target, sz.width(), sz.height());
                drawFrame(false, m_sample);
                m_accumulator.add(target, m_sample);
            }
            // Uploads change the picture, so sampling waits until they finish.
            if (m_canAccumulate && !m_renderer.hasPendingUploads()) {
                if (++m_sample < pv::Accumulator::kSamples) update();
            } else {
                m_sample = 0;
            }
        }

        if (m_telemetry && m_framesSinceUpload >= 0 && m_framesSinceUpload < kTelemetryFrameWindow) {
            qInfo().noquote() << QStringLiteral("[telemetry] frame=%1 ms=%2 gpuMeshes=%3 pending=%4")
                                     .arg(m_framesSinceUpload)
                                     .arg(m_renderer.lastFrameMs(), 0, 'f', 2)
                                     .arg(m_renderer.uploadedMeshCount())
                                     .arg(m_renderer.hasPendingUploads() ? 1 : 0);
            ++m_framesSinceUpload;
        }
    }

private:
    static constexpr int kTelemetryFrameWindow = 120;
    const bool m_telemetry = qEnvironmentVariableIsSet("PV_TELEMETRY");
    int m_framesSinceUpload = -1;
    pv::Renderer m_renderer;
    pv::Accumulator m_accumulator;
    bool m_canAccumulate = false;
    int m_sample = 0;
    QPointer<ViewportItem> m_item;
    bool m_initialized = false;
    bool m_sceneDirty = false;
    bool m_envDirty = false;
    bool m_hasModel = false;
    uint64_t m_syncedRevision = 0;
    uint64_t m_syncedEnvRevision = 0;

    std::shared_ptr<pv::SceneModel> m_pendingScene;
    std::shared_ptr<pv::EnvironmentMap> m_pendingEnv;
    pv::OrbitCamera m_camera;
    pv::RenderSettings m_settings;
    std::vector<bool> m_hiddenNodes;
    std::vector<std::vector<float>> m_morphOverrides;
    int m_animationIndex = 0;
    float m_animationTime = 0.0f;
    ViewportItem::CaptureRequest m_pendingCapture;
};

} // namespace

ViewportItem::ViewportItem(QQuickItem* parent)
    : QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
    setFlag(ItemHasContents, true);
}

QQuickFramebufferObject::Renderer* ViewportItem::createRenderer() const {
    return new ViewportFboRenderer();
}

void ViewportItem::setController(ViewerController* ctrl) {
    if (m_controller == ctrl) return;
    if (m_controller) {
        disconnect(m_controller, nullptr, this, nullptr);
    }
    m_controller = ctrl;
    if (m_controller) {
        connect(m_controller, &ViewerController::requestViewportUpdate, this, &QQuickItem::update);
        connect(m_controller, &ViewerController::screenshotRequested, this, &ViewportItem::onScreenshotRequested);
    }
    emit controllerChanged();
    update();
}

ViewportItem::CaptureRequest ViewportItem::takePendingCapture() {
    QMutexLocker lock(&m_captureMutex);
    const CaptureRequest req = m_pendingCapture;
    m_pendingCapture = CaptureRequest{};
    return req;
}

void ViewportItem::onScreenshotRequested(const QString& savePath, bool copyToClipboard, bool transparentBg) {
    {
        QMutexLocker lock(&m_captureMutex);
        m_pendingCapture.pending = true;
        m_pendingCapture.savePath = savePath;
        m_pendingCapture.copyToClipboard = copyToClipboard;
        m_pendingCapture.transparentBg = transparentBg;
    }
    update();
}

void ViewportItem::deliverCapturedImage(const QImage& img, const QString& savePath, bool copyToClipboard) {
    if (m_controller) {
        m_controller->handleCapturedImage(img, savePath, copyToClipboard);
    }
}
