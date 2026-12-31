#include "Renderer.h"
#include "ShaderCommon.h"
#include "pv_theme_tokens.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QMatrix4x4>
#include <QOpenGLContext>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

namespace pv {

// GL_EXT_texture_filter_anisotropic
constexpr GLenum kTextureMaxAnisotropy = 0x84FE;
constexpr GLenum kMaxTextureMaxAnisotropy = 0x84FF;

static_assert(sizeof(Mat4) == 16 * sizeof(float), "Mat4 must be tightly packed column-major floats");

namespace {

const char* kPbrVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUv;
layout(location = 3) in ivec4 aJoints;
layout(location = 4) in vec4 aWeights;
layout(location = 5) in vec4 aTangent;

uniform sampler2D uJointTex; // skin palettes packed as 256 mat4s (1024 RGBA32F texels) per row
uniform int uJointBase;
uniform int uJointCount;
uniform int uSkinned;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightSpaceMatrix;

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec4 vWorldTangent;
out vec2 vUv;
out vec4 vLightSpacePos;

mat4 fetchJointMatrix(int jointIndex) {
    int idx = uJointBase + clamp(jointIndex, 0, uJointCount - 1);
    int col = (idx & 255) * 4;
    int row = idx >> 8;
    return mat4(
        texelFetch(uJointTex, ivec2(col + 0, row), 0),
        texelFetch(uJointTex, ivec2(col + 1, row), 0),
        texelFetch(uJointTex, ivec2(col + 2, row), 0),
        texelFetch(uJointTex, ivec2(col + 3, row), 0)
    );
}

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    vec3 localNormal = aNormal;
    vec3 localTangent = aTangent.xyz;
    if (uSkinned != 0 && uJointCount > 0) {
        mat4 skin = aWeights.x * fetchJointMatrix(aJoints.x)
                  + aWeights.y * fetchJointMatrix(aJoints.y)
                  + aWeights.z * fetchJointMatrix(aJoints.z)
                  + aWeights.w * fetchJointMatrix(aJoints.w);
        localPos = skin * localPos;
        localNormal = mat3(skin) * aNormal;
        localTangent = mat3(skin) * aTangent.xyz;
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
    vec3 tWorld = m3 * localTangent;
    float tLen = length(tWorld);
    vWorldTangent = vec4((tLen > 1e-12) ? tWorld / tLen : vec3(0.0), aTangent.w);
    vUv = aUv;
    vLightSpacePos = uLightSpaceMatrix * worldPos;
    gl_Position = uViewProj * worldPos;
}
)";

const char* kPbrFragmentShader = PV_GLSL_VERSION PV_GLSL_AGX PV_GLSL_EQUIRECT R"(
in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec4 vWorldTangent;
in vec2 vUv;
in vec4 vLightSpacePos;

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
uniform int uHasEmissiveTex;
uniform sampler2D uEmissiveTex;
uniform int uDecodeBaseColor; // 1 when the texture is not already sRGB-decoded
uniform int uDecodeEmissive;
uniform int uHasOcclusionTex;
uniform sampler2D uOcclusionTex;
uniform float uOcclusionStrength;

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
uniform sampler2D uPrefilterTex;  // GGX-prefiltered, roughness per mip
uniform sampler2D uIrradianceTex;
uniform sampler2D uBrdfLut;
uniform float uEnvIntensity;
uniform float uEnvRotRad;
uniform float uEnvMaxLod;

// Optional directional PCF shadow map (key light)
uniform int uHasShadowMap;
uniform sampler2D uShadowMap;
uniform int uSampleIndex;
uniform vec4 uClipPlane;

const float PI = 3.14159265359;

// 16-tap Vogel disk soft shadow factor, rotated per pixel and per sample, for the directional key light (1.0 = lit, 0.0 = shadowed).
float computeShadowFactor(vec4 lightSpacePos, vec3 N, vec3 L) {
    if (uHasShadowMap == 0) return 1.0;
    vec3 projCoords = lightSpacePos.xyz / max(lightSpacePos.w, 1e-6);
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0 || projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0) {
        return 1.0;
    }
    float bias = max(0.0025 * (1.0 - max(dot(N, L), 0.0)), 0.0005);
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float rotation = 6.28318531 * fract(noise + float(uSampleIndex) * 0.61803399);
    float shadow = 0.0;
    for (int i = 0; i < 16; ++i) {
        float r = sqrt((float(i) + 0.5) / 16.0) * 3.0; // radius in shadow texels
        float a = float(i) * 2.39996323 + rotation;
        float pcfDepth = texture(uShadowMap, projCoords.xy + vec2(cos(a), sin(a)) * r * texelSize).r;
        shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
    }
    return 1.0 - (shadow / 16.0) * 0.94;
}

