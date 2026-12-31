#pragma once

#include "EnvironmentFilter.h"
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
    // Sub-pixel offset of this frame and its number in the still-camera sample set.
    float jitterNdcX = 0.0f;
    float jitterNdcY = 0.0f;
    int sampleIndex = 0;
    Vec4 clip{0.0f, 0.0f, 0.0f, 0.0f}; // cutting plane, see sectionPlane()
};

class Renderer : protected QOpenGLFunctions_3_3_Core {
public:
    Renderer() = default;
    ~Renderer();

    bool initialize();
    void shutdown();

    // uploadScene() only creates GL objects (texture placeholders); meshes and
    // texture pixels are streamed in by uploadPendingResources(), once per frame.
    static constexpr int kTextureUploadsPerFrame = 1;
    static constexpr uint64_t kMeshUploadBytesPerFrame = 4ull * 1024ull * 1024ull;
    void uploadScene(std::shared_ptr<const SceneModel> model);
    void uploadPendingResources(int maxTextures, uint64_t meshBudgetBytes);
    bool hasPendingUploads() const { return m_pendingSource != nullptr; }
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
    uint64_t estimatedGpuMemoryBytes() const { return m_estimatedGpuMemoryBytes; }
    double lastFrameMs() const { return m_lastFrameMs; }
    bool hasShadowMap() const { return m_shadowFbo != 0 && m_shadowDepthTex != 0; }

    static Mat4 computeDirectionalLightMatrix(const AABB& bounds, const Vec3& keyDir);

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

    static constexpr int kJointTexJointsPerRow = 256;
    static constexpr int kJointTexWidth = kJointTexJointsPerRow * 4;

    struct SkinSlice {
        int base = 0;
        int count = 0;
    };

    void updateGpuMemoryEstimate() {
        m_estimatedGpuMemoryBytes = m_meshGpuBytes + m_textureGpuBytes + m_envGpuBytes + m_shadowGpuBytes + m_jointPaletteGpuBytes;
    }

    bool buildShaders();
    void buildGridAndAxes();
    void buildAuxGeometry();
    void buildShadowMap();
    void releaseShadowMap();
    void releaseJointPaletteTexture();
    void uploadSkinPalettes(const SceneModel& model, const std::vector<Mat4>& worldMatrices);
    void renderShadowMap(
        const SceneModel& model,
        const std::vector<Mat4>& worldMatrices,
        const std::vector<bool>& hiddenNodes,
        const Mat4& lightViewProj,
        const Vec4& clip);
    void clearBackground(BackgroundPreset preset, bool transparentBg);
    void renderSkybox(const OrbitCamera& camera, float aspect, const RenderSettings& settings);
    void setupTextureSampling();
    void findColorTextures(const SceneModel& model);
    void renderGroundShadow(const Mat4& viewProj, const AABB& bounds, const LightingRig& rig, BackgroundPreset bgPreset);
    void renderBoundingBox(const QMatrix4x4& viewProj, const AABB& bounds);

    bool m_initialized = false;
    std::unique_ptr<QOpenGLShaderProgram> m_pbrShader;
    std::unique_ptr<QOpenGLShaderProgram> m_lineShader;
    std::unique_ptr<QOpenGLShaderProgram> m_shadowShader;
    std::unique_ptr<QOpenGLShaderProgram> m_shadowDepthShader;
    std::unique_ptr<QOpenGLShaderProgram> m_skyboxShader;

    std::vector<GpuMesh> m_gpuMeshes;
    std::vector<GLuint> m_gpuTextures;
    uint64_t uploadMesh(const SceneModel& model, size_t meshIndex);
    std::shared_ptr<const SceneModel> m_pendingSource;
    size_t m_nextPendingMesh = 0;
    size_t m_nextPendingTexture = 0;

    GLuint m_envTexture = 0;
    EnvironmentFilter m_envFilter;
    float m_maxAnisotropy = 1.0f;
    // True for textures uploaded as sRGB, which the GPU decodes before filtering.
    std::vector<bool> m_textureIsSrgb;

    GLuint m_shadowFbo = 0;
    GLuint m_shadowDepthTex = 0;
    int m_shadowMapSize = 2048;
    // What the shadow map was last drawn from. It does not depend on the camera,
    // so it is redrawn only when the light or the geometry changes.
    bool m_shadowValid = false;
    Mat4 m_shadowLightMat;
    std::vector<Mat4> m_shadowWorldMatrices;
    std::vector<bool> m_shadowHiddenNodes;
    size_t m_shadowMeshCount = 0;
    Vec4 m_shadowClip{0.0f, 0.0f, 0.0f, 0.0f};

    GLuint m_jointPaletteTex = 0;
    int m_jointTexRows = 0;
    int m_maxTextureSize = 1024;
    std::vector<Mat4> m_jointPaletteStaging;
    std::vector<SkinSlice> m_skinSlices;

    uint64_t m_meshGpuBytes = 0;
    uint64_t m_textureGpuBytes = 0;
    uint64_t m_envGpuBytes = 0;
    uint64_t m_shadowGpuBytes = 0;
    uint64_t m_jointPaletteGpuBytes = 0;
    uint64_t m_estimatedGpuMemoryBytes = 0;
    double m_lastFrameMs = 0.0;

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
