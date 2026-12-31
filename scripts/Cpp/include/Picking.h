#pragma once

#include "OrbitCamera.h"
#include "SceneData.h"

#include <vector>

namespace pv {

struct Ray {
    Vec3 origin;
    Vec3 direction; // unit length
};

// The view ray through a point given in normalized device coordinates (-1..1, y up).
Ray cameraRay(const OrbitCamera& camera, float aspect, float ndcX, float ndcY);

// Where a world point lands in normalized device coordinates. False behind a perspective camera.
bool projectToNdc(const OrbitCamera& camera, float aspect, const Vec3& point, float& ndcX, float& ndcY);

// The pose a pick is made against: the same inputs the renderer draws from.
struct PoseView {
    int animationIndex = 0;
    float timeSec = 0.0f;
    const std::vector<bool>* hiddenNodes = nullptr;
    const std::vector<std::vector<float>>* morphOverrides = nullptr;
};

// Nearest surface point the ray meets, on visible triangles (both sides).
bool pickSurface(const SceneModel& model, const PoseView& pose, const Ray& ray, Vec3& hit);

} // namespace pv