// Normal mapping: prefers precomputed orthogonalized vertex tangents (MikkTSpace-compatible),
// falling back to a screen-space cotangent frame if tangents are degenerate.
vec3 perturbNormal(vec3 N, vec3 P, vec2 uv, vec4 worldTangent) {
    vec3 mapN = texture(uNormalTex, uv).xyz * 2.0 - 1.0;
    vec3 T = worldTangent.xyz;
    float tLenSq = dot(T, T);
    if (tLenSq > 1e-6 && abs(worldTangent.w) > 0.5) {
        T = T - N * dot(N, T);
        float orthoLenSq = dot(T, T);
        if (orthoLenSq > 1e-6) {
            T *= inversesqrt(orthoLenSq);
            vec3 B = cross(N, T) * (worldTangent.w < 0.0 ? -1.0 : 1.0);
            vec3 res = normalize(mat3(T, B, N) * mapN);
            return res;
        }
    }
    // Fallback: screen-space derivatives of world position and UV
    vec3 dp1 = dFdx(P);
    vec3 dp2 = dFdy(P);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 dT = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 dB = dp2perp * duv1.y + dp1perp * duv2.y;
    float invMax = inversesqrt(max(max(dot(dT, dT), dot(dB, dB)), 1e-16));
    mat3 TBN = mat3(dT * invMax, dB * invMax, N);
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
    if (dot(vWorldPos, uClipPlane.xyz) + uClipPlane.w > 0.0) discard;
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
        if (uDecodeBaseColor != 0) tex.rgb = pow(tex.rgb, vec3(2.2));
        baseSample *= tex;
    }

    float metallic = clamp(uMetallicFactor, 0.0, 1.0);
    float roughness = clamp(uRoughnessFactor, 0.04, 1.0);
    if (uHasMetalRoughTex != 0) {
        vec4 mr = texture(uMetalRoughTex, vUv);
        roughness = clamp(roughness * mr.g, 0.04, 1.0);
        metallic = clamp(metallic * mr.b, 0.0, 1.0);
    }

    if (uHasNormalTex != 0) {
        N = perturbNormal(N, vWorldPos, vUv, vWorldTangent);
    }

    // Specular anti-aliasing: widen highlights where the normal varies within a pixel.
    vec3 dndx = dFdx(N);
    vec3 dndy = dFdy(N);
    float kernel = min(0.5 * (dot(dndx, dndx) + dot(dndy, dndy)), 0.18);
    float alphaSq = roughness * roughness * roughness * roughness;
    float filteredRoughness = sqrt(sqrt(clamp(alphaSq + kernel, 0.0, 1.0)));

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

    float keyShadow = computeShadowFactor(vLightSpacePos, N, uKeyDir);
    vec3 Lo = vec3(0.0);
    // 3-point studio lighting rig (driven by lighting preset + azimuth/elevation)
    Lo += evalDirLight(N, V, uKeyDir, uKeyColor, albedo, metallic, filteredRoughness, F0) * keyShadow;
    Lo += evalDirLight(N, V, uFillDir, uFillColor, albedo, metallic, filteredRoughness, F0);
    Lo += evalDirLight(N, V, uRimDir, uRimColor, albedo, metallic, filteredRoughness, F0);

    vec3 envAmbient;
    vec3 envSpec;
    if (uHasEnvMap != 0) {
        vec2 diffUv = dirToEquirectUv(N, uEnvRotRad);
        vec3 irradiance = textureLod(uIrradianceTex, diffUv, 0.0).rgb;
        vec3 R = reflect(-V, N);
        vec2 specUv = dirToEquirectUv(R, uEnvRotRad);
        vec3 prefiltered = textureLod(uPrefilterTex, specUv, filteredRoughness * uEnvMaxLod).rgb;
        float NdotV = max(dot(N, V), 0.001);
        vec2 brdf = texture(uBrdfLut, vec2(NdotV, filteredRoughness)).rg;
        vec3 F = F0 + (max(vec3(1.0 - filteredRoughness), F0) - F0) * pow(1.0 - NdotV, 5.0);
        vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
        envAmbient = kD * irradiance * albedo * uEnvIntensity;
        envSpec = prefiltered * (F0 * brdf.x + brdf.y) * uEnvIntensity;
    } else {
        // Hemisphere environment ambient + subtle fresnel sheen
        float hemi = N.y * 0.5 + 0.5;
        envAmbient = mix(uGroundColor, uSkyColor, hemi) * albedo * (1.0 - metallic * 0.55) * uAmbientScale;
        float fresnelRim = pow(1.0 - max(dot(N, V), 0.0), 4.0);
        envSpec = mix(uGroundColor, uSkyColor * 1.4, hemi) * fresnelRim * (1.0 - roughness * 0.75) * mix(0.15, 0.65, metallic) * uAmbientScale;
    }

    float ao = 1.0;
    if (uHasOcclusionTex != 0) {
        ao = mix(1.0, texture(uOcclusionTex, vUv).r, clamp(uOcclusionStrength, 0.0, 1.0));
    }

    vec3 emissive = uEmissiveFactor;
    if (uHasEmissiveTex != 0) {
        vec3 emissiveTex = texture(uEmissiveTex, vUv).rgb;
        if (uDecodeEmissive != 0) emissiveTex = pow(emissiveTex, vec3(2.2));
        emissive *= emissiveTex;
    }

    vec3 color = ((envAmbient + envSpec) * ao + Lo + emissive) * exp2(uExposureEv);
    color = agxTonemap(color);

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

