#include "Renderer.h"
#include "pv_theme_tokens.h"

#include <QDebug>
#include <QMatrix4x4>
#include <QVector3D>
#include <QVector4D>
#include <algorithm>
#include <cmath>

namespace pv {

namespace {

const char* kPbrVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in ivec4 aJoints;
layout(location = 4) in vec4 aWeights;

uniform mat4 uJoints[64];   // skin palette: jointWorld * inverseBind (mesh space)
uniform int uSkinned;

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vUv;

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    vec3 localNormal = aNormal;
    if (uSkinned != 0) {
        mat4 skin = aWeights.x * uJoints[aJoints.x] + aWeights.y * uJoints[aJoints.y]
                  + aWeights.z * uJoints[aJoints.z] + aWeights.w * uJoints[aJoints.w];
        localPos = skin * localPos;
        localNormal = mat3(skin) * aNormal;
    }
    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    // Guard against singular model matrices (e.g. zero scale), where inverse() yields NaN/Inf.
    mat3 m3 = mat3(uModel);
    float det = determinant(m3);
    mat3 normalMat = (abs(det) > 1e-12) ? transpose(inverse(m3)) : m3;
    vec3 nWorld = normalMat * localNormal;
    float nLen = length(nWorld);
    vWorldNormal = (nLen > 1e-12) ? nWorld / nLen : vec3(0.0, 1.0, 0.0);
    vUv = aUv;
    gl_Position = uViewProj * worldPos;
}
)";

const char* kPbrFragmentShader = R"(
#version 330 core
in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vUv;

out vec4 FragColor;

uniform vec3 uCamPos;
uniform vec4 uBaseColorFactor;
uniform float uMetallicFactor;
uniform float uRoughnessFactor;
uniform vec3 uEmissiveFactor;

uniform int uHasBaseColorTex;
uniform sampler2D uBaseColorTex;
uniform int uHasNormalTex;
uniform sampler2D uNormalTex;
uniform int uHasMetalRoughTex;
uniform sampler2D uMetalRoughTex;

uniform int uShadingMode; // 0 = MaterialPreview, 1 = Solid, 2 = Wireframe, 3 = WireframeOverlay
uniform vec4 uWireOverlayColor;
uniform int uAlphaMode;   // glTF alphaMode: 0 = Opaque, 1 = Mask, 2 = Blend
uniform float uAlphaCutoff;

const float PI = 3.14159265359;

// Cotangent-frame normal mapping. P must be the fragment's WORLD position so that
// dFdx/dFdy yield the surface-space derivatives needed for the TBN basis.
vec3 perturbNormal(vec3 N, vec3 P, vec2 uv) {
    vec3 mapN = texture(uNormalTex, uv).xyz * 2.0 - 1.0;
    // Screen-space derivatives of world position and UV give the surface tangent directions.
    vec3 dp1 = dFdx(P);
    vec3 dp2 = dFdy(P);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
    float invMax = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-16));
    mat3 TBN = mat3(T * invMax, B * invMax, N);
    vec3 result = TBN * mapN;
    float rLen = length(result);
    return (rLen > 1e-8) ? result / rLen : N;
}

float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 0.0001);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 evalDirLight(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo, float metallic, float roughness, vec3 F0) {
    vec3 H = normalize(V + L);
    float NDF = distributionGGX(N, H, roughness);
    float G = geometrySmith(N, V, L, roughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);
    vec3 numerator = NDF * G * F;
    float denom = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
    vec3 specular = numerator / denom;
    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    float NdotL = max(dot(N, L), 0.0);
    return (kD * albedo / PI + specular) * radiance * NdotL;
}

