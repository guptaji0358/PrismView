#include "ViewportItem.h"
#include "Renderer.h"
#include "ViewerController.h"

#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QDebug>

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
        m_hiddenNodes = ctrl->hiddenNodeMask();
        m_animationIndex = ctrl->currentAnimationIndex();
        m_animationTime = ctrl->animationTime();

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
            m_animationTime);
    }

private:
    pv::Renderer m_renderer;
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
    std::vector<bool> m_hiddenNodes;
    int m_animationIndex = 0;
    float m_animationTime = 0.0f;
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
    }
    emit controllerChanged();
    update();
}
