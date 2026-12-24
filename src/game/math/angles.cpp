#include "game/math/angles.h"

namespace blasto {
namespace {

// catan of the library: the arc tangent of a 20.12 number by twelve CORDIC steps.
s32 arc_tangent(s32 tangent) {
    static constexpr s32 kSteps[12] = {511, 302, 159, 81, 41, 20, 10, 5, 3, 1, 0, 0};
    s32 x = 0x1000, y = tangent, angle = 0;
    for (int i = 0; i < 12; ++i) {
        const s32 dx = y >> i, dy = x >> i;
        const bool negative = y < 0;
        x = negative ? wrap_sub(x, dx) : wrap_add(x, dx);
        y = negative ? wrap_add(y, dy) : wrap_sub(y, dy);
        angle += negative ? -kSteps[i] : kSteps[i];
    }
    return angle;
}

constexpr s32 square(s32 v) { return wrap_mul(v, v); }
// Longer than `limit`, with the original's 32-bit difference.
constexpr bool reaches(s32 a, s32 b, s32 limit) {
    const s32 d = wrap_sub(a, b);
    return (d >= 0 ? d : wrap_sub(b, a)) >= limit;
}
constexpr s16 low(s32 value) { return static_cast<s16>(value); }

}  // namespace

s32 angle_difference(s32 a, s32 b, s32 range) {
    s32 d = wrap_sub(a, b);
    if (range / 2 < d) d = wrap_sub(d, range);
    if (d < -range / 2) d = wrap_add(d, range);
    return d;
}

s32 distance_squared(const Vec3i& a, const Vec3i& b) {
    if (reaches(a.x, b.x, 0x684C) || reaches(a.y, b.y, 0x684C) || reaches(a.z, b.z, 0x684C)) return kFarAway;
    return wrap_add(wrap_add(square(a.x - b.x), square(a.y - b.y)), square(a.z - b.z));
}

s32 distance_squared_flat(const Vec3i& a, const Vec3i& b) {
    if (reaches(a.x, b.x, 0x8000) || reaches(a.z, b.z, 0x8000)) return kFarAway;
    return wrap_add(square(a.x - b.x), square(a.z - b.z));
}

s32 heading_of(s32 x, s32 z) {
    if (z == 0) return x < 0 ? 0x400 : 0xC00;
    const s32 scaled = wrap_mul(x, 0x1000);
    s32 angle = z > 0 ? 0x800 : 0;
    angle += arc_tangent(z == -1 ? wrap_sub(0, scaled) : scaled / z);
    return angle < 0 ? angle + 0x1000 : angle;
}

s32 lerp_fixed(s32 a, s32 b, s32 t) { return wrap_add(a, wrap_mul(wrap_sub(b, a), t) / 4096); }

s32 lerp_angle(s32 a, s32 b, s32 t) {
    const s32 step = wrap_mul(angle_difference(b, a), t) / 4096;
    return step != 0 ? (a + step) & 0xFFF : b;
}

Vec3i lerp_position(const Vec3i& a, const Vec3i& b, s32 t_flat, s32 t_height) {
    return {lerp_fixed(a.x, b.x, t_flat), lerp_fixed(a.y, b.y, t_height), lerp_fixed(a.z, b.z, t_flat)};
}

Vec3s lerp_offset(const Vec3s& a, const Vec3i& b, s32 t_flat, s32 t_height) {
    return {low(lerp_fixed(a.x, b.x, t_flat)), low(lerp_fixed(a.y, b.y, t_height)), low(lerp_fixed(a.z, b.z, t_flat))};
}

Vec3s lerp_rotation(const Vec3s& a, const Vec3s& b, s32 t) {
    return {low(lerp_angle(a.x, b.x, t)), low(lerp_angle(a.y, b.y, t)), low(lerp_angle(a.z, b.z, t))};
}

void add_rotated_forward(Vec3i& pos, const Vec3s& rot, s32 length) { add_rotated(pos, {0, 0, low(length)}, rot); }

void add_rotated(Vec3i& pos, const Vec3s& offset, const Vec3s& rot) {
    const Vec3i turned = apply_rotation(rot_matrix_yxz(rot), offset);
    pos = {wrap_add(pos.x, turned.x), wrap_add(pos.y, turned.y), wrap_add(pos.z, turned.z)};
}

}  // namespace blasto