void main() {
    if (uShadingMode == 2) {
        FragColor = vec4(0.32, 0.72, 1.0, 1.0);
        return;
    }
    if (uShadingMode == 3) {
        FragColor = uWireOverlayColor;
        return;
    }

    vec3 N = normalize(vWorldNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCamPos - vWorldPos);

    if (uShadingMode == 1) {
        // Clean clay/solid shading for inspection
        vec3 keyDir = normalize(vec3(0.55, 0.80, 0.65));
        vec3 fillDir = normalize(vec3(-0.65, 0.25, -0.50));
        float keyDiff = max(dot(N, keyDir), 0.0);
        float fillDiff = max(dot(N, fillDir), 0.0);
        float hemi = N.y * 0.5 + 0.5;
        vec3 base = vec3(0.68, 0.72, 0.78);
        vec3 color = base * (mix(0.20, 0.36, hemi) + keyDiff * 0.68 + fillDiff * 0.28);
        FragColor = vec4(color, 1.0);
        return;
    }

    vec4 baseSample = uBaseColorFactor;
    if (uHasBaseColorTex != 0) {
        vec4 tex = texture(uBaseColorTex, vUv);
        baseSample *= vec4(pow(tex.rgb, vec3(2.2)), tex.a);
    }

    float metallic = clamp(uMetallicFactor, 0.0, 1.0);
    float roughness = clamp(uRoughnessFactor, 0.04, 1.0);
    if (uHasMetalRoughTex != 0) {
        vec4 mr = texture(uMetalRoughTex, vUv);
        roughness = clamp(roughness * mr.g, 0.04, 1.0);
        metallic = clamp(metallic * mr.b, 0.0, 1.0);
    }

    if (uHasNormalTex != 0) {
        N = perturbNormal(N, vWorldPos, vUv);
    }

    vec3 albedo = pow(max(baseSample.rgb, vec3(0.0)), vec3(1.0));
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    vec3 Lo = vec3(0.0);
    // 3-point studio lighting rig
    Lo += evalDirLight(N, V, normalize(vec3(0.60, 0.85, 0.70)), vec3(2.6, 2.55, 2.45), albedo, metallic, roughness, F0);
    Lo += evalDirLight(N, V, normalize(vec3(-0.75, 0.35, -0.45)), vec3(0.95, 1.05, 1.25), albedo, metallic, roughness, F0);
    Lo += evalDirLight(N, V, normalize(vec3(0.0, 0.45, -0.90)), vec3(0.85, 0.90, 1.0), albedo, metallic, roughness, F0);

    // Hemisphere environment ambient + subtle fresnel sheen
    float hemi = N.y * 0.5 + 0.5;
    vec3 skyCol = vec3(0.30, 0.36, 0.46);
    vec3 groundCol = vec3(0.11, 0.11, 0.13);
    vec3 envAmbient = mix(groundCol, skyCol, hemi) * albedo * (1.0 - metallic * 0.55);
    float fresnelRim = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    vec3 envSpec = mix(groundCol, skyCol * 1.4, hemi) * fresnelRim * (1.0 - roughness * 0.75) * mix(0.15, 0.65, metallic);

    vec3 color = envAmbient + envSpec + Lo + uEmissiveFactor;
    // ACES-inspired filmic tonemapping + sRGB gamma
    color = color / (color + vec3(1.0));
    color = pow(clamp(color, 0.0, 1.0), vec3(1.0 / 2.2));

    // Opaque materials must never be see-through: the base-colour alpha is ignored
    // (glTF default). Only Mask (cutout) and Blend materials use it.
    float outAlpha = 1.0;
    if (uAlphaMode == 1) {
        if (baseSample.a < uAlphaCutoff) discard;
    } else if (uAlphaMode == 2) {
        outAlpha = baseSample.a;
    }
    FragColor = vec4(color, outAlpha);
}
)";

const char* kLineVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;

uniform mat4 uViewProj;
out vec3 vColor;

void main() {
    vColor = aColor;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* kLineFragmentShader = R"(
#version 330 core
in vec3 vColor;
out vec4 FragColor;

void main() {
    FragColor = vec4(vColor, 1.0);
}
)";

