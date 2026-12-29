#include "EnvironmentFilter.h"
#include "ShaderCommon.h"

#include <QDebug>
#include <algorithm>

namespace pv {

namespace {

constexpr int kBrdfSize = 256;
constexpr int kIrradianceWidth = 64;
constexpr int kIrradianceHeight = 32;

const char* kFullscreenVertex = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

#define PV_GLSL_SAMPLING R"(
const float PI = 3.14159265359;

vec2 hammersley(uint i, uint n) {
    uint b = i;
    b = (b << 16u) | (b >> 16u);
    b = ((b & 0x55555555u) << 1u) | ((b & 0xAAAAAAAAu) >> 1u);
    b = ((b & 0x33333333u) << 2u) | ((b & 0xCCCCCCCCu) >> 2u);
    b = ((b & 0x0F0F0F0Fu) << 4u) | ((b & 0xF0F0F0F0u) >> 4u);
    b = ((b & 0x00FF00FFu) << 8u) | ((b & 0xFF00FF00u) >> 8u);
    return vec2(float(i) / float(n), float(b) * 2.3283064365386963e-10);
}

// GGX half vector around +Z.
vec3 sampleGGX(vec2 xi, float roughness) {
    float a = roughness * roughness;
    float phi = 2.0 * PI * xi.x;
    float cosT = sqrt((1.0 - xi.y) / (1.0 + (a * a - 1.0) * xi.y));
    float sinT = sqrt(max(1.0 - cosT * cosT, 0.0));
    return vec3(cos(phi) * sinT, sin(phi) * sinT, cosT);
}

mat3 basisAround(vec3 n) {
    vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 t = normalize(cross(up, n));
    return mat3(t, cross(n, t), n);
}

// Inverse of dirToEquirectUv with no rotation.
vec3 equirectUvToDir(vec2 uv) {
    float phi = (uv.x - 0.5) * 2.0 * PI;
    float theta = (0.5 - uv.y) * PI;
    return vec3(cos(theta) * cos(phi), sin(theta), cos(theta) * sin(phi));
}
)"

const char* kBrdfFragment = PV_GLSL_VERSION PV_GLSL_SAMPLING R"(
in vec2 vUv;
out vec4 FragColor;

float gSchlickIbl(float nx, float roughness) {
    float k = (roughness * roughness) / 2.0;
    return nx / (nx * (1.0 - k) + k);
}

void main() {
    float NdotV = max(vUv.x, 0.001);
    float roughness = vUv.y;
    vec3 V = vec3(sqrt(1.0 - NdotV * NdotV), 0.0, NdotV);
    float scale = 0.0;
    float bias = 0.0;
    const uint N = 512u;
    for (uint i = 0u; i < N; ++i) {
        vec3 H = sampleGGX(hammersley(i, N), roughness);
        vec3 L = 2.0 * dot(V, H) * H - V;
        if (L.z <= 0.0) continue;
        float NdotH = max(H.z, 0.0);
        float VdotH = max(dot(V, H), 0.0);
        float G = gSchlickIbl(NdotV, roughness) * gSchlickIbl(L.z, roughness);
        float Gvis = (G * VdotH) / max(NdotH * NdotV, 1e-5);
        float Fc = pow(1.0 - VdotH, 5.0);
        scale += (1.0 - Fc) * Gvis;
        bias += Fc * Gvis;
    }
    FragColor = vec4(scale / float(N), bias / float(N), 0.0, 1.0);
}
)";

const char* kPrefilterFragment = PV_GLSL_VERSION PV_GLSL_SAMPLING PV_GLSL_EQUIRECT R"(
in vec2 vUv;
out vec4 FragColor;
uniform sampler2D uSource;
uniform float uRoughness;
uniform float uSourceTexels; // texels in source mip 0
uniform float uMirrorLod;

void main() {
    vec3 N = equirectUvToDir(vUv);
    if (uRoughness <= 0.0) {
        FragColor = vec4(textureLod(uSource, dirToEquirectUv(N, 0.0), uMirrorLod).rgb, 1.0);
        return;
    }
    mat3 basis = basisAround(N);
    float a2 = pow(uRoughness, 4.0);
    vec3 sum = vec3(0.0);
    float weight = 0.0;
    const uint COUNT = 256u;
    for (uint i = 0u; i < COUNT; ++i) {
        vec3 H = basis * sampleGGX(hammersley(i, COUNT), uRoughness);
        vec3 L = 2.0 * dot(N, H) * H - N;
        float NdotL = dot(N, L);
        if (NdotL <= 0.0) continue;
        // Filtered importance sampling: read a blurrier source mip for unlikely directions.
        float NdotH = max(dot(N, H), 0.0);
        float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
        float pdf = a2 / (PI * d * d) * 0.25 + 1e-6;
        float sampleAngle = 1.0 / (float(COUNT) * pdf);
        float texelAngle = 4.0 * PI / uSourceTexels;
        float lod = 0.5 * log2(sampleAngle / texelAngle) + 1.0;
        sum += textureLod(uSource, dirToEquirectUv(L, 0.0), max(lod, 0.0)).rgb * NdotL;
        weight += NdotL;
    }
    FragColor = vec4(sum / max(weight, 1e-5), 1.0);
}
)";

const char* kIrradianceFragment = PV_GLSL_VERSION PV_GLSL_SAMPLING PV_GLSL_EQUIRECT R"(
in vec2 vUv;
out vec4 FragColor;
uniform sampler2D uSource;
uniform float uSourceTexels;

