#pragma once

#include "game/state/types.h"

// Fixed point mathematics of the PlayStation library, bit for bit: what the simulation computes with. 4096 = 1.0 and
// 4096 = a full turn. Checked against the original's code by tests/game/fixed_math_test.cpp.
namespace blasto {

// 32-bit arithmetic that wraps around like the MIPS instructions.
constexpr s32 wrap_add(s32 a, s32 b) { return static_cast<s32>(static_cast<u32>(a) + static_cast<u32>(b)); }
constexpr s32 wrap_sub(s32 a, s32 b) { return static_cast<s32>(static_cast<u32>(a) - static_cast<u32>(b)); }
constexpr s32 wrap_mul(s32 a, s32 b) { return static_cast<s32>(static_cast<u32>(a) * static_cast<u32>(b)); }
// (a * b) >> 12
constexpr s32 fixed_mul(s32 a, s32 b) { return wrap_mul(a, b) >> 12; }

s32 rsin(s32 angle);
s32 rcos(s32 angle);
// The angle of (y, x), -2048..2048: ratan2(vel.x, vel.z) is the heading of a velocity.
s32 ratan2(s32 y, s32 x);
s32 square_root(s32 value);      // SquareRoot0: about 7 significant bits
s32 csqrt(s32 value);            // the square root of a 20.12 number
// Length of a vector with square_root. Overflows like the original for more than about 26 000 per axis.
s32 vector_length(const Vec3i& v);
// VectorNormal: 4096 = 1.
Vec3i vector_normal(const Vec3i& v);

struct Matrix {
    s16 m[3][3]{};
    Vec3i t{};

    static constexpr Matrix identity() {
        Matrix result;
        result.m[0][0] = result.m[1][1] = result.m[2][2] = 4096;
        return result;
    }
    bool operator==(const Matrix&) const = default;
};

Matrix rot_matrix(const Vec3s& r);      // RotMatrix: turns about z, then y, then x
Matrix rot_matrix_yxz(const Vec3s& r);  // RotMatrixYXZ: about z, then x, then y. The rotation of most actors.
Matrix rot_matrix_zyx(const Vec3s& r);  // RotMatrixZYX: about x, then y, then z. Bones.
void scale_matrix(Matrix& m, const Vec3i& scale);    // ScaleMatrix: columns, before the rotation
void scale_matrix_l(Matrix& m, const Vec3i& scale);  // ScaleMatrixL: rows, after the rotation
Matrix mul_matrix(const Matrix& a, const Matrix& b);  // MulMatrix0: a * b without translations
Matrix transpose(const Matrix& m);                    // the rotation only
Vec3i apply_rotation(const Matrix& m, const Vec3s& v);  // ApplyMatrix
Vec3i transform(const Matrix& m, const Vec3s& v);       // RotTrans: m * v + t

}  // namespace blasto
