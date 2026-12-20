#include "ViewportItem.h"
#include "Renderer.h"
#include "ViewerController.h"

#include <QDebug>
#include <QMetaObject>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QPointer>

namespace {

class ViewportFboRenderer : public QQuickFramebufferObject::Renderer {
public:
    ViewportFboRenderer() = default;
    ~ViewportFboRenderer() override {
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
        ViewerController* ctrl = vp->controller();
        if (!ctrl) {
            m_hasModel = false;
            return;
        }
        m_camera = ctrl->cameraSnapshot();
        m_shadingMode = static_cast<pv::ShadingMode>(ctrl->shadingMode());
        m_bgPreset = static_cast<pv::BackgroundPreset>(ctrl->backgroundPreset());
        m_showGrid = ctrl->showGrid();
        m_showAxes = ctrl->showAxes();
        m_wireframeOverlay = ctrl->wireframeOverlay();
        m_hiddenNodes = ctrl->hiddenNodeMask();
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
        m_hasModel = (m_pendingScene != nullptr);
    }

    void render() override {
        if (!m_initialized) {
            m_initialized = m_renderer.initialize();
        }
        if (!m_initialized) return;

        if (m_sceneDirty) {
            if (m_pendingScene) {
                m_renderer.uploadScene(*m_pendingScene);
            } else {
                m_renderer.releaseScene();
            }
            m_sceneDirty = false;
        }

        const QSize sz = framebufferObject()->size();
        const auto drawFrame = [&](bool transparentBg) {
            m_renderer.render(
                sz.width(),
                sz.height(),
                m_camera,
                m_pendingScene.get(),
                m_shadingMode,
                m_bgPreset,
                m_showGrid,
                m_showAxes,
                m_hiddenNodes,
                m_animationIndex,
                m_animationTime,
                m_wireframeOverlay,
                transparentBg);
        };

        if (m_pendingCapture.pending) {
            const ViewportItem::CaptureRequest req = m_pendingCapture;
            m_pendingCapture = ViewportItem::CaptureRequest{};

            drawFrame(req.transparentBg);
            QImage captured = framebufferObject()->toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
            if (req.transparentBg) {
                // Re-render opaque backdrop immediately so the live viewport never flashes.
                drawFrame(false);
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

        drawFrame(false);
    }

private:
    pv::Renderer m_renderer;
    QPointer<ViewportItem> m_item;
    bool m_initialized = false;
    bool m_sceneDirty = false;
    bool m_hasModel = false;
    uint64_t m_syncedRevision = 0;

    std::shared_ptr<pv::SceneModel> m_pendingScene;
    pv::OrbitCamera m_camera;
    pv::ShadingMode m_shadingMode = pv::ShadingMode::MaterialPreview;
    pv::BackgroundPreset m_bgPreset = pv::BackgroundPreset::DarkStudio;
    bool m_showGrid = true;
    bool m_showAxes = true;
    bool m_wireframeOverlay = false;
    std::vector<bool> m_hiddenNodes;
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