void main() {
    mat3 basis = basisAround(equirectUvToDir(vUv));
    vec3 sum = vec3(0.0);
    const uint COUNT = 512u;
    float lod = max(0.5 * log2(uSourceTexels / float(COUNT)) + 1.0, 0.0);
    for (uint i = 0u; i < COUNT; ++i) {
        vec2 xi = hammersley(i, COUNT);
        float r = sqrt(xi.y);
        float phi = 2.0 * PI * xi.x;
        vec3 L = basis * vec3(r * cos(phi), r * sin(phi), sqrt(1.0 - xi.y));
        sum += textureLod(uSource, dirToEquirectUv(L, 0.0), lod).rgb;
    }
    // Cosine-weighted samples: the mean is irradiance / PI, ready to multiply by albedo.
    FragColor = vec4(sum / float(COUNT), 1.0);
}
)";

std::unique_ptr<QOpenGLShaderProgram> makeProgram(const char* fragment) {
    auto program = std::make_unique<QOpenGLShaderProgram>();
    if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, kFullscreenVertex) ||
        !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment) ||
        !program->link()) {
        qWarning() << "Environment filter shader failed:" << program->log();
        return nullptr;
    }
    return program;
}

} // namespace

bool EnvironmentFilter::initialize() {
    if (!initializeOpenGLFunctions()) return false;
    m_brdfShader = makeProgram(kBrdfFragment);
    m_prefilterShader = makeProgram(kPrefilterFragment);
    m_irradianceShader = makeProgram(kIrradianceFragment);
    if (!m_brdfShader || !m_prefilterShader || !m_irradianceShader) return false;
    glGenFramebuffers(1, &m_fbo);
    glGenVertexArrays(1, &m_vao);

    GLint prevTex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    glGenTextures(1, &m_brdfLut);
    glBindTexture(GL_TEXTURE_2D, m_brdfLut);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, kBrdfSize, kBrdfSize, 0, GL_RG, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));

    m_brdfShader->bind();
    drawInto(m_brdfLut, 0, kBrdfSize, kBrdfSize);
    m_brdfShader->release();
    return true;
}

void EnvironmentFilter::drawInto(GLuint texture, int level, int width, int height) {
    GLint prevFbo = 0;
    GLint prevViewport[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
    glGetIntegerv(GL_VIEWPORT, prevViewport);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, level);
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(prevFbo));
    glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
}

void EnvironmentFilter::build(GLuint sourceTex, int sourceWidth, int sourceHeight) {
    release();
    if (!sourceTex || !m_prefilterShader || !m_irradianceShader) return;
    const float texels = static_cast<float>(sourceWidth) * static_cast<float>(sourceHeight);

    const auto allocate = [&](GLuint& tex, int width, int height, int maxLevel) {
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        for (int level = 0; level <= maxLevel; ++level) {
            glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA16F, std::max(width >> level, 1),
                         std::max(height >> level, 1), 0, GL_RGBA, GL_FLOAT, nullptr);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, maxLevel);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, maxLevel > 0 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };

    GLint prevTex = 0;
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
    allocate(m_prefiltered, kPrefilterWidth, kPrefilterHeight, kPrefilterMaxLevel);
    allocate(m_irradiance, kIrradianceWidth, kIrradianceHeight, 0);
    glBindTexture(GL_TEXTURE_2D, sourceTex);

    m_prefilterShader->bind();
    m_prefilterShader->setUniformValue("uSource", 0);
    m_prefilterShader->setUniformValue("uSourceTexels", texels);
    m_prefilterShader->setUniformValue("uMirrorLod",
        std::max(std::log2(static_cast<float>(sourceWidth) / static_cast<float>(kPrefilterWidth)), 0.0f));
    for (int level = 0; level <= kPrefilterMaxLevel; ++level) {
        m_prefilterShader->setUniformValue("uRoughness",
            static_cast<float>(level) / static_cast<float>(kPrefilterMaxLevel));
        drawInto(m_prefiltered, level, kPrefilterWidth >> level, kPrefilterHeight >> level);
    }
    m_prefilterShader->release();

    m_irradianceShader->bind();
    m_irradianceShader->setUniformValue("uSource", 0);
    m_irradianceShader->setUniformValue("uSourceTexels", texels);
    drawInto(m_irradiance, 0, kIrradianceWidth, kIrradianceHeight);
    m_irradianceShader->release();

    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prevTex));
}

uint64_t EnvironmentFilter::gpuBytes() const {
    uint64_t bytes = m_brdfLut ? static_cast<uint64_t>(kBrdfSize) * kBrdfSize * 4 : 0;
    if (m_prefiltered) bytes += static_cast<uint64_t>(kPrefilterWidth) * kPrefilterHeight * 8 * 4 / 3;
    if (m_irradiance) bytes += static_cast<uint64_t>(kIrradianceWidth) * kIrradianceHeight * 8;
    return bytes;
}

void EnvironmentFilter::release() {
    if (m_prefiltered) { glDeleteTextures(1, &m_prefiltered); m_prefiltered = 0; }
    if (m_irradiance) { glDeleteTextures(1, &m_irradiance); m_irradiance = 0; }
}

void EnvironmentFilter::shutdown() {
    if (!m_fbo) return;
    release();
    if (m_brdfLut) { glDeleteTextures(1, &m_brdfLut); m_brdfLut = 0; }
    glDeleteFramebuffers(1, &m_fbo); m_fbo = 0;
    glDeleteVertexArrays(1, &m_vao); m_vao = 0;
    m_brdfShader.reset();
    m_prefilterShader.reset();
    m_irradianceShader.reset();
}

} // namespace pv