QMatrix4x4 toQMatrix(const Mat4& m) {
    QMatrix4x4 q;
    std::copy(m.m, m.m + 16, q.data());
    return q;
}

} // namespace

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::initialize() {
    if (m_initialized) return true;
    if (!initializeOpenGLFunctions()) {
        return false;
    }
    if (!buildShaders()) {
        return false;
    }
    buildGridAndAxes();
    m_initialized = true;
    return true;
}

void Renderer::shutdown() {
    if (!m_initialized) return;
    releaseScene();
    if (m_gridVbo) { glDeleteBuffers(1, &m_gridVbo); m_gridVbo = 0; }
    if (m_gridVao) { glDeleteVertexArrays(1, &m_gridVao); m_gridVao = 0; }
    if (m_axesVbo) { glDeleteBuffers(1, &m_axesVbo); m_axesVbo = 0; }
    if (m_axesVao) { glDeleteVertexArrays(1, &m_axesVao); m_axesVao = 0; }
    m_pbrShader.reset();
    m_lineShader.reset();
    m_initialized = false;
}

bool Renderer::buildShaders() {
    // Each stage/link failure is logged with the driver's info log, so GPU-specific
    // (e.g. Intel UHD on OpenGL 3.3 Core) compile errors are visible instead of silent.
    m_pbrShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_pbrShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kPbrVertexShader)) {
        qWarning() << "PBR vertex shader failed:" << m_pbrShader->log();
        return false;
    }
    if (!m_pbrShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kPbrFragmentShader)) {
        qWarning() << "PBR fragment shader failed:" << m_pbrShader->log();
        return false;
    }
    if (!m_pbrShader->link()) {
        qWarning() << "PBR shader link failed:" << m_pbrShader->log();
        return false;
    }

    m_lineShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_lineShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kLineVertexShader)) {
        qWarning() << "Line vertex shader failed:" << m_lineShader->log();
        return false;
    }
    if (!m_lineShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kLineFragmentShader)) {
        qWarning() << "Line fragment shader failed:" << m_lineShader->log();
        return false;
    }
    if (!m_lineShader->link()) {
        qWarning() << "Line shader link failed:" << m_lineShader->log();
        return false;
    }
    return true;
}