const char* kShadowDepthVertexShader = R"(
#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 3) in ivec4 aJoints;
layout(location = 4) in vec4 aWeights;

uniform sampler2D uJointTex;
uniform int uJointBase;
uniform int uJointCount;
uniform int uSkinned;
uniform mat4 uModel;
uniform mat4 uLightSpaceMatrix;
out vec3 vWorldPos;

mat4 fetchJointMatrix(int jointIndex) {
    int idx = uJointBase + clamp(jointIndex, 0, uJointCount - 1);
    int col = (idx & 255) * 4;
    int row = idx >> 8;
    return mat4(
        texelFetch(uJointTex, ivec2(col + 0, row), 0),
        texelFetch(uJointTex, ivec2(col + 1, row), 0),
        texelFetch(uJointTex, ivec2(col + 2, row), 0),
        texelFetch(uJointTex, ivec2(col + 3, row), 0)
    );
}

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    if (uSkinned != 0 && uJointCount > 0) {
        mat4 skin = aWeights.x * fetchJointMatrix(aJoints.x)
                  + aWeights.y * fetchJointMatrix(aJoints.y)
                  + aWeights.z * fetchJointMatrix(aJoints.z)
                  + aWeights.w * fetchJointMatrix(aJoints.w);
        localPos = skin * localPos;
    }
    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    gl_Position = uLightSpaceMatrix * worldPos;
}
)";

const char* kShadowDepthFragmentShader = R"(
#version 330 core
in vec3 vWorldPos;
uniform vec4 uClipPlane;
void main() {
    if (dot(vWorldPos, uClipPlane.xyz) + uClipPlane.w > 0.0) discard;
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

const char* kSkyboxFragmentShader = PV_GLSL_VERSION PV_GLSL_AGX PV_GLSL_EQUIRECT R"(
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
uniform vec2 uJitter;

void main() {
    vec2 ndc = vNdc - uJitter;
    vec3 dir = normalize(uCamForward + uCamRight * (ndc.x * uAspect * uTanHalfFov) + uCamUp * (ndc.y * uTanHalfFov));
    vec3 hdr = textureLod(uEnvTex, dirToEquirectUv(dir, uEnvRotRad), 0.0).rgb * uEnvIntensity * exp2(uExposureEv);
    FragColor = vec4(agxTonemap(hdr), 1.0);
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
    GLint maxTexSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexSize);
    m_maxTextureSize = (maxTexSize > 0) ? static_cast<int>(maxTexSize) : 1024;
    if (!buildShaders()) {
        return false;
    }
    buildGridAndAxes();
    buildAuxGeometry();
    buildShadowMap();
    setupTextureSampling();
    if (!m_envFilter.initialize()) {
        return false;
    }
    m_initialized = true;
    return true;
}

void Renderer::shutdown() {
    if (!m_initialized) return;
    releaseScene();
    releaseEnvironment();
    releaseShadowMap();
    m_envFilter.shutdown();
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
    m_shadowDepthShader.reset();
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

    m_shadowDepthShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_shadowDepthShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kShadowDepthVertexShader) ||
        !m_shadowDepthShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kShadowDepthFragmentShader) ||
        !m_shadowDepthShader->link()) {
        qWarning() << "Shadow depth shader failed:" << m_shadowDepthShader->log();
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
        m_envGpuBytes = 0;
        updateGpuMemoryEstimate();
        return;
    }
    m_envFilter.release();
    if (m_envTexture) {
        glDeleteTextures(1, &m_envTexture);
        m_envTexture = 0;
    }
    m_envGpuBytes = 0;
    updateGpuMemoryEstimate();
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
    m_envFilter.build(m_envTexture, env.width, env.height);
    // GL_RGBA16F = 8 bytes/pixel, mip chain adds ~1/3 overhead.
    m_envGpuBytes = static_cast<uint64_t>(static_cast<double>(env.width) * static_cast<double>(env.height) * 8.0 * 1.3333)
                  + m_envFilter.gpuBytes();
    updateGpuMemoryEstimate();
}

