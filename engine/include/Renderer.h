#pragma once

#include "OrbitCamera.h"
#include "SceneData.h"

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <memory>
#include <vector>

namespace pv {

enum class ShadingMode {
    MaterialPreview = 0,
    Solid = 1,
    Wireframe = 2
};

enum class BackgroundPreset {
    DarkStudio = 0,
    Slate = 1,
    Midnight = 2,
    LightStudio = 3
};

class Renderer : protected QOpenGLFunctions_3_3_Core {
public:
    Renderer() = default;
    ~Renderer();

    bool initialize();
    void shutdown();

    void uploadScene(const SceneModel& model);
    void releaseScene();

    void render(
        int width,
        int height,
        const OrbitCamera& camera,
        const SceneModel* model,
        ShadingMode shadingMode,
        BackgroundPreset bgPreset,
        bool showGrid,
        bool showAxes,
        const std::vector<bool>& hiddenNodes,
        int animationIndex,
        float animationTimeSec,
        bool wireframeOverlay = false,
        bool transparentBg = false);

    size_t uploadedMeshCount() const { return m_gpuMeshes.size(); }
    size_t uploadedTextureCount() const { return m_gpuTextures.size(); }

private:
    struct GpuMesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei indexCount = 0;
        int materialIndex = 0;
        int nodeIndex = -1;
        int skinIndex = -1;
    };

    bool buildShaders();
    void buildGridAndAxes();
    void clearBackground(BackgroundPreset preset, bool transparentBg);

    bool m_initialized = false;
    std::unique_ptr<QOpenGLShaderProgram> m_pbrShader;
    std::unique_ptr<QOpenGLShaderProgram> m_lineShader;

    std::vector<GpuMesh> m_gpuMeshes;
    std::vector<GLuint> m_gpuTextures;

    GLuint m_gridVao = 0;
    GLuint m_gridVbo = 0;
    GLsizei m_gridVertexCount = 0;

    GLuint m_axesVao = 0;
    GLuint m_axesVbo = 0;
};

} // namespace pv