void Renderer::buildGridAndAxes() {
    // Ground grid on Y=0
    std::vector<float> gridVerts;
    constexpr int kHalfLines = 12;
    constexpr float kStep = 0.5f;
    constexpr float kExtent = kHalfLines * kStep;
    for (int i = -kHalfLines; i <= kHalfLines; ++i) {
        const float p = i * kStep;
        const bool major = (i == 0);
        const float cr = major ? PV_THEME_GRID_MAJOR_R : ((i % 2 == 0) ? PV_THEME_GRID_EVEN_R : PV_THEME_GRID_MINOR_R);
        const float cg = major ? PV_THEME_GRID_MAJOR_G : ((i % 2 == 0) ? PV_THEME_GRID_EVEN_G : PV_THEME_GRID_MINOR_G);
        const float cb = major ? PV_THEME_GRID_MAJOR_B : ((i % 2 == 0) ? PV_THEME_GRID_EVEN_B : PV_THEME_GRID_MINOR_B);
        // Z line
        gridVerts.insert(gridVerts.end(), {p, 0.0f, -kExtent, cr, cg, cb});
        gridVerts.insert(gridVerts.end(), {p, 0.0f,  kExtent, cr, cg, cb});
        // X line
        gridVerts.insert(gridVerts.end(), {-kExtent, 0.0f, p, cr, cg, cb});
        gridVerts.insert(gridVerts.end(), { kExtent, 0.0f, p, cr, cg, cb});
    }
    m_gridVertexCount = static_cast<GLsizei>(gridVerts.size() / 6);

    glGenVertexArrays(1, &m_gridVao);
    glGenBuffers(1, &m_gridVbo);
    glBindVertexArray(m_gridVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_gridVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(gridVerts.size() * sizeof(float)), gridVerts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

    // Coordinate axes (RGB = XYZ, sourced from pv_theme_tokens.h)
    const float axesVerts[] = {
        0.0f, 0.002f, 0.0f,  PV_THEME_AXIS_X_R, PV_THEME_AXIS_X_G, PV_THEME_AXIS_X_B,
        2.5f, 0.002f, 0.0f,  PV_THEME_AXIS_X_R, PV_THEME_AXIS_X_G, PV_THEME_AXIS_X_B,
        0.0f, 0.0f,   0.0f,  PV_THEME_AXIS_Y_R, PV_THEME_AXIS_Y_G, PV_THEME_AXIS_Y_B,
        0.0f, 2.5f,   0.0f,  PV_THEME_AXIS_Y_R, PV_THEME_AXIS_Y_G, PV_THEME_AXIS_Y_B,
        0.0f, 0.002f, 0.0f,  PV_THEME_AXIS_Z_R, PV_THEME_AXIS_Z_G, PV_THEME_AXIS_Z_B,
        0.0f, 0.002f, 2.5f,  PV_THEME_AXIS_Z_R, PV_THEME_AXIS_Z_G, PV_THEME_AXIS_Z_B
    };
    glGenVertexArrays(1, &m_axesVao);
    glGenBuffers(1, &m_axesVbo);
    glBindVertexArray(m_axesVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_axesVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(axesVerts), axesVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);
}

void Renderer::releaseScene() {
    if (!m_initialized) {
        m_gpuMeshes.clear();
        m_gpuTextures.clear();
        return;
    }
    for (auto& mesh : m_gpuMeshes) {
        if (mesh.ebo) glDeleteBuffers(1, &mesh.ebo);
        if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
        if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
    }
    m_gpuMeshes.clear();

    if (!m_gpuTextures.empty()) {
        glDeleteTextures(static_cast<GLsizei>(m_gpuTextures.size()), m_gpuTextures.data());
        m_gpuTextures.clear();
    }
}

void Renderer::uploadScene(const SceneModel& model) {
    if (!m_initialized) return;
    releaseScene();

    // Upload textures
    m_gpuTextures.reserve(model.textures.size());
    for (const auto& tex : model.textures) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, tex.width, tex.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex.pixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        m_gpuTextures.push_back(id);
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    // Upload meshes
    m_gpuMeshes.reserve(model.meshes.size());
    for (const auto& mesh : model.meshes) {
        if (mesh.vertices.empty() || mesh.indices.empty()) continue;
        GpuMesh gpu;
        gpu.indexCount = static_cast<GLsizei>(mesh.indices.size());
        gpu.materialIndex = mesh.materialIndex;
        gpu.nodeIndex = mesh.nodeIndex;
        gpu.skinIndex = mesh.skinIndex;

        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);

        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)), mesh.vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(uint32_t)), mesh.indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
        glEnableVertexAttribArray(3);
        glVertexAttribIPointer(3, 4, GL_UNSIGNED_SHORT, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, joints)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, weights)));

        m_gpuMeshes.push_back(gpu);
    }
    glBindVertexArray(0);
}

