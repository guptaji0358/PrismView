#include "OrbitCamera.h"

namespace pv {

OrbitCamera::OrbitCamera() {
    reset();
}

void OrbitCamera::orbit(float deltaX, float deltaY) {
    constexpr float kSensitivity = 0.42f;
    m_yawDeg -= deltaX * kSensitivity;
    m_pitchDeg = std::clamp(m_pitchDeg + deltaY * kSensitivity, -89.0f, 89.0f);
}

void OrbitCamera::rotateYaw(float deltaDeg) {
    m_yawDeg += deltaDeg;
    if (m_yawDeg > 180.0f) m_yawDeg -= 360.0f;
    if (m_yawDeg < -180.0f) m_yawDeg += 360.0f;
}

void OrbitCamera::pan(float deltaX, float deltaY, float viewportHeight) {
    const float h = std::max(viewportHeight, 1.0f);
    const float worldPerPixel = (2.0f * m_distance * std::tan(degToRad(m_fovDeg) * 0.5f)) / h;

    const Vec3 eye = eyePosition();
    const Vec3 forward = (m_target - eye).normalized();
    Vec3 right = Vec3::cross(forward, {0.0f, 1.0f, 0.0f});
    if (right.lengthSquared() < 1e-6f) {
        right = {1.0f, 0.0f, 0.0f};
    } else {
        right = right.normalized();
    }
    const Vec3 up = Vec3::cross(right, forward).normalized();

    m_target += right * (-deltaX * worldPerPixel);
    m_target += up * (deltaY * worldPerPixel);
}

void OrbitCamera::zoom(float wheelSteps) {
    const float factor = std::pow(0.87f, wheelSteps);
    m_distance = std::clamp(m_distance * factor, 0.05f, m_maxDistance);
}

void OrbitCamera::reset() {
    m_target = {0.0f, 0.0f, 0.0f};
    m_distance = 5.0f;
    m_yawDeg = 35.0f;
    m_pitchDeg = 24.0f;
    m_radius = 0.0f;
    m_maxDistance = 1000.0f;
}

void OrbitCamera::fitToBounds(const AABB& bounds, float viewportAspect) {
    if (!bounds.valid()) {
        reset();
        return;
    }
    m_target = bounds.center();
    const float r = std::max(bounds.radius(), 0.05f);
    const float halfFovY = degToRad(m_fovDeg) * 0.5f;
    const float tanY = std::tan(halfFovY);
    const float halfFovX = std::atan(tanY * std::max(viewportAspect, 0.25f));
    const float sinMin = std::sin(std::min(halfFovY, halfFovX));
    // STL and OBJ files are often in millimetres, so a model can be thousands of units across.
    // The upper bound only keeps absurd coordinates finite.
    m_radius = std::min(r, 1.0e9f);
    m_distance = std::max((m_radius / std::max(sinMin, 0.1f)) * 1.18f, 0.15f);
    m_maxDistance = std::max(m_distance * 10.0f, 1000.0f);
}

void OrbitCamera::applyPreset(CameraPreset preset) {
    switch (preset) {
        case CameraPreset::Front:
            m_yawDeg = 0.0f;
            m_pitchDeg = 0.0f;
            break;
        case CameraPreset::Back:
            m_yawDeg = 180.0f;
            m_pitchDeg = 0.0f;
            break;
        case CameraPreset::Left:
            m_yawDeg = -90.0f;
            m_pitchDeg = 0.0f;
            break;
        case CameraPreset::Right:
            m_yawDeg = 90.0f;
            m_pitchDeg = 0.0f;
            break;
        case CameraPreset::Top:
            m_yawDeg = 0.0f;
            m_pitchDeg = 88.5f;
            break;
        case CameraPreset::Bottom:
            m_yawDeg = 0.0f;
            m_pitchDeg = -88.5f;
            break;
        case CameraPreset::Isometric:
        default:
            m_yawDeg = 35.0f;
            m_pitchDeg = 24.0f;
            break;
    }
}

Vec3 OrbitCamera::eyePosition() const {
    const float yaw = degToRad(m_yawDeg);
    const float pitch = degToRad(m_pitchDeg);
    const float cosP = std::cos(pitch);
    return {
        m_target.x + m_distance * cosP * std::sin(yaw),
        m_target.y + m_distance * std::sin(pitch),
        m_target.z + m_distance * cosP * std::cos(yaw)
    };
}

Mat4 OrbitCamera::viewMatrix() const {
    return Mat4::lookAt(eyePosition(), m_target, {0.0f, 1.0f, 0.0f});
}

Mat4 OrbitCamera::projectionMatrix(float aspect) const {
    const float safeAspect = std::max(aspect, 0.1f);
    // The clip planes follow the current distance, so zooming never pushes the model past them.
    const float nearClip = std::max(m_distance * 0.002f, 0.001f);
    const float farClip = std::max({m_distance * 80.0f, m_distance + m_radius * 4.0f, 100.0f});
    if (m_ortho) {
        const float halfH = std::max(m_distance * std::tan(degToRad(m_fovDeg) * 0.5f), 0.05f);
        const float halfW = halfH * safeAspect;
        return Mat4::ortho(-halfW, halfW, -halfH, halfH, -farClip, farClip);
    }
    return Mat4::perspective(degToRad(m_fovDeg), safeAspect, nearClip, farClip);
}

} // namespace pv
