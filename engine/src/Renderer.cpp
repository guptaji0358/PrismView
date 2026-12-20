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
uniform int uDebugMode;   // 0 = None, 1 = Normals, 2 = Roughness, 3 = Metallic, 4 = UV Checker
uniform vec4 uWireOverlayColor;
uniform int uAlphaMode;   // glTF alphaMode: 0 = Opaque, 1 = Mask, 2 = Blend
uniform float uAlphaCutoff;

// Lighting rig + exposure
uniform float uExposureEv;
uniform vec3 uKeyDir;
uniform vec3 uKeyColor;
uniform vec3 uFillDir;
uniform vec3 uFillColor;
uniform vec3 uRimDir;
uniform vec3 uRimColor;
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;
uniform float uAmbientScale;

// Optional equirectangular HDR environment map
uniform int uHasEnvMap;
uniform sampler2D uEnvTex;
uniform float uEnvIntensity;
uniform float uEnvRotRad;
uniform float uEnvMaxLod;

const float PI = 3.14159265359;

vec2 dirToEquirectUv(vec3 d, float rotRad) {
    float phi = atan(d.z, d.x) + rotRad;
    float theta = asin(clamp(d.y, -1.0, 1.0));
    return vec2(phi * 0.15915494 + 0.5, 0.5 - theta * 0.31830989);
}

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
        // Clean clay/solid shading for inspection using the active key/fill rig
        float keyDiff = max(dot(N, uKeyDir), 0.0);
        float fillDiff = max(dot(N, uFillDir), 0.0);
        float hemi = N.y * 0.5 + 0.5;
        vec3 base = vec3(0.68, 0.72, 0.78);
        vec3 color = base * (mix(0.20, 0.36, hemi) * uAmbientScale + keyDiff * 0.68 + fillDiff * 0.28);
        color *= exp2(uExposureEv);
        FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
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

    // Read-only debug inspection channels
    if (uDebugMode == 1) {
        FragColor = vec4(N * 0.5 + 0.5, 1.0);
        return;
    } else if (uDebugMode == 2) {
        FragColor = vec4(vec3(roughness), 1.0);
        return;
    } else if (uDebugMode == 3) {
        FragColor = vec4(vec3(metallic), 1.0);
        return;
    } else if (uDebugMode == 4) {
        vec2 tiled = vUv * 16.0;
        vec2 cell = floor(tiled);
        vec2 f = fract(tiled);
        float checker = mod(cell.x + cell.y, 2.0);
        vec3 cA = mix(vec3(0.16, 0.18, 0.22), vec3(0.28, 0.42, 0.68), clamp(fract(vUv.x), 0.0, 1.0) * 0.5);
        vec3 cB = mix(vec3(0.84, 0.86, 0.90), vec3(0.95, 0.72, 0.48), clamp(fract(vUv.y), 0.0, 1.0) * 0.4);
        vec3 col = mix(cA, cB, checker);
        float line = (f.x < 0.06 || f.y < 0.06) ? 1.0 : 0.0;
        col = mix(col, vec3(0.10, 0.12, 0.16), line * 0.45);
        FragColor = vec4(col, 1.0);
        return;
    }

    vec3 albedo = pow(max(baseSample.rgb, vec3(0.0)), vec3(1.0));
    vec3 F0 = mix(vec3(0.04), albedo, metallic);

    vec3 Lo = vec3(0.0);
    // 3-point studio lighting rig (driven by lighting preset + azimuth/elevation)
    Lo += evalDirLight(N, V, uKeyDir, uKeyColor, albedo, metallic, roughness, F0);
    Lo += evalDirLight(N, V, uFillDir, uFillColor, albedo, metallic, roughness, F0);
    Lo += evalDirLight(N, V, uRimDir, uRimColor, albedo, metallic, roughness, F0);

    vec3 envAmbient;
    vec3 envSpec;
    if (uHasEnvMap != 0) {
        vec2 diffUv = dirToEquirectUv(N, uEnvRotRad);
        vec3 irradiance = textureLod(uEnvTex, diffUv, max(uEnvMaxLod - 1.5, 0.0)).rgb;
        vec3 R = reflect(-V, N);
        vec2 specUv = dirToEquirectUv(R, uEnvRotRad);
        vec3 prefiltered = textureLod(uEnvTex, specUv, roughness * uEnvMaxLod).rgb;
        vec3 F = fresnelSchlick(max(dot(N, V), 0.0), F0);
        vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
        envAmbient = kD * irradiance * albedo * (0.65 * uEnvIntensity);
        envSpec = prefiltered * F * (1.0 - roughness * 0.65) * uEnvIntensity;
    } else {
        // Hemisphere environment ambient + subtle fresnel sheen
        float hemi = N.y * 0.5 + 0.5;
        envAmbient = mix(uGroundColor, uSkyColor, hemi) * albedo * (1.0 - metallic * 0.55) * uAmbientScale;
        float fresnelRim = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        envSpec = mix(uGroundColor, uSkyColor * 1.4, hemi) * fresnelRim * (1.0 - roughness * 0.75) * mix(0.15, 0.65, metallic) * uAmbientScale;
    }

    vec3 color = (envAmbient + envSpec + Lo + uEmissiveFactor) * exp2(uExposureEv);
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

