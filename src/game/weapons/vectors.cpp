#include "game/weapons/vectors.h"

namespace blasto {

s32 vector_length_squared(const Vec3i& v) {
    return wrap_add(wrap_add(wrap_mul(v.x, v.x), wrap_mul(v.y, v.y)), wrap_mul(v.z, v.z));
}

Vec3i vector_difference(const Vec3i& to, const Vec3i& from) {
    return {wrap_sub(to.x, from.x), wrap_sub(to.y, from.y), wrap_sub(to.z, from.z)};
}

s32 vector_normalize(const Vec3i& v, Vec3i& out) {
    const s32 length = vector_length(v);
    if (length == 0) return 0;
    const s32 factor = 0x1000 / length;
    out = {wrap_mul(v.x, factor), wrap_mul(v.y, factor), wrap_mul(v.z, factor)};
    return length;
}

s32 vector_set_length(Vec3i& v, s32 length) {
    const s32 old = vector_length(v);
    if (old == 0) return 0;
    const s32 factor = static_cast<s32>(static_cast<u32>(length) << 12) / old;
    v = {fixed_mul(v.x, factor), fixed_mul(v.y, factor), fixed_mul(v.z, factor)};
    return old;
}

void direction_to_angles(const Vec3i& v, s16& pitch, s16& yaw) {
    Vec3i unit{};  // the original's is not set for a vector of length 0
    vector_normalize(v, unit);
    const u32 height = unit.y <= 0 ? 0u - static_cast<u32>(unit.y) : static_cast<u32>(unit.y);
    pitch = static_cast<s16>(height >> 2);
    yaw = static_cast<s16>(ratan2(unit.x, unit.z));
}

}  // namespace blasto
