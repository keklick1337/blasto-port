// The controls of today's third-person games on the original's movement: the view turns freely, and the stick or the
// keys say where to go as seen from it. Runs before the original's code and only changes what that reads: the
// direction the body turns to, the stick and the buttons. Without PlayerInput::has_view nothing here has an effect.

#include "game/math/fixed.h"
#include "game/player/free_view.h"
#include "game/player/player_controller.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kTorsoBone = 0xF;
constexpr s32 kStickRest = 0x28;
constexpr s32 kAimFrames = 24;       // after a shot he still faces where he shot
constexpr s32 kDodgeFrames = 8;      // or dodged
constexpr s32 kWalksBackwards = 0x4C0;  // farther than this from the view he goes backwards while he aims
constexpr s32 kFeetFollow = 0x155;
constexpr s32 kDiverLevel = 0xC00, kDiverUp = 0xFF4, kDiverDown = 0x871, kDiverTilt = 0x48;  // Actor::rot.x under water
constexpr s32 kStickDodge = 0x50;
constexpr s32 kFlyUp = 0x800, kFlyUpright = 0x600;  // PlayerBody::flight_direction, the second for hovering

// The yaw whose forward direction is (x, z); heading_of() gives the opposite one.
s32 yaw_of(s32 x, s32 z) { return (heading_of(x, z) + 0x800) & kAngleMask; }

s32 signed_angle(s32 value) { return angle_difference(value & kAngleMask, 0); }

}  // namespace

void PlayerController::apply_view(const PlayerInput& input) {
    const bool had_view = body.view_active != 0;
    body.view_active = input.has_view != 0 ? 1 : 0;
    body.view_exact_aim = (input.has_view & kViewExactAim) != 0 ? 1 : 0;
    if (input.has_view == 0) return;

    if (!had_view || state.controls_locked != 0) {
        body.view_yaw = body.wanted_yaw & kAngleMask;
        body.view_pitch = had_view ? body.view_pitch * 7 / 8 : 0;
    }
    if (state.controls_locked == 0 && game.paused == 0) {
        body.view_turned_yaw = (body.view_turned_yaw + input.view_yaw) & kAngleMask;
        body.view_yaw = (body.view_yaw + input.view_yaw) & kAngleMask;
        body.view_pitch = std::clamp(body.view_pitch + input.view_pitch, kLowestView, kHighestView);
        const bool shoots = held(kButtonSquare | kButtonCircle);
        body.view_aim_frames = shoots ? kAimFrames : std::max(body.view_aim_frames - 1, 0);
        if (camera_mode() != CameraMode::Scripted && camera_mode() != CameraMode::Locked) steer_by_view();
    }
}

void PlayerController::steer_by_view() {
    if (looking()) {
        body.wanted_yaw = body.view_yaw;
        return;
    }
    const s32 x = state.left_stick_x, y = state.left_stick_y;
    const s32 push = std::min(std::max(std::abs(x), std::abs(y)), 127);
    const bool moves = push > kStickRest;
    const s32 way = moves ? signed_angle(yaw_of(x, y)) : 0;  // 0 = where one looks, 0x400 = right
    switch (mode()) {
        case MovementMode::Hanging:
            return;  // up, down and the sides of the ledge
        case MovementMode::Jetpack:
            return fly_by_view(x, y);
        case MovementMode::UnderWater:
            return swim_by_view(moves, way, push);
        default:
            break;
    }
    // Backwards and jump is the somersault, which also gets him off what he rides. Running towards the camera is no
    // step backwards here, so on foot it takes the key for down.
    const bool somersault =
        pressed(kButtonCross) && (held(kButtonDown) || (carrying() && moves && std::abs(way) > kWalksBackwards));
    body.held &= ~static_cast<s32>(kButtonUp | kButtonDown | kButtonLeft | kButtonRight);
    state.left_stick_x = 0;
    state.left_stick_y = 0;
    if (somersault) {
        body.held |= kButtonDown;
        return;
    }
    const s32 ahead = body.view_yaw + state.camera_yaw;
    // A dodge goes to the side of the picture, not of the body: he turns to where the view looks at once.
    if (held(kButtonL2 | kButtonR2)) {
        const bool stands = (self.contact_flags & kContactFloor) != 0 && body.airborne == 0;
        if (pressed(kButtonL2 | kButtonR2) && stands) self.rot.y = static_cast<s16>(ahead & kAngleMask);
        body.view_aim_frames = std::max(body.view_aim_frames, kDodgeFrames);
    }
    if (body.view_aim_frames == 0) {
        if (!moves) return;
        body.wanted_yaw = (ahead + way) & kAngleMask;
        state.left_stick_y = push;
        return;
    }
    // He faces what he shoots at: the legs go to the side below him, or backwards.
    const bool backwards = std::abs(way) > kWalksBackwards;
    body.wanted_yaw = (ahead + (backwards ? way + 0x800 : way)) & kAngleMask;
    if (moves) {
        state.left_stick_y = backwards ? -push : push;
        return;
    }
    const s32 behind = angle_difference(body.wanted_yaw, self.rot.y);
    if (body.can_act != 0 && body.turning_feet == 0 && self.move_speed == 0 && std::abs(behind) > kFeetFollow)
        set_anim_now(behind > 0 ? anim::kTurnRight : anim::kTurnLeft);
}