void Renderer::buildShadowMap() {
    m_shadowValid = false;
    releaseShadowMap();
    // initialize() runs inside the first render() call while Qt's viewport FBO is bound.
    // Restore that binding instead of unbinding to 0, which would send later frames
    // to the window's default framebuffer (clipped sliver / missing model).
    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    GLint prevTex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    glGenFramebuffers(1, &m_shadowFbo);
    glGenTextures(1, &m_shadowDepthTex);
    glBindTexture(GL_TEXTURE_2D, m_shadowDepthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, m_shadowMapSize, m_shadowMapSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float borderColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_shadowDepthTex, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        qWarning() << "Shadow map FBO incomplete:" << status;
        releaseShadowMap();
        return;
    }
    m_shadowGpuBytes = static_cast<uint64_t>(m_shadowMapSize) * static_cast<uint64_t>(m_shadowMapSize) * 4ull;
    updateGpuMemoryEstimate();
}

void Renderer::releaseShadowMap() {
    if (m_initialized) {
        if (m_shadowFbo) { glDeleteFramebuffers(1, &m_shadowFbo); }
        if (m_shadowDepthTex) { glDeleteTextures(1, &m_shadowDepthTex); }
    }
    m_shadowFbo = 0;
    m_shadowDepthTex = 0;
    m_shadowGpuBytes = 0;
    updateGpuMemoryEstimate();
}

void Renderer::releaseJointPaletteTexture() {
    if (m_initialized && m_jointPaletteTex) {
        glDeleteTextures(1, &m_jointPaletteTex);
    }
    m_jointPaletteTex = 0;
    m_jointTexRows = 0;
    m_jointPaletteStaging.clear();
    m_skinSlices.clear();
    m_jointPaletteGpuBytes = 0;
    updateGpuMemoryEstimate();
}

void Renderer::uploadSkinPalettes(const SceneModel& model, const std::vector<Mat4>& worldMatrices) {
    m_skinSlices.assign(model.skins.size(), SkinSlice{});
    if (model.skins.empty()) return;

    std::vector<bool> skinUsed(model.skins.size(), false);
    bool anyUsed = false;
    for (const auto& gpu : m_gpuMeshes) {
        if (gpu.skinIndex >= 0 && static_cast<size_t>(gpu.skinIndex) < skinUsed.size()) {
            skinUsed[static_cast<size_t>(gpu.skinIndex)] = true;
            anyUsed = true;
        }
    }
    if (!anyUsed) return;

    m_jointPaletteStaging.clear();
    const size_t maxTotalJoints = std::min<size_t>(
        static_cast<size_t>(std::max(m_maxTextureSize, 1)) * static_cast<size_t>(kJointTexJointsPerRow),
        static_cast<size_t>(INT_MAX));

    for (size_t s = 0; s < model.skins.size(); ++s) {
        if (!skinUsed[s]) continue;
        const std::vector<Mat4> palette = model.evaluateSkinJointMatrices(static_cast<int>(s), worldMatrices);
        if (palette.empty()) continue;
        if (palette.size() > maxTotalJoints || m_jointPaletteStaging.size() > maxTotalJoints - palette.size()) {
            qWarning() << "Skin" << s << "joint count" << palette.size()
                       << "exceeds GL_MAX_TEXTURE_SIZE palette capacity" << maxTotalJoints;
            continue;
        }
        SkinSlice slice;
        slice.base = static_cast<int>(m_jointPaletteStaging.size());
        slice.count = static_cast<int>(palette.size());
        m_jointPaletteStaging.insert(m_jointPaletteStaging.end(), palette.begin(), palette.end());
        m_skinSlices[s] = slice;
    }

    if (m_jointPaletteStaging.empty()) return;

    const int neededRows = static_cast<int>(
        (m_jointPaletteStaging.size() + static_cast<size_t>(kJointTexJointsPerRow) - 1) / static_cast<size_t>(kJointTexJointsPerRow));
    m_jointPaletteStaging.resize(static_cast<size_t>(neededRows) * static_cast<size_t>(kJointTexJointsPerRow), Mat4::identity());

    glActiveTexture(GL_TEXTURE7);
    if (!m_jointPaletteTex) {
        glGenTextures(1, &m_jointPaletteTex);
        glBindTexture(GL_TEXTURE_2D, m_jointPaletteTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    } else {
        glBindTexture(GL_TEXTURE_2D, m_jointPaletteTex);
    }

    GLint prevAlign = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevAlign);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

    if (neededRows > m_jointTexRows) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, kJointTexWidth, neededRows, 0,
                     GL_RGBA, GL_FLOAT, m_jointPaletteStaging.data());
        m_jointTexRows = neededRows;
        m_jointPaletteGpuBytes = static_cast<uint64_t>(kJointTexWidth) * static_cast<uint64_t>(neededRows) * 16ull;
        updateGpuMemoryEstimate();
    } else {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kJointTexWidth, neededRows,
                        GL_RGBA, GL_FLOAT, m_jointPaletteStaging.data());
    }

    glPixelStorei(GL_UNPACK_ALIGNMENT, prevAlign);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

