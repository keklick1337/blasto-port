#include "game/player/player_controller.h"

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kTorsoBone = 0xF;
constexpr s32 kDiveFramesForCamera = 0x3D;

constexpr s32 kSoundStroke = 0x28;
constexpr s32 kSoundSplash = 0x29;
constexpr s32 kSoundHit = 0x35;

}  // namespace

// The camera looks down at a swimmer at the surface and along the body of a diver.
void PlayerController::aim_swim_camera() {
    const bool dodges_at_surface = self.anim_id == swim::kSurfaceLeft || self.anim_id == swim::kSurfaceRight;
    if (dodges_at_surface) body.swim_frames = 0;
    if (looking()) body.swim_frames = kDiveFramesForCamera;
    const bool at_surface = self.anim_id == swim::kSurfaceMove || self.anim_id == swim::kSurface || dodges_at_surface;
    if ((self.rot.x >= 0x72 && self.rot.x <= 0xB8D) || (!at_surface && body.swim_frames >= kDiveFramesForCamera)) {
        set_camera_offsets(world, slot, 0x400, 0, -0xC8, -0x5DC);
    } else {
        set_camera_offsets(world, slot, (-0x12C - self.rot.x) & kAngleMask, 0, -0x12C, -0x7D0);
    }
    set_camera_speeds(world, slot, 0x400, 0x400, 0x400, 0x100);
}

void PlayerController::float_at_surface() {
    const s32 floating_y = self.water_y + self.height / 3 * 2;
    if (body.previous_anim != swim::kSurface && self.vel.y < 0x4C) {
        self.vel.y = 0;
        self.pos.y = floating_y;
    }
    self.torso_bone = kTorsoBone;
    self.forward_speed = static_cast<s16>(self.move_speed / 10);
    if (body.previous_anim != self.anim_id) world.scripts().start(self.self, "ripples", "OBJ");
    loop(swim::kSurface, 0x80, 0x20);
    if (self.rot.x >= 0x71D && self.rot.x < 0x9C7) {
        self.vel.y += 8;
        set_anim(swim::kDiveDown);
    }
    if (self.water_y + self.height < self.pos.y) {
        set_anim(swim::kGlide);
        self.move_speed += 0x100;
    }
    if (self.pos.y + 15 < floating_y) set_mode(MovementMode::Ground);
}

void PlayerController::surface_when_high() {
    if (self.water_y < self.pos.y - self.height / 2) return;
    self.move_speed = 0;
    set_anim(swim::kSurface);
}

void PlayerController::swim_dodge_state(s32 anim, s32 direction, s32 next) {
    stop_velocity();
    self.forward_speed = 0;
    self.gravity = 0;
    add_forward(self.vel, 0, (self.rot.y - 0x400) & kAngleMask, self.rot.z, body.dodge_speed);
    // Slows down to 28 to the side.
    body.dodge_speed = static_cast<s16>(((body.dodge_speed * direction - 0x28) * 0xED8 / 4096 + 0x28) * direction);
    if (loop(anim, 0x80, 0x40) == kAnimFinished || self.pos.y < self.water_y + 400) set_anim(next);
}