// The jets go where the keys say: up, down, to where he looks, or two of them at once. Without a key he stays where he
// is, which is the original's R1 and burns as much. Sinking is what the original does when no button is held.
void PlayerController::fly_by_view(s32 x, s32 y) {
    const s32 lift = (held(kButtonUp | kButtonCross) ? 1 : 0) - (held(kButtonDown) ? 1 : 0);
    const bool ahead = std::abs(y) > kStickRest;
    body.held &= ~static_cast<s32>(kButtonUp | kButtonDown | kButtonLeft | kButtonRight | kButtonCross);
    body.wanted_yaw = body.view_yaw;
    state.left_stick_x = 0;
    state.left_stick_y = 0;
    if (std::abs(x) > kStickDodge) body.held |= static_cast<s32>(x < 0 ? kButtonL2 : kButtonR2);
    if (lift < 0) {
        if (ahead) body.held |= static_cast<s32>(y > 0 ? kButtonUp : kButtonDown);  // a push, and he still falls
        return;
    }
    if (lift > 0 || ahead) {
        body.held |= kButtonCross;
        if (ahead) state.left_stick_y = lift > 0 ? y / 2 : y;  // half a stick is half way up
        else body.flight_direction = kFlyUp;                   // else the last direction stays
        return;
    }
    body.held |= kButtonR1;
    body.flight_direction = kFlyUpright;
}

void PlayerController::swim_by_view(bool moves, s32 way, s32 push) {
    const s32 lift = (held(kButtonUp | kButtonCross) ? 1 : 0) - (held(kButtonDown) ? 1 : 0);
    const bool at_surface = self.anim_id == swim::kSurface || self.anim_id == swim::kSurfaceMove ||
                            self.anim_id == swim::kSurfaceLeft || self.anim_id == swim::kSurfaceRight;
    body.held &= ~static_cast<s32>(kButtonUp | kButtonDown | kButtonLeft | kButtonRight | kButtonCross);
    state.left_stick_x = 0;
    state.left_stick_y = 0;
    if (moves || body.view_aim_frames != 0) body.wanted_yaw = (body.view_yaw + way) & kAngleMask;
    if (at_surface) {
        if (moves) state.left_stick_y = push;
        const bool at_edge = (self.contact_flags & kContactSides) != 0 || self.wall_triangle != 0;
        if (lift > 0) {
            if (at_edge) body.held |= kButtonUp;  // climbs out; elsewhere there is nothing above him
        } else if (lift < 0 || (moves && body.view_pitch < -0x180 && std::abs(way) < 0x200)) {
            // Looking down and swimming on goes below, as the key for it does.
            body.held |= kButtonCross;
        }
        return;
    }
    if (self.anim_id == swim::kTurnRound) return;
    s32 tilt = self.rot.x;
    if (moves) {
        const s32 pitch = std::abs(way) > 0x400 ? 0 : body.view_pitch;
        tilt = std::clamp(kDiverLevel + pitch + lift * 0x200, kDiverDown, kDiverUp);
    } else if (lift != 0) {
        tilt = lift > 0 ? kDiverUp : kDiverDown;
    }
    if (moves || lift != 0) body.held |= kButtonCross;
    self.rot.x = static_cast<s16>(self.rot.x + std::clamp(tilt - self.rot.x, -kDiverTilt, kDiverTilt));
}

// The chest faces what he aims at while the legs run elsewhere.
void PlayerController::aim_by_view() {
    if (body.view_active == 0 || body.view_aim_frames == 0 || looking() || state.controls_locked != 0) return;
    if (mode() != MovementMode::Ground && mode() != MovementMode::Wading) return;
    body.aim_yaw = body.view_yaw;
    self.torso_bone = kTorsoBone;
}

}  // namespace blasto