Mat4 Renderer::computeDirectionalLightMatrix(const AABB& bounds, const Vec3& keyDir) {
    const Vec3 center = bounds.valid() ? bounds.center() : Vec3{0.0f, 0.0f, 0.0f};
    const float radius = std::max(bounds.valid() ? bounds.radius() : 1.5f, 0.5f);
    const float extent = radius * 1.45f;
    const Vec3 dir = (keyDir.lengthSquared() > 1e-6f) ? keyDir.normalized() : Vec3{0.5f, 0.75f, 0.5f}.normalized();
    const Vec3 eye = center + dir * (radius * 2.6f);
    const Vec3 up = (std::fabs(dir.y) > 0.96f) ? Vec3{0.0f, 0.0f, 1.0f} : Vec3{0.0f, 1.0f, 0.0f};
    const Mat4 lightView = Mat4::lookAt(eye, center, up);
    const Mat4 lightProj = Mat4::ortho(-extent, extent, -extent, extent, 0.05f, radius * 6.0f);
    return Mat4::multiply(lightProj, lightView);
}

void Renderer::renderShadowMap(
    const SceneModel& model,
    const std::vector<Mat4>& worldMatrices,
    const std::vector<bool>& hiddenNodes,
    const Mat4& lightViewProj,
    const Vec4& clip) {
    if (!m_shadowFbo || !m_shadowDepthTex || !m_shadowDepthShader) return;

    GLint prevFbo = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    GLint prevViewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, prevViewport);

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowFbo);
    glViewport(0, 0, m_shadowMapSize, m_shadowMapSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.0f);

    m_shadowDepthShader->bind();
    m_shadowDepthShader->setUniformValue("uLightSpaceMatrix", toQMatrix(lightViewProj));
    m_shadowDepthShader->setUniformValue("uJointTex", 7);
    m_shadowDepthShader->setUniformValue("uClipPlane", QVector4D(clip.x, clip.y, clip.z, clip.w));
    if (m_jointPaletteTex != 0) {
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, m_jointPaletteTex);
    }

    for (const auto& gpu : m_gpuMeshes) {
        if (model.isNodeHidden(gpu.nodeIndex, hiddenNodes)) continue;
        Mat4 modelMat = Mat4::identity();
        if (gpu.skinIndex < 0 && gpu.nodeIndex >= 0 && static_cast<size_t>(gpu.nodeIndex) < worldMatrices.size()) {
            modelMat = worldMatrices[gpu.nodeIndex];
        }
        m_shadowDepthShader->setUniformValue("uModel", toQMatrix(modelMat));

        const SkinSlice slice = (gpu.skinIndex >= 0 && static_cast<size_t>(gpu.skinIndex) < m_skinSlices.size())
            ? m_skinSlices[static_cast<size_t>(gpu.skinIndex)]
            : SkinSlice{};
        const bool skinned = (m_jointPaletteTex != 0 && slice.count > 0);
        m_shadowDepthShader->setUniformValue("uSkinned", skinned ? 1 : 0);
        if (skinned) {
            m_shadowDepthShader->setUniformValue("uJointBase", slice.base);
            m_shadowDepthShader->setUniformValue("uJointCount", slice.count);
        }

        glBindVertexArray(gpu.vao);
        glDrawElements(GL_TRIANGLES, gpu.indexCount, GL_UNSIGNED_INT, nullptr);
    }

    glBindVertexArray(0);
    if (m_jointPaletteTex != 0) {
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
    }
    m_shadowDepthShader->release();
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
}

