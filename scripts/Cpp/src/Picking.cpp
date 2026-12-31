#include "Picking.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace pv {

Ray cameraRay(const OrbitCamera& camera, float aspect, float ndcX, float ndcY) {
    const Mat4 view = camera.viewMatrix();
    const Mat4 proj = camera.projectionMatrix(aspect);
    const Vec3 right{view.m[0], view.m[4], view.m[8]};
    const Vec3 up{view.m[1], view.m[5], view.m[9]};
    const Vec3 forward = Vec3{view.m[2], view.m[6], view.m[10]} * -1.0f;
    const Vec3 eye = camera.eyePosition();

    if (camera.isOrthographic()) {
        const float x = (ndcX - proj.m[12]) / proj.m[0];
        const float y = (ndcY - proj.m[13]) / proj.m[5];
        // Start far behind the eye: an orthographic view also shows what is beside it.
        const Vec3 origin = eye + right * x + up * y - forward * (camera.distance() * 10.0f);
        return {origin, forward.normalized()};
    }
    const Vec3 direction = forward + right * (ndcX / proj.m[0]) + up * (ndcY / proj.m[5]);
    return {eye, direction.normalized()};
}

bool projectToNdc(const OrbitCamera& camera, float aspect, const Vec3& p, float& ndcX, float& ndcY) {
    const Mat4 m = Mat4::multiply(camera.projectionMatrix(aspect), camera.viewMatrix());
    const float x = m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12];
    const float y = m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13];
    const float w = m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15];
    if (w <= 1e-8f) return false;
    ndcX = x / w;
    ndcY = y / w;
    return true;
}

Vec4 sectionPlane(const AABB& bounds, int axis, float position, bool flip) {
    Vec4 plane{0.0f, 0.0f, 0.0f, 0.0f};
    if (axis < 1 || axis > 3 || !bounds.valid()) return plane;
    const float lo = axis == 1 ? bounds.min.x : (axis == 2 ? bounds.min.y : bounds.min.z);
    const float hi = axis == 1 ? bounds.max.x : (axis == 2 ? bounds.max.y : bounds.max.z);
    const float cut = lo + (hi - lo) * std::clamp(position, 0.0f, 1.0f);
    const float sign = flip ? -1.0f : 1.0f;
    if (axis == 1) plane.x = sign;
    if (axis == 2) plane.y = sign;
    if (axis == 3) plane.z = sign;
    plane.w = -sign * cut;
    return plane;
}

namespace {

// Moller-Trumbore, both faces. Returns the distance along the ray, or a negative number on a miss.
float intersectTriangle(const Ray& ray, const Vec3& a, const Vec3& b, const Vec3& c) {
    const Vec3 e1 = b - a;
    const Vec3 e2 = c - a;
    const Vec3 p = Vec3::cross(ray.direction, e2);
    const float det = e1.x * p.x + e1.y * p.y + e1.z * p.z;
    if (det == 0.0f) return -1.0f;
    const float inv = 1.0f / det;
    const Vec3 s = ray.origin - a;
    const float u = (s.x * p.x + s.y * p.y + s.z * p.z) * inv;
    if (u < 0.0f || u > 1.0f) return -1.0f;
    const Vec3 q = Vec3::cross(s, e1);
    const float v = (ray.direction.x * q.x + ray.direction.y * q.y + ray.direction.z * q.z) * inv;
    if (v < 0.0f || u + v > 1.0f) return -1.0f;
    return (e2.x * q.x + e2.y * q.y + e2.z * q.z) * inv;
}

} // namespace

bool pickSurface(const SceneModel& model, const PoseView& pose, const Ray& ray, Vec3& hit) {
    static const std::vector<bool> kNoneHidden;
    static const std::vector<std::vector<float>> kNoOverrides;
    const auto& hidden = pose.hiddenNodes ? *pose.hiddenNodes : kNoneHidden;
    const auto& overrides = pose.morphOverrides ? *pose.morphOverrides : kNoOverrides;

    const std::vector<Mat4> worlds = model.evaluateNodeWorldMatrices(pose.animationIndex, pose.timeSec);
    float nearest = std::numeric_limits<float>::max();
    std::vector<Vec3> positions;

    for (size_t mi = 0; mi < model.meshes.size(); ++mi) {
        const MeshData& mesh = model.meshes[mi];
        if (model.isNodeHidden(mesh.nodeIndex, hidden)) continue;

        std::vector<Vertex> morphed;
        if (!mesh.morphTargets.empty()) {
            const int index = static_cast<int>(mi);
            morphed = model.evaluateMorphedVertices(
                index, model.evaluateMorphWeights(index, pose.animationIndex, pose.timeSec, overrides));
        }
        const std::vector<Vertex>& vertices = morphed.empty() ? mesh.vertices : morphed;

        const std::vector<Mat4> palette = mesh.skinIndex >= 0
            ? model.evaluateSkinJointMatrices(mesh.skinIndex, worlds)
            : std::vector<Mat4>{};
        Mat4 xform = Mat4::identity();
        if (mesh.skinIndex < 0 && mesh.nodeIndex >= 0 && static_cast<size_t>(mesh.nodeIndex) < worlds.size()) {
            xform = worlds[static_cast<size_t>(mesh.nodeIndex)];
        }

        positions.resize(vertices.size());
        for (size_t i = 0; i < vertices.size(); ++i) {
            const Vertex& v = vertices[i];
            if (palette.empty()) {
                positions[i] = xform.transformPoint(v.position);
                continue;
            }
            Vec3 skinned{0.0f, 0.0f, 0.0f};
            for (int k = 0; k < 4; ++k) {
                if (v.weights[k] == 0.0f) continue;
                const size_t joint = std::min<size_t>(v.joints[k], palette.size() - 1);
                skinned += palette[joint].transformPoint(v.position) * v.weights[k];
            }
            positions[i] = skinned;
        }

        for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
            const uint32_t a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
            if (a >= positions.size() || b >= positions.size() || c >= positions.size()) continue;
            const float t = intersectTriangle(ray, positions[a], positions[b], positions[c]);
            if (t < 0.0f || t >= nearest) continue;
            const Vec3 point = ray.origin + ray.direction * t;
            if (point.x * pose.clip.x + point.y * pose.clip.y + point.z * pose.clip.z + pose.clip.w > 0.0f) continue;
            nearest = t;
            hit = point;
        }
    }
    return nearest < std::numeric_limits<float>::max();
}

} // namespace pv
