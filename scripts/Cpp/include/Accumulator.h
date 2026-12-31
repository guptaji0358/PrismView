#pragma once

#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <memory>

namespace pv {

// Averages jittered frames while nothing changes, like Blender's viewport samples.
// The first sample is the ordinary frame, so moving the camera costs nothing extra.
// Frames are read from and written back to the caller's framebuffer (MSAA or not),
// which must be an RGBA8 colour buffer of the given size.
class Accumulator : protected QOpenGLFunctions_3_3_Core {
public:
    static constexpr int kSamples = 32;

    bool initialize();
    void shutdown();

    // Store the frame now in `target` as sample 0.
    void begin(GLuint target, int width, int height);
    // Blend the frame now in `target` as sample `index` (>= 1), then write the
    // running average back into `target`.
    void add(GLuint target, int index);

    // Sub-pixel offset of sample `index` in normalized device coordinates.
    static void jitter(int index, int width, int height, float& ndcX, float& ndcY);

private:
    void copyIn(GLuint target, float weight);
    void allocate(int width, int height);
    void releaseBuffers();

    std::unique_ptr<QOpenGLShaderProgram> m_copyShader;
    GLuint m_vao = 0;
    GLuint m_resolveFbo = 0;
    GLuint m_resolveTex = 0;
    GLuint m_accumFbo = 0;
    GLuint m_accumTex = 0;
    int m_width = 0;
    int m_height = 0;
};

} // namespace pv
