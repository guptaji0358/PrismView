#pragma once

#include "ModelLoader.h"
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

enum class DebugMode {
    None = 0,
    Normals = 1,
    Roughness = 2,
    Metallic = 3,
    UvChecker = 4
};

enum class LightingPreset {
    Neutral = 0,
    Rim = 1,
    HardKey = 2
};

struct LightingRig {
    Vec3 keyDir;
    Vec3 keyColor;
    Vec3 fillDir;
    Vec3 fillColor;
    Vec3 rimDir;
    Vec3 rimColor;
    Vec3 skyColor;
    Vec3 groundColor;
    float ambientScale = 1.0f;
};

LightingRig evaluateLightingRig(LightingPreset preset, float azimuthDeg, float elevationDeg);

struct RenderSettings {
    ShadingMode shadingMode = ShadingMode::MaterialPreview;
    BackgroundPreset bgPreset = BackgroundPreset::DarkStudio;
    DebugMode debugMode = DebugMode::None;
    LightingPreset lightingPreset = LightingPreset::Neutral;
    float exposureEv = 0.0f;
    float lightAzimuthDeg = 35.0f;
    float lightElevationDeg = 48.0f;
    bool showGrid = true;
    bool showAxes = true;
    bool wireframeOverlay = false;
    bool showGroundShadow = true;
    bool showBoundingBox = false;
    bool transparentBg = false;
    float envIntensity = 1.0f;
    float envRotationDeg = 0.0f;
    bool showSkybox = false;
};

class Renderer : protected QOpenGLFunctions_3_3_Core {
public:
    Renderer() = default;
    ~Renderer();

    bool initialize();
    void shutdown();

    void uploadScene(const SceneModel& model);
    void releaseScene();

    void uploadEnvironment(const EnvironmentMap& env);
    void releaseEnvironment();
    bool hasEnvironment() const { return m_envTexture != 0; }

    void render(
        int width,
        int height,
        const OrbitCamera& camera,
        const SceneModel* model,
        const RenderSettings& settings,
        const std::vector<bool>& hiddenNodes,
        int animationIndex,
        float animationTimeSec,
        const std::vector<std::vector<float>>& morphOverrides = {});

    size_t uploadedMeshCount() const { return m_gpuMeshes.size(); }
    size_t uploadedTextureCount() const { return m_gpuTextures.size(); }

private:
    struct GpuMesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei indexCount = 0;
        int meshIndex = -1;
        int materialIndex = 0;
        int nodeIndex = -1;
        int skinIndex = -1;
        bool hasMorphs = false;
        std::vector<float> lastMorphWeights;
    };

    bool buildShaders();
    void buildGridAndAxes();
    void buildAuxGeometry();
    void clearBackground(BackgroundPreset preset, bool transparentBg);
    void renderSkybox(const OrbitCamera& camera, float aspect, float envRotRad, float envIntensity, float exposureEv);
    void renderGroundShadow(const Mat4& viewProj, const AABB& bounds, const LightingRig& rig, BackgroundPreset bgPreset);
    void renderBoundingBox(const QMatrix4x4& viewProj, const AABB& bounds);

    bool m_initialized = false;
    std::unique_ptr<QOpenGLShaderProgram> m_pbrShader;
    std::unique_ptr<QOpenGLShaderProgram> m_lineShader;
    std::unique_ptr<QOpenGLShaderProgram> m_shadowShader;
    std::unique_ptr<QOpenGLShaderProgram> m_skyboxShader;

    std::vector<GpuMesh> m_gpuMeshes;
    std::vector<GLuint> m_gpuTextures;

    GLuint m_envTexture = 0;
    float m_envMaxLod = 0.0f;

    GLuint m_gridVao = 0;
    GLuint m_gridVbo = 0;
    GLsizei m_gridVertexCount = 0;

    GLuint m_axesVao = 0;
    GLuint m_axesVbo = 0;

    GLuint m_quadVao = 0;
    GLuint m_quadVbo = 0;

    GLuint m_bboxVao = 0;
    GLuint m_bboxVbo = 0;

    GLuint m_emptyVao = 0;
};

} // namespace pv
