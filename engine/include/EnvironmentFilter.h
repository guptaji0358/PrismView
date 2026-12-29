#pragma once

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <memory>

namespace pv {

// Split-sum image based lighting: a BRDF lookup table, a GGX-prefiltered
// environment (roughness stored per mip level) and a diffuse irradiance map.
// All maps are equirectangular. Callers keep their framebuffer and viewport.
class EnvironmentFilter : protected QOpenGLFunctions_3_3_Core {
public:
    static constexpr int kPrefilterWidth = 512;
    static constexpr int kPrefilterHeight = 256;
    static constexpr int kPrefilterMaxLevel = 5;

    bool initialize();
    void shutdown();

    // sourceTex must be an equirectangular texture with a full mip chain.
    void build(GLuint sourceTex, int sourceWidth, int sourceHeight);
    void release();

    GLuint brdfLut() const { return m_brdfLut; }
    GLuint prefiltered() const { return m_prefiltered; }
    GLuint irradiance() const { return m_irradiance; }
    uint64_t gpuBytes() const;

private:
    void drawInto(GLuint texture, int level, int width, int height);

    std::unique_ptr<QOpenGLShaderProgram> m_brdfShader;
    std::unique_ptr<QOpenGLShaderProgram> m_prefilterShader;
    std::unique_ptr<QOpenGLShaderProgram> m_irradianceShader;
    GLuint m_fbo = 0;
    GLuint m_vao = 0;
    GLuint m_brdfLut = 0;
    GLuint m_prefiltered = 0;
    GLuint m_irradiance = 0;
};

} // namespace pv