void Renderer::clearBackground(BackgroundPreset preset, bool transparentBg) {
    if (transparentBg) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    switch (preset) {
        case BackgroundPreset::Slate:
            glClearColor(PV_THEME_BG_SLATE_R, PV_THEME_BG_SLATE_G, PV_THEME_BG_SLATE_B, 1.0f);
            break;
        case BackgroundPreset::Midnight:
            glClearColor(PV_THEME_BG_MIDNIGHT_R, PV_THEME_BG_MIDNIGHT_G, PV_THEME_BG_MIDNIGHT_B, 1.0f);
            break;
        case BackgroundPreset::LightStudio:
            glClearColor(PV_THEME_BG_LIGHT_STUDIO_R, PV_THEME_BG_LIGHT_STUDIO_G, PV_THEME_BG_LIGHT_STUDIO_B, 1.0f);
            break;
        case BackgroundPreset::DarkStudio:
        default:
            glClearColor(PV_THEME_BG_DARK_STUDIO_R, PV_THEME_BG_DARK_STUDIO_G, PV_THEME_BG_DARK_STUDIO_B, 1.0f);
            break;
    }
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::render(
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
    bool wireframeOverlay,
    bool transparentBg) {
    if (!m_initialized || width <= 0 || height <= 0) return;

    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    clearBackground(bgPreset, transparentBg);

    const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
    const Mat4 view = camera.viewMatrix();
    const Mat4 proj = camera.projectionMatrix(aspect);
    const QMatrix4x4 viewProj = toQMatrix(Mat4::multiply(proj, view));

    // Grid & Axes
    if ((showGrid || showAxes) && m_lineShader) {
        m_lineShader->bind();
        m_lineShader->setUniformValue("uViewProj", viewProj);
        if (showGrid && m_gridVao) {
            glBindVertexArray(m_gridVao);
            glDrawArrays(GL_LINES, 0, m_gridVertexCount);
        }
        if (showAxes && m_axesVao) {
            glBindVertexArray(m_axesVao);
            glDrawArrays(GL_LINES, 0, 6);
        }
        glBindVertexArray(0);
        m_lineShader->release();
    }

    if (!model || m_gpuMeshes.empty() || !m_pbrShader) {
        return;
    }

    const std::vector<Mat4> worldMatrices = model->evaluateNodeWorldMatrices(animationIndex, animationTimeSec);
    const Vec3 eye = camera.eyePosition();

    glPolygonMode(GL_FRONT_AND_BACK, (shadingMode == ShadingMode::Wireframe) ? GL_LINE : GL_FILL);

    m_pbrShader->bind();
    m_pbrShader->setUniformValue("uViewProj", viewProj);
    m_pbrShader->setUniformValue("uCamPos", QVector3D(eye.x, eye.y, eye.z));
    m_pbrShader->setUniformValue("uShadingMode", static_cast<int>(shadingMode));
    const QVector4D wireOverlayColor = (shadingMode == ShadingMode::Solid || bgPreset == BackgroundPreset::LightStudio)
        ? QVector4D(0.08f, 0.12f, 0.18f, 0.34f)
        : QVector4D(0.75f, 0.87f, 1.0f, 0.28f);
    m_pbrShader->setUniformValue("uWireOverlayColor", wireOverlayColor);
    m_pbrShader->setUniformValue("uBaseColorTex", 0);
    m_pbrShader->setUniformValue("uNormalTex", 1);
    m_pbrShader->setUniformValue("uMetalRoughTex", 2);

    const auto drawMeshes = [&](bool overlayPass) {
        if (overlayPass) {
            m_pbrShader->setUniformValue("uShadingMode", 3);
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glEnable(GL_POLYGON_OFFSET_LINE);
            glPolygonOffset(-1.0f, -1.0f);
            glDepthMask(GL_FALSE);
        }
        for (const auto& gpu : m_gpuMeshes) {
            if (model->isNodeHidden(gpu.nodeIndex, hiddenNodes)) continue;
            // Skinned vertices are already in skeleton space: glTF ignores the node transform for them.
            Mat4 modelMat = Mat4::identity();
            if (gpu.skinIndex < 0 && gpu.nodeIndex >= 0 && static_cast<size_t>(gpu.nodeIndex) < worldMatrices.size()) {
                modelMat = worldMatrices[gpu.nodeIndex];
            }
            m_pbrShader->setUniformValue("uModel", toQMatrix(modelMat));

            const std::vector<Mat4> palette = model->evaluateSkinJointMatrices(gpu.skinIndex, worldMatrices);
            const bool skinned = !palette.empty() && palette.size() <= kMaxSkinJoints;
            m_pbrShader->setUniformValue("uSkinned", skinned ? 1 : 0);
            if (skinned) {
                std::vector<QMatrix4x4> qPalette;
                qPalette.reserve(palette.size());
                for (const Mat4& jm : palette) qPalette.push_back(toQMatrix(jm));
                m_pbrShader->setUniformValueArray("uJoints", qPalette.data(), static_cast<int>(qPalette.size()));
            }

            if (!overlayPass) {
                const MaterialData* mat = nullptr;
                if (gpu.materialIndex >= 0 && static_cast<size_t>(gpu.materialIndex) < model->materials.size()) {
                    mat = &model->materials[gpu.materialIndex];
                }

                if (mat) {
                    m_pbrShader->setUniformValue("uBaseColorFactor", QVector4D(mat->baseColorFactor.x, mat->baseColorFactor.y, mat->baseColorFactor.z, mat->baseColorFactor.w));
                    m_pbrShader->setUniformValue("uMetallicFactor", mat->metallicFactor);
                    m_pbrShader->setUniformValue("uRoughnessFactor", mat->roughnessFactor);
                    m_pbrShader->setUniformValue("uEmissiveFactor", QVector3D(mat->emissiveFactor.x, mat->emissiveFactor.y, mat->emissiveFactor.z));
                    m_pbrShader->setUniformValue("uAlphaMode", static_cast<int>(mat->alphaMode));
                    m_pbrShader->setUniformValue("uAlphaCutoff", mat->alphaCutoff);

                    const bool hasBase = mat->baseColorTexture >= 0 && static_cast<size_t>(mat->baseColorTexture) < m_gpuTextures.size();
                    const bool hasNorm = mat->normalTexture >= 0 && static_cast<size_t>(mat->normalTexture) < m_gpuTextures.size();
                    const bool hasMR = mat->metallicRoughnessTexture >= 0 && static_cast<size_t>(mat->metallicRoughnessTexture) < m_gpuTextures.size();

                    m_pbrShader->setUniformValue("uHasBaseColorTex", hasBase ? 1 : 0);
                    if (hasBase) {
                        glActiveTexture(GL_TEXTURE0);
                        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[mat->baseColorTexture]);
                    }
                    m_pbrShader->setUniformValue("uHasNormalTex", hasNorm ? 1 : 0);
                    if (hasNorm) {
                        glActiveTexture(GL_TEXTURE1);
                        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[mat->normalTexture]);
                    }
                    m_pbrShader->setUniformValue("uHasMetalRoughTex", hasMR ? 1 : 0);
                    if (hasMR) {
                        glActiveTexture(GL_TEXTURE2);
                        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[mat->metallicRoughnessTexture]);
                    }
                } else {
                    m_pbrShader->setUniformValue("uBaseColorFactor", QVector4D(0.78f, 0.80f, 0.84f, 1.0f));
                    m_pbrShader->setUniformValue("uMetallicFactor", 0.1f);
                    m_pbrShader->setUniformValue("uRoughnessFactor", 0.45f);
                    m_pbrShader->setUniformValue("uEmissiveFactor", QVector3D(0, 0, 0));
                    m_pbrShader->setUniformValue("uAlphaMode", 0);
                    m_pbrShader->setUniformValue("uAlphaCutoff", 0.5f);
                    m_pbrShader->setUniformValue("uHasBaseColorTex", 0);
                    m_pbrShader->setUniformValue("uHasNormalTex", 0);
                    m_pbrShader->setUniformValue("uHasMetalRoughTex", 0);
                }
            }

            glBindVertexArray(gpu.vao);
            glDrawElements(GL_TRIANGLES, gpu.indexCount, GL_UNSIGNED_INT, nullptr);
        }
        if (overlayPass) {
            glDepthMask(GL_TRUE);
            glDisable(GL_POLYGON_OFFSET_LINE);
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }
    };

    drawMeshes(false);
    if (wireframeOverlay && shadingMode != ShadingMode::Wireframe) {
        drawMeshes(true);
    }

    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_pbrShader->release();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

} // namespace pv