void Renderer::renderSkybox(const OrbitCamera& camera, float aspect, const RenderSettings& settings) {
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
    m_skyboxShader->setUniformValue("uEnvRotRad", degToRad(settings.envRotationDeg));
    m_skyboxShader->setUniformValue("uEnvIntensity", settings.envIntensity);
    m_skyboxShader->setUniformValue("uExposureEv", settings.exposureEv);
    m_skyboxShader->setUniformValue("uJitter", QVector2D(settings.jitterNdcX, settings.jitterNdcY));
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

void Renderer::setupTextureSampling() {
    const QOpenGLContext* context = QOpenGLContext::currentContext();
    if (context && context->hasExtension(QByteArrayLiteral("GL_EXT_texture_filter_anisotropic"))) {
        GLfloat maxSupported = 1.0f;
        glGetFloatv(kMaxTextureMaxAnisotropy, &maxSupported);
        m_maxAnisotropy = std::min(maxSupported, 16.0f);
    }
}

// Base colour and emissive textures hold sRGB. A texture that a material also
// reads as data stays linear RGBA8, and the shader decodes its colour use.
void Renderer::findColorTextures(const SceneModel& model) {
    std::vector<bool> color(model.textures.size(), false);
    std::vector<bool> data(model.textures.size(), false);
    const auto mark = [](std::vector<bool>& flags, int index) {
        if (index >= 0 && static_cast<size_t>(index) < flags.size()) flags[static_cast<size_t>(index)] = true;
    };
    for (const auto& mat : model.materials) {
        mark(color, mat.baseColorTexture);
        mark(color, mat.emissiveTexture);
        mark(data, mat.normalTexture);
        mark(data, mat.metallicRoughnessTexture);
        mark(data, mat.occlusionTexture);
    }
    m_textureIsSrgb.assign(model.textures.size(), false);
    for (size_t i = 0; i < model.textures.size(); ++i) {
        m_textureIsSrgb[i] = color[i] && !data[i];
    }
}

void Renderer::releaseScene() {
    m_shadowValid = false;
    m_pendingSource.reset();
    m_nextPendingMesh = 0;
    m_nextPendingTexture = 0;
    releaseJointPaletteTexture();
    if (!m_initialized) {
        m_gpuMeshes.clear();
        m_gpuTextures.clear();
        m_meshGpuBytes = 0;
        m_textureGpuBytes = 0;
        updateGpuMemoryEstimate();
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
    m_meshGpuBytes = 0;
    m_textureGpuBytes = 0;
    updateGpuMemoryEstimate();
}

void Renderer::uploadScene(std::shared_ptr<const SceneModel> modelPtr) {
    if (!m_initialized || !modelPtr) return;
    releaseScene();
    const SceneModel& model = *modelPtr;

    // Every texture gets a 1x1 white placeholder now so material slots are valid
    // immediately; the real pixels are streamed in by uploadPendingTextures().
    static const uint8_t kPlaceholderPixel[4] = {255, 255, 255, 255};
    m_gpuTextures.reserve(model.textures.size());
    findColorTextures(model);
    for (size_t ti = 0; ti < model.textures.size(); ++ti) {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, kPlaceholderPixel);
        glGenerateMipmap(GL_TEXTURE_2D);
        if (m_maxAnisotropy > 1.0f) {
            glTexParameterf(GL_TEXTURE_2D, kTextureMaxAnisotropy, m_maxAnisotropy);
        }
        m_gpuTextures.push_back(id);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    m_pendingSource = modelPtr;
    m_nextPendingTexture = 0;
    m_nextPendingMesh = 0;
    m_gpuMeshes.reserve(model.meshes.size());
    updateGpuMemoryEstimate();
}

uint64_t Renderer::uploadMesh(const SceneModel& model, size_t mi) {
    const auto& mesh = model.meshes[mi];
    if (mesh.vertices.empty() || mesh.indices.empty()) return 0;
    {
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
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, tangent)));

        m_meshGpuBytes += static_cast<uint64_t>(mesh.vertices.size()) * sizeof(Vertex)
                        + static_cast<uint64_t>(mesh.indices.size()) * sizeof(uint32_t);
        m_gpuMeshes.push_back(gpu);
    }
    glBindVertexArray(0);
    return static_cast<uint64_t>(mesh.vertices.size()) * sizeof(Vertex)
         + static_cast<uint64_t>(mesh.indices.size()) * sizeof(uint32_t);
}

