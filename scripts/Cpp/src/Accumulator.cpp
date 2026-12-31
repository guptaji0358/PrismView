#include "Accumulator.h"

#include <QDebug>

namespace pv {

namespace {

const char* kCopyVertex = R"(#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

const char* kCopyFragment = R"(#version 330 core
uniform sampler2D uSource;
out vec4 FragColor;
void main() {
    FragColor = texelFetch(uSource, ivec2(gl_FragCoord.xy), 0);
}
)";

float halton(int index, int base) {
    float fraction = 1.0f;
    float result = 0.0f;
    for (int i = index; i > 0; i /= base) {
        fraction /= static_cast<float>(base);
        result += fraction * static_cast<float>(i % base);
    }
    return result;
}

} // namespace

void Accumulator::jitter(int index, int width, int height, float& ndcX, float& ndcY) {
    ndcX = 0.0f;
    ndcY = 0.0f;
    if (index <= 0 || width <= 0 || height <= 0) return;
    ndcX = (halton(index, 2) - 0.5f) * 2.0f / static_cast<float>(width);
    ndcY = (halton(index, 3) - 0.5f) * 2.0f / static_cast<float>(height);
}

bool Accumulator::initialize() {
    if (!initializeOpenGLFunctions()) return false;
    m_copyShader = std::make_unique<QOpenGLShaderProgram>();
    if (!m_copyShader->addShaderFromSourceCode(QOpenGLShader::Vertex, kCopyVertex) ||
        !m_copyShader->addShaderFromSourceCode(QOpenGLShader::Fragment, kCopyFragment) ||
        !m_copyShader->link()) {
        qWarning() << "Accumulation shader failed:" << m_copyShader->log();
        m_copyShader.reset();
        return false;
    }
    glGenVertexArrays(1, &m_vao);
    return true;
}

void Accumulator::allocate(int width, int height) {
    if (width == m_width && height == m_height) return;
    releaseBuffers();
    m_width = width;
    m_height = height;

    const auto make = [&](GLuint& fbo, GLuint& tex, GLint format) {
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    };
    glActiveTexture(GL_TEXTURE0);
    make(m_resolveFbo, m_resolveTex, GL_RGBA8); // must match the source to resolve MSAA
    // Integer, not float: on Intel UHD a float target recreated after a resize read back
    // as garbage (magenta specks). 16 bits keeps the precision the average needs.
    make(m_accumFbo, m_accumTex, GL_RGBA16);
    glBindTexture(GL_TEXTURE_2D, 0);
}

// Resolve `target` and blend it into the running average with the given weight.
void Accumulator::copyIn(GLuint target, float weight) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_resolveFbo);
    glBlitFramebuffer(0, 0, m_width, m_height, 0, 0, m_width, m_height, GL_COLOR_BUFFER_BIT, GL_NEAREST);

    glBindFramebuffer(GL_FRAMEBUFFER, m_accumFbo);
    glViewport(0, 0, m_width, m_height);
    glDisable(GL_DEPTH_TEST);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_BLEND);
    glBlendColor(0.0f, 0.0f, 0.0f, weight);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    m_copyShader->bind();
    m_copyShader->setUniformValue("uSource", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_resolveTex);
    glBindVertexArray(m_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDisable(GL_BLEND);
}

void Accumulator::begin(GLuint target, int width, int height) {
    if (!m_copyShader || width <= 0 || height <= 0) return;
    allocate(width, height);
    copyIn(target, 1.0f);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_copyShader->release();
    glBindFramebuffer(GL_FRAMEBUFFER, target);
}

void Accumulator::add(GLuint target, int index) {
    if (!m_copyShader || !m_accumTex || index < 1) return;
    copyIn(target, 1.0f / static_cast<float>(index + 1));
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glBindTexture(GL_TEXTURE_2D, m_accumTex);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_copyShader->release();
}

void Accumulator::releaseBuffers() {
    if (m_resolveFbo) { glDeleteFramebuffers(1, &m_resolveFbo); m_resolveFbo = 0; }
    if (m_accumFbo) { glDeleteFramebuffers(1, &m_accumFbo); m_accumFbo = 0; }
    if (m_resolveTex) { glDeleteTextures(1, &m_resolveTex); m_resolveTex = 0; }
    if (m_accumTex) { glDeleteTextures(1, &m_accumTex); m_accumTex = 0; }
    m_width = 0;
    m_height = 0;
}

void Accumulator::shutdown() {
    if (!m_vao) return;
    releaseBuffers();
    glDeleteVertexArrays(1, &m_vao); m_vao = 0;
    m_copyShader.reset();
}

} // namespace pv
