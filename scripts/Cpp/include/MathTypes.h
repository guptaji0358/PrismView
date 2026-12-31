#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace pv {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& r) const { return {x + r.x, y + r.y, z + r.z}; }
    Vec3 operator-(const Vec3& r) const { return {x - r.x, y - r.y, z - r.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3 operator/(float s) const { return {x / s, y / s, z / s}; }
    Vec3& operator+=(const Vec3& r) { x += r.x; y += r.y; z += r.z; return *this; }

    static float dot(const Vec3& a, const Vec3& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    static Vec3 cross(const Vec3& a, const Vec3& b) {
        return {
            a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x
        };
    }

    float lengthSquared() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSquared()); }

    Vec3 normalized() const {
        const float len = length();
        if (len < 1e-8f) {
            return {0.0f, 1.0f, 0.0f};
        }
        return *this / len;
    }
};

struct Vec4 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};

struct Quat {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    Quat normalized() const {
        const float len = std::sqrt(x * x + y * y + z * z + w * w);
        if (len < 1e-8f) {
            return {0.0f, 0.0f, 0.0f, 1.0f};
        }
        return {x / len, y / len, z / len, w / len};
    }

    static Quat slerp(const Quat& a, const Quat& b, float t) {
        Quat qa = a.normalized();
        Quat qb = b.normalized();
        float dot = qa.x * qb.x + qa.y * qb.y + qa.z * qb.z + qa.w * qb.w;
        if (dot < 0.0f) {
            qb = {-qb.x, -qb.y, -qb.z, -qb.w};
            dot = -dot;
        }
        if (dot > 0.9995f) {
            return Quat{
                qa.x + (qb.x - qa.x) * t,
                qa.y + (qb.y - qa.y) * t,
                qa.z + (qb.z - qa.z) * t,
                qa.w + (qb.w - qa.w) * t
            }.normalized();
        }
        const float theta0 = std::acos(std::clamp(dot, -1.0f, 1.0f));
        const float theta = theta0 * t;
        const float sinTheta = std::sin(theta);
        const float sinTheta0 = std::sin(theta0);
        const float s0 = std::cos(theta) - dot * sinTheta / sinTheta0;
        const float s1 = sinTheta / sinTheta0;
        return Quat{
            s0 * qa.x + s1 * qb.x,
            s0 * qa.y + s1 * qb.y,
            s0 * qa.z + s1 * qb.z,
            s0 * qa.w + s1 * qb.w
        }.normalized();
    }
};

// Column-major 4x4 matrix matching OpenGL conventions.
struct Mat4 {
    float m[16] = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    static Mat4 identity() { return Mat4{}; }

    static Mat4 translation(const Vec3& t) {
        Mat4 r;
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    static Mat4 scale(const Vec3& s) {
        Mat4 r;
        r.m[0] = s.x;
        r.m[5] = s.y;
        r.m[10] = s.z;
        return r;
    }

    static Mat4 fromQuat(const Quat& q_in) {
        const Quat q = q_in.normalized();
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;

        Mat4 r;
        r.m[0] = 1.0f - 2.0f * (yy + zz);
        r.m[1] = 2.0f * (xy + wz);
        r.m[2] = 2.0f * (xz - wy);
        r.m[4] = 2.0f * (xy - wz);
        r.m[5] = 1.0f - 2.0f * (xx + zz);
        r.m[6] = 2.0f * (yz + wx);
        r.m[8] = 2.0f * (xz + wy);
        r.m[9] = 2.0f * (yz - wx);
        r.m[10] = 1.0f - 2.0f * (xx + yy);
        return r;
    }

    static Mat4 fromTRS(const Vec3& t, const Quat& q, const Vec3& s) {
        return multiply(translation(t), multiply(fromQuat(q), scale(s)));
    }

    static Mat4 multiply(const Mat4& a, const Mat4& b) {
        Mat4 r;
        for (int col = 0; col < 4; ++col) {
            for (int row = 0; row < 4; ++row) {
                r.m[col * 4 + row] =
                    a.m[0 * 4 + row] * b.m[col * 4 + 0] +
                    a.m[1 * 4 + row] * b.m[col * 4 + 1] +
                    a.m[2 * 4 + row] * b.m[col * 4 + 2] +
                    a.m[3 * 4 + row] * b.m[col * 4 + 3];
            }
        }
        return r;
    }

    Vec3 transformPoint(const Vec3& p) const {
        const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
        const float invW = (std::fabs(w) > 1e-8f) ? (1.0f / w) : 1.0f;
        return {
            (m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) * invW,
            (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) * invW,
            (m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]) * invW
        };
    }

    Vec3 transformDirection(const Vec3& d) const {
        return Vec3{
            m[0] * d.x + m[4] * d.y + m[8] * d.z,
            m[1] * d.x + m[5] * d.y + m[9] * d.z,
            m[2] * d.x + m[6] * d.y + m[10] * d.z
        }.normalized();
    }

    static Mat4 perspective(float fovYRad, float aspect, float zNear, float zFar) {
        Mat4 r{};
        for (float& v : r.m) v = 0.0f;
        const float f = 1.0f / std::tan(fovYRad * 0.5f);
        r.m[0] = f / std::max(aspect, 0.001f);
        r.m[5] = f;
        r.m[10] = (zFar + zNear) / (zNear - zFar);
        r.m[11] = -1.0f;
        r.m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
        return r;
    }

    static Mat4 ortho(float left, float right, float bottom, float top, float zNear, float zFar) {
        Mat4 r{};
        r.m[0] = 2.0f / (right - left);
        r.m[5] = 2.0f / (top - bottom);
        r.m[10] = -2.0f / (zFar - zNear);
        r.m[12] = -(right + left) / (right - left);
        r.m[13] = -(top + bottom) / (top - bottom);
        r.m[14] = -(zFar + zNear) / (zFar - zNear);
        return r;
    }

    static Mat4 lookAt(const Vec3& eye, const Vec3& center, const Vec3& up) {
        const Vec3 f = (center - eye).normalized();
        Vec3 s = Vec3::cross(f, up);
        if (s.lengthSquared() < 1e-8f) {
            s = Vec3::cross(f, {0.0f, 0.0f, 1.0f});
        }
        s = s.normalized();
        const Vec3 u = Vec3::cross(s, f);

        Mat4 r;
        r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;  r.m[12] = -Vec3::dot(s, eye);
        r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;  r.m[13] = -Vec3::dot(u, eye);
        r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z; r.m[14] =  Vec3::dot(f, eye);
        r.m[3] = 0.0f; r.m[7] = 0.0f; r.m[11] = 0.0f; r.m[15] = 1.0f;
        return r;
    }
};

struct AABB {
    Vec3 min{
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max(),
        std::numeric_limits<float>::max()
    };
    Vec3 max{
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest(),
        std::numeric_limits<float>::lowest()
    };

    bool valid() const {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    void expand(const Vec3& p) {
        // A broken file can hold inf or NaN, which would push the camera framing to nowhere.
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return;
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    void expand(const AABB& other) {
        if (other.valid()) {
            expand(other.min);
            expand(other.max);
        }
    }

    Vec3 center() const {
        if (!valid()) return {0.0f, 0.0f, 0.0f};
        return (min + max) * 0.5f;
    }

    Vec3 size() const {
        if (!valid()) return {0.0f, 0.0f, 0.0f};
        return max - min;
    }

    float radius() const {
        if (!valid()) return 1.0f;
        return size().length() * 0.5f;
    }
};

inline float degToRad(float deg) {
    return deg * 0.017453292519943295769f;
}

} // namespace pv
