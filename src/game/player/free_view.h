#pragma once

#include "game/world.h"

#include <optional>

namespace blasto {

// The view a player turns himself (modern_controls.cpp), taken apart so that it can be put together again for any other
// turn of it. The camera of a tick is a tick old when its picture is taken and the player turns on while it is shown:
// the view (src/view/eye_track.h) and the aim of a shot start from this and add what came since.
struct FreeView {
    Vec3i focus{}, eye{};                  // what the eye goes round, and the eye: PlayerState::camera_pos
    Vec3i place{};                         // where the eye is on its way to, as the walls allow
    Vec3s look{}, arm{};                   // turn of the eye, and of the arm that holds it
    s32 pitch = 0;                         // PlayerBody::view_pitch the camera was set with; up is positive
    s32 highest_arm = 0;                   // the arm goes along with the pitch up to here
    s32 turned_yaw = 0, turned_pitch = 0;  // by the player since then
};
constexpr s32 kLowestView = -0x300, kHighestView = 0x1C0;  // of the pitch: 67 degrees down, 39 up

// Null while something else holds the camera: a script, a cut scene, the original's controls.
std::optional<FreeView> free_view(const World& world, int slot);
// The eye after turning the view.
FreeView turned(const FreeView& view, s32 pitch, s32 yaw);

// Where the crosshair is: a place of the original's canvas of 512 x 240, that of the frame it draws while looking
// around, as a direction before the eye.
constexpr s32 kCrosshairX = 256, kCrosshairY = 88;

// What the crosshair of a player lies on now, for shots, the lock of the heat seeker and the crosshair's colour. Null
// without a free view.
struct AimPoint {
    Vec3i eye{};
    Vec3i point{};
    EntityRef target{};  // somebody who can be shot
};
std::optional<AimPoint> aim_point(World& world, int slot);
// The way from `from` to the point under the crosshair, `length` long. Null without a free view.
std::optional<Vec3i> view_shot_direction(World& world, int slot, const Vec3i& from, s32 length);

// How much of the way from `from` to `to` is free of walls, 4096 = all of it. For the eye between two ticks.
s32 free_way(World& world, const Vec3i& from, const Vec3i& to);

}  // namespace blasto
