#pragma once

#include "game/math/fixed.h"

// Small functions for distances, headings and steps towards a value, as actor.c and levgrid.c have them.
// 4096 = a full turn and 4096 = 1.0.
namespace blasto {

constexpr s32 kFarAway = 0x3FFF0001;  // what the distance functions give when a difference is too long to square

s32 angle_difference(s32 a, s32 b, s32 range = 0x1000);    // [80041810] a - b by the shorter way
s32 distance_squared(const Vec3i& a, const Vec3i& b);      // [80041AA4] kFarAway from 0x684C along an axis
s32 distance_squared_flat(const Vec3i& a, const Vec3i& b);  // [80041B8C] in x and z; kFarAway from 0x8000
s32 heading_of(s32 x, s32 z);                              // [80041C48] yaw of a direction
s32 lerp_fixed(s32 a, s32 b, s32 t);                       // [80041D04]
s32 lerp_angle(s32 a, s32 b, s32 t);                       // [80041D28] 0..4095
Vec3i lerp_position(const Vec3i& a, const Vec3i& b, s32 t_flat, s32 t_height);  // [80041DA0]
Vec3s lerp_offset(const Vec3s& a, const Vec3i& b, s32 t_flat, s32 t_height);    // [80041E30]
Vec3s lerp_rotation(const Vec3s& a, const Vec3s& b, s32 t);                     // [80041EC0]
void add_rotated_forward(Vec3i& pos, const Vec3s& rot, s32 length);             // [8005B520]
void add_rotated(Vec3i& pos, const Vec3s& offset, const Vec3s& rot);            // [8005B63C]

}  // namespace blasto
