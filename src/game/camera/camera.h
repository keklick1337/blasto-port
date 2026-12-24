#pragma once

#include "game/world.h"

namespace blasto {

// The camera of a player: an actor (PlayerState::camera) that follows a focus near the player. The eye that the picture
// is made from is PlayerState::camera_pos and camera_rot.

// First update of the camera actor.  // [80042174]
void init_camera(World& world, int slot);
// Once per frame: focus, wanted view of the mode, smoothing, collision, water, earthquake.  // [80042288]
void update_camera(World& world, int slot);

// Wanted pitch, yaw behind the player, height and distance.  // [80060B78]
void set_camera_offsets(World& world, int slot, s32 pitch, s32 yaw, s32 height, s32 distance);
void reset_camera_offsets(World& world, int slot);  // [80060B98]
// The offsets reset_camera_offsets() goes back to; they are taken over at once unless something changed them.
// [80060BD4]
void set_camera_defaults(World& world, int slot, s32 pitch, s32 yaw, s32 height, s32 distance);
void set_camera_speeds(World& world, int slot, s32 turn, s32 tilt, s32 follow, s32 offset);  // [80060CE8]
void reset_camera_speeds(World& world, int slot);                                            // [80060D08]
// Back from a scripted camera to the player, starting where that camera was.  // [80060E0C]
void release_camera(World& world, int slot);

}  // namespace blasto
