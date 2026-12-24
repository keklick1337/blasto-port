#pragma once

#include "game/math/fixed.h"

namespace blasto {

// Coarse vector arithmetic of the weapons, with the rounding of the original.

s32 vector_length_squared(const Vec3i& v);                    // [80086EC4] wraps
Vec3i vector_difference(const Vec3i& to, const Vec3i& from);  // [80087128]
// Unit vector, 4096 = 1 and only as exact as 4096 / length. Returns the old length; 0 leaves `out` as it is.
s32 vector_normalize(const Vec3i& v, Vec3i& out);  // [80086F9C]
// Scales to a length and returns the old one; 0: nothing changes.
s32 vector_set_length(Vec3i& v, s32 length);  // [80087050]
// Pitch (always positive) and heading of a direction.
void direction_to_angles(const Vec3i& v, s16& pitch, s16& yaw);  // [8008684C]

}  // namespace blasto