const char* kShadowVertexShader = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat4 uViewProj;
uniform vec3 uPlaneCenter;
uniform vec2 uPlaneHalfSize;
out vec2 vLocalPos;

void main() {
    vLocalPos = aPos * uPlaneHalfSize;
    vec3 worldPos = uPlaneCenter + vec3(vLocalPos.x, 0.0, vLocalPos.y);
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* kShadowFragmentShader = R"(
#version 330 core
in vec2 vLocalPos;
out vec4 FragColor;

uniform vec2 uFootprint;
uniform vec2 uKeyOffset;
uniform float uOpacity;
uniform vec3 uShadowColor;

void main() {
    vec2 f = max(uFootprint, vec2(0.15));
    float dContact = length(vLocalPos / (f * 1.15));
    float contact = exp(-dContact * dContact * 2.6);

    float dCast = length((vLocalPos - uKeyOffset) / (f * 1.55));
    float castSoft = exp(-dCast * dCast * 1.7) * 0.65;

    float alpha = clamp((contact * 0.78 + castSoft * 0.55) * uOpacity, 0.0, 0.72);
    if (alpha < 0.004) discard;
    FragColor = vec4(uShadowColor, alpha);
}
)";

const char* kSkyboxVertexShader = R"(
#version 330 core
out vec2 vNdc;
void main() {
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0,
                    (gl_VertexID == 2) ? 3.0 : -1.0);
    vNdc = pos;
    gl_Position = vec4(pos, 0.9999, 1.0);
}
)";

const char* kSkyboxFragmentShader = R"(
#version 330 core
in vec2 vNdc;
out vec4 FragColor;

uniform sampler2D uEnvTex;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform vec3 uCamForward;
uniform float uTanHalfFov;
uniform float uAspect;
uniform float uEnvRotRad;
uniform float uEnvIntensity;
uniform float uExposureEv;

vec2 dirToEquirectUv(vec3 d, float rotRad) {
    float phi = atan(d.z, d.x) + rotRad;
    float theta = asin(clamp(d.y, -1.0, 1.0));
    return vec2(phi * 0.15915494 + 0.5, 0.5 - theta * 0.31830989);
}

void main() {
    vec3 dir = normalize(uCamForward + uCamRight * (vNdc.x * uAspect * uTanHalfFov) + uCamUp * (vNdc.y * uTanHalfFov));
    vec3 hdr = textureLod(uEnvTex, dirToEquirectUv(dir, uEnvRotRad), 0.0).rgb * uEnvIntensity * exp2(uExposureEv);
    vec3 mapped = hdr / (hdr + vec3(1.0));
    mapped = pow(clamp(mapped, 0.0, 1.0), vec3(1.0 / 2.2));
    FragColor = vec4(mapped, 1.0);
}
)";

Vec3 dirFromAzEl(float azDeg, float elDeg) {
    const float az = degToRad(azDeg);
    const float el = degToRad(std::clamp(elDeg, 5.0f, 85.0f));
    const float cosE = std::cos(el);
    return Vec3{cosE * std::sin(az), std::sin(el), cosE * std::cos(az)}.normalized();
}

QMatrix4x4 toQMatrix(const Mat4& m) {
    QMatrix4x4 q;
    std::copy(m.m, m.m + 16, q.data());
    return q;
}

} // namespace