void PlayerController::update_swimming_state() {
    aim_swim_camera();
    self.torso_bone = 0;
    const s32 before = self.anim_frame;
    const bool points_down = self.rot.x >= 0x31D && self.rot.x < 0xA38;
    const auto swims_with = [&](s32 divisor) { self.forward_speed = static_cast<s16>(self.move_speed / divisor); };
    switch (self.anim_id) {
        case swim::kSurface:
            float_at_surface();
            break;
        case swim::kRest:
            swims_with(10);
            loop(swim::kRest, 0x80, 0x20);
            if (self.move_speed > 0) set_anim(swim::kStroke);
            surface_when_high();
            break;
        case swim::kStill:
            self.move_speed = 0;
            self.forward_speed = 0;
            loop(swim::kStill, 0x80, 0x20);
            break;
        case swim::kSurfaceMove:
            swims_with(10);
            loop(swim::kSurfaceMove, 0x80, 0x20);
            break;
        case swim::kStroke:
            swims_with(10);
            if (loop(swim::kStroke, 0x80, 0x2A) == kAnimFinished && body.walking != 0) set_anim(swim::kGlide);
            if (self.move_speed <= 0) set_anim(swim::kRest);
            if (points_down) set_anim(swim::kDiveDown);
            surface_when_high();
            for (const s32 frame : {0x203, 0x1FD, 0x208}) {
                links.anim_sound(self, true, before, self.anim_frame, frame, kBankEffects, kSoundStroke);
            }
            break;
        case swim::kDiveDown:
            swims_with(10);
            loop(swim::kDiveDown, 0x80, 0x2A);
            if (self.move_speed <= 0) set_anim(swim::kRest);
            if (self.rot.x < 0x31C || self.rot.x >= 0xA39) set_anim(swim::kStroke);
            surface_when_high();
            links.anim_sound(self, true, before, self.anim_frame, 0x1EB, kBankEffects, kSoundSplash);
            break;
        case swim::kGlide:
            swims_with(10);
            loop(swim::kGlide, self.move_speed + 0x14, 0x20);
            if (self.move_speed <= 0) set_anim(swim::kRest);
            if (points_down) {
                set_anim(swim::kDiveDown);
            } else if (body.walking == 0) {
                set_anim(swim::kStroke);
            }
            surface_when_high();
            break;
        case swim::kTurnRound:
            body.wanted_yaw = (body.wanted_yaw - 0x5D) & kAngleMask;
            swims_with(5);
            if (loop(swim::kTurnRound, 0x80, 0x80) == kAnimFinished) set_anim(swim::kRest);
            links.anim_sound(self, true, before, self.anim_frame, 0x213, kBankEffects, kSoundSplash);
            break;
        case swim::kHurt:
            swims_with(10);
            if (once(swim::kHurt, 0x80, 0x100) == kAnimFinished) set_anim(swim::kRest);
            body.turning_feet = 0;
            break;
        case swim::kDrown:
            if (once(swim::kDrown, 0x80, 0x100) == kAnimFinished) request_game_exit(world, slot, kExitDrowned);
            body.turning_feet = 0;
            break;
        case swim::kUse: {
            self.forward_speed = 0;
            loop(swim::kUse, 0x80, 0x40);
            Surface used;
            if (self.anim_frame == (links.anim_first_frame(self, swim::kUse) + 9) << 8 && used_surface(used)) {
                use_surface(used);
            }
            if (self.anim_status == kAnimFinished) set_anim(swim::kRest);
            break;
        }
        case swim::kHit:
            loop(swim::kHit, 0x100, 0x40);
            links.anim_sound(self, true, before, self.anim_frame, 0xE9, kBankEffects, kSoundHit);
            links.anim_sound(self, false, before, self.anim_frame, 0xEE, kBankEffects, kSoundHit);
            if (self.anim_status == kAnimFinished) {
                set_anim(self.pos.y < self.water_y + 800 ? swim::kSurface : swim::kRest);
            }
            break;
        case swim::kSurfaceLeft:
            swim_dodge_state(self.anim_id, 1, swim::kSurface);
            break;
        case swim::kSurfaceRight:
            swim_dodge_state(self.anim_id, -1, swim::kSurface);
            break;
        case swim::kDodgeLeft:
            swim_dodge_state(self.anim_id, 1, swim::kRest);
            break;
        case swim::kDodgeRight:
            swim_dodge_state(self.anim_id, -1, swim::kRest);
            break;
        default:
            break;
    }
    apply_hazard_damage(3, swim::kDrown);
}

void PlayerController::update_flying_state() {
    if (self.anim_set_is_scripted == 1 || static_cast<u16>(self.active_anim_set) == 4) {
        update_special_anim();
    } else if (self.anim_id == jet::kExplode) {
        if (self.anim_status == kAnimStarted) {
            self.hidden = 1;
            links.jetpack_explodes(self);
        }
        if (once(jet::kExplode, 0x80, 0x20) == kAnimFinished) request_game_exit(world, slot, kExitDied);
        body.turning_feet = 0;
    } else {
        loop(self.anim_id, 0x80, 0x20);
    }
    apply_hazard_damage(2, jet::kExplode);
}

}  // namespace blasto
