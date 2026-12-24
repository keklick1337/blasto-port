// Vectors and 4x4 matrices of the renderer. Matrices are column-major and multiply column vectors (clip = P * V * M * v),
// as GLSL stores them. Eye space is the GL one: +X right, +Y up, the camera looks along -Z.
#pragma once

#include <array>
#include <cmath>

namespace sh::gfx {

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
    friend Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    friend Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    friend Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
    bool operator==(const Vec3&) const = default;
};

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(Vec3 a) {
    const float l = length(a);
    return l > 0.f ? a * (1.f / l) : a;
}

struct Mat4 {
    std::array<float, 16> m{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    float& at(int row, int column) { return m[static_cast<std::size_t>(column * 4 + row)]; }
    float at(int row, int column) const { return m[static_cast<std::size_t>(column * 4 + row)]; }
    bool operator==(const Mat4&) const = default;

    friend Mat4 operator*(const Mat4& a, const Mat4& b) {
        Mat4 r;
        for (int c = 0; c < 4; ++c)
            for (int i = 0; i < 4; ++i)
                r.at(i, c) = a.at(i, 0) * b.at(0, c) + a.at(i, 1) * b.at(1, c) + a.at(i, 2) * b.at(2, c) +
                             a.at(i, 3) * b.at(3, c);
        return r;
    }
    Vec3 point(Vec3 v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z + at(0, 3),
                at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z + at(1, 3),
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z + at(2, 3)};
    }
    // The rotation (and scale) only.
    Vec3 direction(Vec3 v) const {
        return {at(0, 0) * v.x + at(0, 1) * v.y + at(0, 2) * v.z, at(1, 0) * v.x + at(1, 1) * v.y + at(1, 2) * v.z,
                at(2, 0) * v.x + at(2, 1) * v.y + at(2, 2) * v.z};
    }
    // The transposed rotation: takes a world direction into the space of a rigid matrix.
    Vec3 transposed_direction(Vec3 v) const {
        return {at(0, 0) * v.x + at(1, 0) * v.y + at(2, 0) * v.z, at(0, 1) * v.x + at(1, 1) * v.y + at(2, 1) * v.z,
                at(0, 2) * v.x + at(1, 2) * v.y + at(2, 2) * v.z};
    }
};

inline Mat4 translation(Vec3 t) {
    Mat4 r;
    r.at(0, 3) = t.x;
    r.at(1, 3) = t.y;
    r.at(2, 3) = t.z;
    return r;
}
inline Mat4 scaling(Vec3 s) {
    Mat4 r;
    r.at(0, 0) = s.x;
    r.at(1, 1) = s.y;
    r.at(2, 2) = s.z;
    return r;
}
// Radians, right-handed about the axis.
inline Mat4 rotation_x(float a) {
    Mat4 r;
    r.at(1, 1) = r.at(2, 2) = std::cos(a);
    r.at(2, 1) = std::sin(a);
    r.at(1, 2) = -std::sin(a);
    return r;
}
inline Mat4 rotation_y(float a) {
    Mat4 r;
    r.at(0, 0) = r.at(2, 2) = std::cos(a);
    r.at(0, 2) = std::sin(a);
    r.at(2, 0) = -std::sin(a);
    return r;
}
inline Mat4 rotation_z(float a) {
    Mat4 r;
    r.at(0, 0) = r.at(1, 1) = std::cos(a);
    r.at(1, 0) = std::sin(a);
    r.at(0, 1) = -std::sin(a);
    return r;
}

// GL clip space (Z in [-1, 1]); the shaders remap it where a backend wants [0, 1].
inline Mat4 perspective(float vertical_fov_radians, float aspect, float near_z, float far_z) {
    Mat4 r;
    const float f = 1.f / std::tan(vertical_fov_radians * 0.5f);
    r.m.fill(0.f);
    r.at(0, 0) = f / aspect;
    r.at(1, 1) = f;
    r.at(2, 2) = (far_z + near_z) / (near_z - far_z);
    r.at(2, 3) = 2.f * far_z * near_z / (near_z - far_z);
    r.at(3, 2) = -1.f;
    return r;
}

// The PlayStation's projection: screen = h * x / z on a screen_w x screen_h picture with the centre in its middle.
// `aspect_scale` widens the view for a picture wider than the original (picture aspect / original aspect).
inline Mat4 perspective_ps1(float h, float screen_w, float screen_h, float aspect_scale, float near_z, float far_z) {
    Mat4 r = perspective(1.f, 1.f, near_z, far_z);
    r.at(0, 0) = 2.f * h / (screen_w * aspect_scale);
    r.at(1, 1) = 2.f * h / screen_h;
    return r;
}

inline Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up) {
    const Vec3 z = normalize(eye - target);
    const Vec3 x = normalize(cross(up, z));
    const Vec3 y = cross(z, x);
    Mat4 r;
    r.at(0, 0) = x.x, r.at(0, 1) = x.y, r.at(0, 2) = x.z, r.at(0, 3) = -dot(x, eye);
    r.at(1, 0) = y.x, r.at(1, 1) = y.y, r.at(1, 2) = y.z, r.at(1, 3) = -dot(y, eye);
    r.at(2, 0) = z.x, r.at(2, 1) = z.y, r.at(2, 2) = z.z, r.at(2, 3) = -dot(z, eye);
    return r;
}

// A PlayStation 4.12 rotation (row-major, 4096 = 1.0) with its translation. No axis changes.
template <class Short, class Int>
Mat4 from_ps1(const Short (&rows)[3][3], const Int (&t)[3]) {
    Mat4 r;
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) r.at(i, j) = static_cast<float>(rows[i][j]) / 4096.f;
        r.at(i, 3) = static_cast<float>(t[i]);
    }
    return r;
}

// The view matrix from a PlayStation world-to-camera matrix, whose camera space is +X right, +Y down, +Z forward.
inline Mat4 view_from_ps1(const Mat4& world_to_camera) { return scaling({1.f, -1.f, -1.f}) * world_to_camera; }

// General inverse; identity for a singular matrix.
Mat4 inverse(const Mat4& m);

// Element-wise blend for render interpolation of matrices one tick apart: rotations are re-orthonormalised when the
// two are rigid (no scale), so a turning object keeps its size.
Mat4 interpolate(const Mat4& from, const Mat4& to, float t);

}  // namespace sh::gfx