LightingRig evaluateLightingRig(LightingPreset preset, float azimuthDeg, float elevationDeg) {
    LightingRig rig;
    rig.keyDir = dirFromAzEl(azimuthDeg, elevationDeg);
    rig.fillDir = dirFromAzEl(azimuthDeg - 130.0f, std::clamp(elevationDeg * 0.45f, 12.0f, 45.0f));
    rig.rimDir = dirFromAzEl(azimuthDeg + 175.0f, std::clamp(elevationDeg * 0.60f, 15.0f, 55.0f));

    switch (preset) {
        case LightingPreset::Rim:
            rig.keyColor = {1.35f, 1.32f, 1.30f};
            rig.fillColor = {0.42f, 0.48f, 0.62f};
            rig.rimColor = {3.20f, 3.55f, 4.10f};
            rig.skyColor = {0.18f, 0.24f, 0.34f};
            rig.groundColor = {0.07f, 0.07f, 0.09f};
            rig.ambientScale = 0.72f;
            break;
        case LightingPreset::HardKey:
            rig.keyColor = {4.10f, 3.90f, 3.60f};
            rig.fillColor = {0.28f, 0.34f, 0.42f};
            rig.rimColor = {0.48f, 0.52f, 0.60f};
            rig.skyColor = {0.16f, 0.20f, 0.26f};
            rig.groundColor = {0.06f, 0.06f, 0.07f};
            rig.ambientScale = 0.55f;
            break;
        case LightingPreset::Neutral:
        default:
            rig.keyColor = {2.60f, 2.55f, 2.45f};
            rig.fillColor = {0.95f, 1.05f, 1.25f};
            rig.rimColor = {0.85f, 0.90f, 1.00f};
            rig.skyColor = {0.30f, 0.36f, 0.46f};
            rig.groundColor = {0.11f, 0.11f, 0.13f};
            rig.ambientScale = 1.0f;
            break;
    }
    return rig;
}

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
    buildAuxGeometry();
    m_initialized = true;
    return true;
}

void Renderer::shutdown() {
    if (!m_initialized) return;
    releaseScene();
    releaseEnvironment();
    if (m_gridVbo) { glDeleteBuffers(1, &m_gridVbo); m_gridVbo = 0; }
    if (m_gridVao) { glDeleteVertexArrays(1, &m_gridVao); m_gridVao = 0; }
    if (m_axesVbo) { glDeleteBuffers(1, &m_axesVbo); m_axesVbo = 0; }
    if (m_axesVao) { glDeleteVertexArrays(1, &m_axesVao); m_axesVao = 0; }
    if (m_quadVbo) { glDeleteBuffers(1, &m_quadVbo); m_quadVbo = 0; }
    if (m_quadVao) { glDeleteVertexArrays(1, &m_quadVao); m_quadVao = 0; }
    if (m_bboxVbo) { glDeleteBuffers(1, &m_bboxVbo); m_bboxVbo = 0; }
    if (m_bboxVao) { glDeleteVertexArrays(1, &m_bboxVao); m_bboxVao = 0; }
    if (m_emptyVao) { glDeleteVertexArrays(1, &m_emptyVao); m_emptyVao = 0; }
    m_pbrShader.reset();
    m_lineShader.reset();
    m_shadowShader.reset();
    m_skyboxShader.reset();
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

    m_shadowShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_shadowShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kShadowVertexShader) ||
        !m_shadowShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kShadowFragmentShader) ||
        !m_shadowShader->link()) {
        qWarning() << "Shadow shader failed:" << m_shadowShader->log();
        return false;
    }

    m_skyboxShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_skyboxShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kSkyboxVertexShader) ||
        !m_skyboxShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kSkyboxFragmentShader) ||
        !m_skyboxShader->link()) {
        qWarning() << "Skybox shader failed:" << m_skyboxShader->log();
        return false;
    }
    return true;
}

