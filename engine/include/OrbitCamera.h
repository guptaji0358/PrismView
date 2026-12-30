#pragma once

#include "MathTypes.h"

namespace pv {

enum class CameraPreset {
    Isometric = 0,
    Front,
    Back,
    Left,
    Right,
    Top,
    Bottom
};

class OrbitCamera {
public:
    OrbitCamera();

    void orbit(float deltaX, float deltaY);
    void rotateYaw(float deltaDeg);
    void pan(float deltaX, float deltaY, float viewportHeight);
    void zoom(float wheelSteps);
    void reset();
    void fitToBounds(const AABB& bounds, float viewportAspect);
    void applyPreset(CameraPreset preset);

    void setOrthographic(bool ortho) { m_ortho = ortho; }
    bool isOrthographic() const { return m_ortho; }

    void setFovDegrees(float deg) { m_fovDeg = std::clamp(deg, 15.0f, 100.0f); }
    float fovDegrees() const { return m_fovDeg; }

    Vec3 target() const { return m_target; }
    float distance() const { return m_distance; }
    float yawDegrees() const { return m_yawDeg; }
    float pitchDegrees() const { return m_pitchDeg; }

    Vec3 eyePosition() const;
    Mat4 viewMatrix() const;
    Mat4 projectionMatrix(float aspect) const;

private:
    Vec3 m_target{0.0f, 0.0f, 0.0f};
    float m_distance = 5.0f;
    float m_yawDeg = 35.0f;
    float m_pitchDeg = 24.0f;
    float m_fovDeg = 45.0f;
    float m_radius = 0.0f;         // radius of the fitted model, 0 when none
    float m_maxDistance = 1000.0f; // zoom-out limit, grows with the fitted model
    bool m_ortho = false;
};

} // namespace pv