void Renderer::uploadPendingResources(int maxTextures, uint64_t meshBudgetBytes) {
    if (!m_initialized || !m_pendingSource) return;
    const SceneModel& model = *m_pendingSource;

    // One kind of work per frame so a frame never stacks a mesh chunk on a texture
    // upload: meshes first (within the byte budget), then textures.
    const bool meshTurn = m_nextPendingMesh < model.meshes.size();
    if (meshTurn) {
        uint64_t meshBytes = 0;
        while (m_nextPendingMesh < model.meshes.size() && (meshBytes == 0 || meshBytes < meshBudgetBytes)) {
            meshBytes += uploadMesh(model, m_nextPendingMesh);
            ++m_nextPendingMesh;
        }
    }

    const auto& textures = model.textures;
    int uploaded = 0;
    while (!meshTurn && uploaded < maxTextures && m_nextPendingTexture < textures.size()) {
        const auto& tex = textures[m_nextPendingTexture];
        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[m_nextPendingTexture]);
        const GLint format = m_textureIsSrgb[m_nextPendingTexture] ? GL_SRGB8_ALPHA8 : GL_RGBA8;
        glTexImage2D(GL_TEXTURE_2D, 0, format, tex.width, tex.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, tex.pixels.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        m_textureGpuBytes += static_cast<uint64_t>(static_cast<double>(tex.width) * static_cast<double>(tex.height) * 4.0 * 1.3333);
        ++m_nextPendingTexture;
        ++uploaded;
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    if (m_nextPendingMesh >= model.meshes.size() && m_nextPendingTexture >= textures.size()) {
        m_pendingSource.reset();
        m_nextPendingMesh = 0;
        m_nextPendingTexture = 0;
    }
    updateGpuMemoryEstimate();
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
    QElapsedTimer frameTimer;
    frameTimer.start();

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
    Mat4 proj = camera.projectionMatrix(aspect);
    for (int col = 0; col < 4; ++col) {
        proj.m[col * 4 + 0] += settings.jitterNdcX * proj.m[col * 4 + 3];
        proj.m[col * 4 + 1] += settings.jitterNdcY * proj.m[col * 4 + 3];
    }
    const Mat4 viewProjMat = Mat4::multiply(proj, view);
    const QMatrix4x4 viewProj = toQMatrix(viewProjMat);
    const float envRotRad = degToRad(settings.envRotationDeg);
    const LightingRig rig = evaluateLightingRig(settings.lightingPreset, settings.lightAzimuthDeg, settings.lightElevationDeg);

    // Optional equirectangular HDR skybox backdrop
    if (settings.showSkybox && !settings.transparentBg && m_envTexture != 0) {
        renderSkybox(camera, aspect, settings);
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
        m_lastFrameMs = static_cast<double>(frameTimer.nsecsElapsed()) * 1e-6;
        return;
    }

    const std::vector<Mat4> worldMatrices = model->evaluateNodeWorldMatrices(animationIndex, animationTimeSec);

    // Update dynamic morphed vertex buffers before shadow + main passes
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
                m_shadowValid = false;
            }
            gpu.lastMorphWeights = weights;
        }
    }

    uploadSkinPalettes(*model, worldMatrices);

    const bool useShadowMap = (m_shadowFbo != 0 && m_shadowDepthTex != 0 && settings.showGroundShadow && settings.shadingMode == ShadingMode::MaterialPreview);
    const Mat4 lightSpaceMat = computeDirectionalLightMatrix(model->bounds, rig.keyDir);
    // Skinned poses follow from the node matrices, so these cover animation too.
    const auto sameMatrix = [](const Mat4& a, const Mat4& b) {
        return std::memcmp(a.m, b.m, sizeof(a.m)) == 0;
    };
    const bool shadowStale = !m_shadowValid
        || m_shadowMeshCount != m_gpuMeshes.size()
        || std::memcmp(&m_shadowClip, &settings.clip, sizeof(Vec4)) != 0
        || m_shadowHiddenNodes != hiddenNodes
        || !sameMatrix(m_shadowLightMat, lightSpaceMat)
        || !std::equal(worldMatrices.begin(), worldMatrices.end(),
                       m_shadowWorldMatrices.begin(), m_shadowWorldMatrices.end(), sameMatrix);
    if (useShadowMap && shadowStale) {
        renderShadowMap(*model, worldMatrices, hiddenNodes, lightSpaceMat, settings.clip);
        m_shadowClip = settings.clip;
        m_shadowValid = true;
        m_shadowLightMat = lightSpaceMat;
        m_shadowWorldMatrices = worldMatrices;
        m_shadowHiddenNodes = hiddenNodes;
        m_shadowMeshCount = m_gpuMeshes.size();
    }

    // Soft ground contact shadow plane under model bounds
    if (settings.showGroundShadow && settings.shadingMode != ShadingMode::Wireframe) {
        renderGroundShadow(viewProjMat, model->bounds, rig, settings.bgPreset);
    }

    const Vec3 eye = camera.eyePosition();

    glPolygonMode(GL_FRONT_AND_BACK, (settings.shadingMode == ShadingMode::Wireframe) ? GL_LINE : GL_FILL);

    m_pbrShader->bind();
    m_pbrShader->setUniformValue("uViewProj", viewProj);
    m_pbrShader->setUniformValue("uLightSpaceMatrix", toQMatrix(lightSpaceMat));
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
    m_pbrShader->setUniformValue("uPrefilterTex", 3);
    m_pbrShader->setUniformValue("uIrradianceTex", 8);
    m_pbrShader->setUniformValue("uBrdfLut", 9);
    m_pbrShader->setUniformValue("uSampleIndex", settings.sampleIndex);
    m_pbrShader->setUniformValue("uClipPlane", QVector4D(settings.clip.x, settings.clip.y, settings.clip.z, settings.clip.w));
    m_pbrShader->setUniformValue("uShadowMap", 4);
    m_pbrShader->setUniformValue("uEmissiveTex", 5);
    m_pbrShader->setUniformValue("uOcclusionTex", 6);
    m_pbrShader->setUniformValue("uJointTex", 7);
    m_pbrShader->setUniformValue("uHasShadowMap", useShadowMap ? 1 : 0);
    m_pbrShader->setUniformValue("uHasEnvMap", (m_envTexture != 0) ? 1 : 0);
    m_pbrShader->setUniformValue("uEnvIntensity", settings.envIntensity);
    m_pbrShader->setUniformValue("uEnvRotRad", envRotRad);
    m_pbrShader->setUniformValue("uEnvMaxLod", static_cast<float>(EnvironmentFilter::kPrefilterMaxLevel));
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
        glBindTexture(GL_TEXTURE_2D, m_envFilter.prefiltered());
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, m_envFilter.irradiance());
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, m_envFilter.brdfLut());
    }
    if (useShadowMap) {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, m_shadowDepthTex);
    }
    if (m_jointPaletteTex != 0) {
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, m_jointPaletteTex);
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

            const SkinSlice slice = (gpu.skinIndex >= 0 && static_cast<size_t>(gpu.skinIndex) < m_skinSlices.size())
                ? m_skinSlices[static_cast<size_t>(gpu.skinIndex)]
                : SkinSlice{};
            const bool skinned = (m_jointPaletteTex != 0 && slice.count > 0);
            m_pbrShader->setUniformValue("uSkinned", skinned ? 1 : 0);
            if (skinned) {
                m_pbrShader->setUniformValue("uJointBase", slice.base);
                m_pbrShader->setUniformValue("uJointCount", slice.count);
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
                    const bool hasEmissive = mat->emissiveTexture >= 0 && static_cast<size_t>(mat->emissiveTexture) < m_gpuTextures.size();
                    const bool hasOcclusion = mat->occlusionTexture >= 0 && static_cast<size_t>(mat->occlusionTexture) < m_gpuTextures.size();

                    m_pbrShader->setUniformValue("uHasBaseColorTex", hasBase ? 1 : 0);
                    m_pbrShader->setUniformValue("uDecodeBaseColor", (hasBase && !m_textureIsSrgb[mat->baseColorTexture]) ? 1 : 0);
                    m_pbrShader->setUniformValue("uDecodeEmissive", (hasEmissive && !m_textureIsSrgb[mat->emissiveTexture]) ? 1 : 0);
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
                    m_pbrShader->setUniformValue("uHasEmissiveTex", hasEmissive ? 1 : 0);
                    if (hasEmissive) {
                        glActiveTexture(GL_TEXTURE5);
                        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[mat->emissiveTexture]);
                    }
                    m_pbrShader->setUniformValue("uHasOcclusionTex", hasOcclusion ? 1 : 0);
                    m_pbrShader->setUniformValue("uOcclusionStrength", mat->occlusionStrength);
                    if (hasOcclusion) {
                        glActiveTexture(GL_TEXTURE6);
                        glBindTexture(GL_TEXTURE_2D, m_gpuTextures[mat->occlusionTexture]);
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
                    m_pbrShader->setUniformValue("uHasEmissiveTex", 0);
                    m_pbrShader->setUniformValue("uHasOcclusionTex", 0);
                    m_pbrShader->setUniformValue("uOcclusionStrength", 1.0f);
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
    if (settings.wireframeOverlay && settings.shadingMode != ShadingMode::Wireframe) {
        drawMeshes(true);
    }

    glBindVertexArray(0);
    if (m_envTexture != 0) {
        for (GLenum unit : {GL_TEXTURE3, GL_TEXTURE8, GL_TEXTURE9}) {
            glActiveTexture(unit);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    if (useShadowMap) {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (m_jointPaletteTex != 0) {
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_pbrShader->release();
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (settings.showBoundingBox && model->bounds.valid()) {
        renderBoundingBox(viewProj, model->bounds);
    }
    m_lastFrameMs = static_cast<double>(frameTimer.nsecsElapsed()) * 1e-6;
}

} // namespace pv