void Renderer::buildAuxGeometry() {
    const float quadVerts[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
         1.0f,  1.0f,
        -1.0f, -1.0f,
         1.0f,  1.0f,
        -1.0f,  1.0f
    };
    glGenVertexArrays(1, &m_quadVao);
    glGenBuffers(1, &m_quadVbo);
    glBindVertexArray(m_quadVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_quadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glBindVertexArray(0);

    glGenVertexArrays(1, &m_bboxVao);
    glGenBuffers(1, &m_bboxVbo);
    glBindVertexArray(m_bboxVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_bboxVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(24 * 6 * sizeof(float)), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    glBindVertexArray(0);

    glGenVertexArrays(1, &m_emptyVao);
}

void Renderer::renderBoundingBox(const QMatrix4x4& viewProj, const AABB& bounds) {
    if (!m_lineShader || !m_bboxVao || !m_bboxVbo || !bounds.valid()) return;
    const Vec3 mn = bounds.min;
    const Vec3 mx = bounds.max;
    const Vec3 c[8] = {
        {mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z},
        {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z},
        {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z},
        {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}
    };
    const int edges[12][2] = {
        {0,1}, {1,2}, {2,3}, {3,0},
        {4,5}, {5,6}, {6,7}, {7,4},
        {0,4}, {1,5}, {2,6}, {3,7}
    };
    float verts[24 * 6];
    const float r = PV_THEME_ACCENT_R;
    const float g = PV_THEME_ACCENT_G;
    const float b = PV_THEME_ACCENT_B;
    int idx = 0;
    for (int e = 0; e < 12; ++e) {
        const Vec3& a = c[edges[e][0]];
        const Vec3& d = c[edges[e][1]];
        verts[idx++] = a.x; verts[idx++] = a.y; verts[idx++] = a.z; verts[idx++] = r; verts[idx++] = g; verts[idx++] = b;
        verts[idx++] = d.x; verts[idx++] = d.y; verts[idx++] = d.z; verts[idx++] = r; verts[idx++] = g; verts[idx++] = b;
    }

    m_lineShader->bind();
    m_lineShader->setUniformValue("uViewProj", viewProj);
    glBindVertexArray(m_bboxVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_bboxVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_LINES, 0, 24);
    glBindVertexArray(0);
    m_lineShader->release();
}

void Renderer::releaseEnvironment() {
    if (!m_initialized) {
        m_envTexture = 0;
        m_envMaxLod = 0.0f;
        return;
    }
    if (m_envTexture) {
        glDeleteTextures(1, &m_envTexture);
        m_envTexture = 0;
    }
    m_envMaxLod = 0.0f;
}

void Renderer::uploadEnvironment(const EnvironmentMap& env) {
    if (!m_initialized) return;
    releaseEnvironment();
    if (env.width <= 0 || env.height <= 0 || env.rgbaPixels.size() < static_cast<size_t>(env.width) * static_cast<size_t>(env.height) * 4) {
        return;
    }
    glGenTextures(1, &m_envTexture);
    glBindTexture(GL_TEXTURE_2D, m_envTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, env.width, env.height, 0, GL_RGBA, GL_FLOAT, env.rgbaPixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_envMaxLod = std::floor(std::log2(static_cast<float>(std::max(env.width, env.height))));
}

void Renderer::renderSkybox(const OrbitCamera& camera, float aspect, float envRotRad, float envIntensity, float exposureEv) {
    if (!m_skyboxShader || !m_envTexture || !m_emptyVao) return;
    const Vec3 eye = camera.eyePosition();
    const Vec3 forward = (camera.target() - eye).normalized();
    Vec3 right = Vec3::cross(forward, {0.0f, 1.0f, 0.0f});
    if (right.lengthSquared() < 1e-6f) right = {1.0f, 0.0f, 0.0f};
    else right = right.normalized();
    const Vec3 up = Vec3::cross(right, forward).normalized();
    const float tanHalfFov = std::tan(degToRad(camera.fovDegrees()) * 0.5f);

    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    m_skyboxShader->bind();
    m_skyboxShader->setUniformValue("uEnvTex", 3);
    m_skyboxShader->setUniformValue("uCamRight", QVector3D(right.x, right.y, right.z));
    m_skyboxShader->setUniformValue("uCamUp", QVector3D(up.x, up.y, up.z));
    m_skyboxShader->setUniformValue("uCamForward", QVector3D(forward.x, forward.y, forward.z));
    m_skyboxShader->setUniformValue("uTanHalfFov", tanHalfFov);
    m_skyboxShader->setUniformValue("uAspect", aspect);
    m_skyboxShader->setUniformValue("uEnvRotRad", envRotRad);
    m_skyboxShader->setUniformValue("uEnvIntensity", envIntensity);
    m_skyboxShader->setUniformValue("uExposureEv", exposureEv);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, m_envTexture);
    glBindVertexArray(m_emptyVao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    m_skyboxShader->release();
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
}

void Renderer::renderGroundShadow(const Mat4& viewProj, const AABB& bounds, const LightingRig& rig, BackgroundPreset bgPreset) {
    if (!m_shadowShader || !m_quadVao || !bounds.valid()) return;
    const Vec3 center = bounds.center();
    const Vec3 sz = bounds.size();
    const float footprintX = std::max(sz.x * 0.58f, 0.25f);
    const float footprintZ = std::max(sz.z * 0.58f, 0.25f);
    const float planeHalfX = std::max(footprintX * 3.4f, 1.5f);
    const float planeHalfZ = std::max(footprintZ * 3.4f, 1.5f);
    const float heightFactor = std::clamp(sz.y * 0.28f, 0.05f, 1.5f);
    const float denom = std::max(rig.keyDir.y, 0.25f);
    const float offX = (-rig.keyDir.x / denom) * heightFactor;
    const float offZ = (-rig.keyDir.z / denom) * heightFactor;
    const float planeY = bounds.min.y - 0.002f;
    const float opacity = (bgPreset == BackgroundPreset::LightStudio) ? 0.36f : 0.56f;

    glDepthMask(GL_FALSE);
    m_shadowShader->bind();
    m_shadowShader->setUniformValue("uViewProj", toQMatrix(viewProj));
    m_shadowShader->setUniformValue("uPlaneCenter", QVector3D(center.x, planeY, center.z));
    m_shadowShader->setUniformValue("uPlaneHalfSize", QVector2D(planeHalfX, planeHalfZ));
    m_shadowShader->setUniformValue("uFootprint", QVector2D(footprintX, footprintZ));
    m_shadowShader->setUniformValue("uKeyOffset", QVector2D(offX, offZ));
    m_shadowShader->setUniformValue("uOpacity", opacity);
    m_shadowShader->setUniformValue("uShadowColor", QVector3D(0.0f, 0.0f, 0.02f));
    glBindVertexArray(m_quadVao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    m_shadowShader->release();
    glDepthMask(GL_TRUE);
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
    for (size_t mi = 0; mi < model.meshes.size(); ++mi) {
        const auto& mesh = model.meshes[mi];
        if (mesh.vertices.empty() || mesh.indices.empty()) continue;
        GpuMesh gpu;
        gpu.indexCount = static_cast<GLsizei>(mesh.indices.size());
        gpu.meshIndex = static_cast<int>(mi);
        gpu.materialIndex = mesh.materialIndex;
        gpu.nodeIndex = mesh.nodeIndex;
        gpu.skinIndex = mesh.skinIndex;
        gpu.hasMorphs = !mesh.morphTargets.empty();
        gpu.lastMorphWeights.assign(mesh.morphTargets.size(), 0.0f);

        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);

        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(Vertex)),
                     mesh.vertices.data(),
                     gpu.hasMorphs ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);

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
    const RenderSettings& settings,
    const std::vector<bool>& hiddenNodes,
    int animationIndex,
    float animationTimeSec,
    const std::vector<std::vector<float>>& morphOverrides) {
    if (!m_initialized || width <= 0 || height <= 0) return;

    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    clearBackground(settings.bgPreset, settings.transparentBg);

    const float aspect = static_cast<float>(width) / static_cast<float>(std::max(height, 1));
    const Mat4 view = camera.viewMatrix();
    const Mat4 proj = camera.projectionMatrix(aspect);
    const Mat4 viewProjMat = Mat4::multiply(proj, view);
    const QMatrix4x4 viewProj = toQMatrix(viewProjMat);
    const float envRotRad = degToRad(settings.envRotationDeg);
    const LightingRig rig = evaluateLightingRig(settings.lightingPreset, settings.lightAzimuthDeg, settings.lightElevationDeg);

    // Optional equirectangular HDR skybox backdrop
    if (settings.showSkybox && !settings.transparentBg && m_envTexture != 0) {
        renderSkybox(camera, aspect, envRotRad, settings.envIntensity, settings.exposureEv);
    }

    // Grid & Axes
    if ((settings.showGrid || settings.showAxes) && m_lineShader) {
        m_lineShader->bind();
        m_lineShader->setUniformValue("uViewProj", viewProj);
        if (settings.showGrid && m_gridVao) {
            glBindVertexArray(m_gridVao);
            glDrawArrays(GL_LINES, 0, m_gridVertexCount);
        }
        if (settings.showAxes && m_axesVao) {
            glBindVertexArray(m_axesVao);
            glDrawArrays(GL_LINES, 0, 6);
        }
        glBindVertexArray(0);
        m_lineShader->release();
    }

    if (!model || m_gpuMeshes.empty() || !m_pbrShader) {
        return;
    }

    // Soft ground contact shadow plane under model bounds
    if (settings.showGroundShadow && settings.shadingMode != ShadingMode::Wireframe) {
        renderGroundShadow(viewProjMat, model->bounds, rig, settings.bgPreset);
    }

    const std::vector<Mat4> worldMatrices = model->evaluateNodeWorldMatrices(animationIndex, animationTimeSec);
    const Vec3 eye = camera.eyePosition();

    glPolygonMode(GL_FRONT_AND_BACK, (settings.shadingMode == ShadingMode::Wireframe) ? GL_LINE : GL_FILL);

    m_pbrShader->bind();
    m_pbrShader->setUniformValue("uViewProj", viewProj);
    m_pbrShader->setUniformValue("uCamPos", QVector3D(eye.x, eye.y, eye.z));
    m_pbrShader->setUniformValue("uShadingMode", static_cast<int>(settings.shadingMode));
    m_pbrShader->setUniformValue("uDebugMode", static_cast<int>(settings.debugMode));
    const QVector4D wireOverlayColor = (settings.shadingMode == ShadingMode::Solid || settings.bgPreset == BackgroundPreset::LightStudio)
        ? QVector4D(0.08f, 0.12f, 0.18f, 0.34f)
        : QVector4D(0.75f, 0.87f, 1.0f, 0.28f);
    m_pbrShader->setUniformValue("uWireOverlayColor", wireOverlayColor);
    m_pbrShader->setUniformValue("uBaseColorTex", 0);
    m_pbrShader->setUniformValue("uNormalTex", 1);
    m_pbrShader->setUniformValue("uMetalRoughTex", 2);
    m_pbrShader->setUniformValue("uEnvTex", 3);
    m_pbrShader->setUniformValue("uHasEnvMap", (m_envTexture != 0) ? 1 : 0);
    m_pbrShader->setUniformValue("uEnvIntensity", settings.envIntensity);
    m_pbrShader->setUniformValue("uEnvRotRad", envRotRad);
    m_pbrShader->setUniformValue("uEnvMaxLod", m_envMaxLod);
    m_pbrShader->setUniformValue("uExposureEv", settings.exposureEv);
    m_pbrShader->setUniformValue("uKeyDir", QVector3D(rig.keyDir.x, rig.keyDir.y, rig.keyDir.z));
    m_pbrShader->setUniformValue("uKeyColor", QVector3D(rig.keyColor.x, rig.keyColor.y, rig.keyColor.z));
    m_pbrShader->setUniformValue("uFillDir", QVector3D(rig.fillDir.x, rig.fillDir.y, rig.fillDir.z));
    m_pbrShader->setUniformValue("uFillColor", QVector3D(rig.fillColor.x, rig.fillColor.y, rig.fillColor.z));
    m_pbrShader->setUniformValue("uRimDir", QVector3D(rig.rimDir.x, rig.rimDir.y, rig.rimDir.z));
    m_pbrShader->setUniformValue("uRimColor", QVector3D(rig.rimColor.x, rig.rimColor.y, rig.rimColor.z));
    m_pbrShader->setUniformValue("uSkyColor", QVector3D(rig.skyColor.x, rig.skyColor.y, rig.skyColor.z));
    m_pbrShader->setUniformValue("uGroundColor", QVector3D(rig.groundColor.x, rig.groundColor.y, rig.groundColor.z));
    m_pbrShader->setUniformValue("uAmbientScale", rig.ambientScale);

    if (m_envTexture != 0) {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, m_envTexture);
    }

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

    // Update dynamic morphed vertex buffers only when weights actually changed
    for (auto& gpu : m_gpuMeshes) {
        if (!gpu.hasMorphs || gpu.meshIndex < 0) continue;
        const std::vector<float> weights = model->evaluateMorphWeights(gpu.meshIndex, animationIndex, animationTimeSec, morphOverrides);
        bool changed = (weights.size() != gpu.lastMorphWeights.size());
        if (!changed) {
            for (size_t i = 0; i < weights.size(); ++i) {
                if (std::fabs(weights[i] - gpu.lastMorphWeights[i]) > 1e-5f) {
                    changed = true;
                    break;
                }
            }
        }
        if (changed) {
            const std::vector<Vertex> morphed = model->evaluateMorphedVertices(gpu.meshIndex, weights);
            if (!morphed.empty()) {
                glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
                glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(morphed.size() * sizeof(Vertex)), morphed.data());
                glBindBuffer(GL_ARRAY_BUFFER, 0);
            }
            gpu.lastMorphWeights = weights;
        }
    }

    drawMeshes(false);
    if (settings.wireframeOverlay && settings.shadingMode != ShadingMode::Wireframe) {
        drawMeshes(true);
    }

    glBindVertexArray(0);
    if (m_envTexture != 0) {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_pbrShader->release();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (settings.showBoundingBox && model->bounds.valid()) {
        renderBoundingBox(viewProj, model->bounds);
    }
}

} // namespace pv
