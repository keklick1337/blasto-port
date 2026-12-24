#include "game/player/player_controller.h"

#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAnimSetSwim = 3;
constexpr s32 kAnimSetCarry = 1;
constexpr s32 kAnimSetMud = 0xD;
constexpr s32 kAnimSets[6] = {0, 0, 0, 2, kAnimSetSwim, 0};  // by movement mode  // [D_800C3C30]

constexpr s32 kStateUnderWater = 0x80;
constexpr s32 kStateAboveWater = 0x8000;
constexpr s32 kEventUnderWater = 0x12;
constexpr s32 kEventAboveWater = 0x1B;
constexpr s32 kEventLeftWater = 0x1C;
constexpr s32 kEventTakenOff = 0x1E;

constexpr s32 kStickLook = 0x70E;  // turn speed of a fully pushed stick
constexpr s32 kButtonLook = 0x38;  // and of the buttons
constexpr s32 kLookLowest = 0xAA;  // limits of the pitch around the straight view
constexpr s32 kLookHighest = 0x3C7;

constexpr u32 kDodgeButtons = kButtonL2 | kButtonR2;

}  // namespace

void PlayerController::update_surface_hazard() {
    Surface ground;
    if (contact(ContactSlot::Ground, ground)) {
        if (ground.kind() == kSurfaceKill) body.hazard = static_cast<s32>(HazardType::Deadly);
        if (ground.kind() == kSurfaceFire) body.burning_frames = 10;
        set_camera_defaults(world, slot, 0x50, 0, (ground.flags & 0x20) != 0 ? -200 : -1000, -0x64A);
    }
    if (body.burning_frames > 0) {
        --body.burning_frames;
        if (contact_kind(ContactSlot::Floor) == kSurfaceFire) body.hazard = static_cast<s32>(HazardType::Fire);
    }
}

// Nobody leaves the space of the loaded level parts.
void PlayerController::keep_inside_levels() {
    bool inside = false;
    bool was_inside = false;
    for (const LevelInstance* level = world.level(world.first_level()); level != nullptr;
         level = world.level(level->next)) {
        if (level->state == static_cast<s32>(LevelLoadState::Loading)) continue;
        if (links.level_contains(*level, self, self.pos)) inside = true;
        if (links.level_contains(*level, self, self.prev_pos)) was_inside = true;
    }
    if (!inside && was_inside) self.pos = self.prev_pos;
}

void PlayerController::update_water_mode() {
    if (body.death == 0 && body.quicksand_depth == 0 && state.controls_locked == 0) {
        const s32 height = links.water_height(self.pos.x, self.pos.z);
        self.water_y = height;
        if (height > kNoWater - 1) self.water_y = mode() == MovementMode::UnderWater ? -kNoWater : kNoWater;
        // With a babe on the arms he does not go where he could not come back from.
        if (self.mount && self.floor_triangle != 0 && contact_kind(ContactSlot::Floor) == kSurfaceSlippery) {
            links.sound(PlayerLinks::kEnemyBank, 0x25);
            if (body.airborne == 0) {
                if (self.anim_id != anim::kStumble) set_anim(anim::kStumble);
                self.pos.y = self.prev_pos.y;
            }
            self.pos.x = self.prev_pos.x;
            self.pos.z = self.prev_pos.z;
        }
    }
    if (self.water_y < self.pos.y - 0x10A && body.death == 0 && body.quicksand_depth == 0 &&
        mode() != MovementMode::Hanging) {
        if (self.water_y > self.pos.y - 0x190) {
            set_mode(MovementMode::Wading);
            body.swim_frames = 0;
        } else {
            set_mode(MovementMode::UnderWater);
            ++body.swim_frames;
        }
        set_state_flag(self.sense_results, kStateUnderWater, kEventUnderWater);
        self.sense_results &= ~kStateAboveWater;
    } else {
        if (mode() == MovementMode::Wading) set_mode(MovementMode::Ground);
        body.swim_frames = 0;
        set_state_flag(self.sense_results, kStateAboveWater, kEventAboveWater);
        self.sense_results &= ~kStateUnderWater;
    }
    game.shadows_enabled = self.water_y < self.floor_y ? 0 : 1;
}

void PlayerController::update_quicksand() {
    const s32 depth = body.quicksand_depth;
    links.anim_bank_select(self, kAnimSetMud, 0);
    if (state.max_speed > 0x46) state.max_speed = state.max_speed * 0xE74 / 4096;
    if (depth < 0x1A0) {
        self.vel.x = 0;
        self.vel.z = 0;
        self.forward_speed = 0;
        state.max_speed = 0;
    }
    self.water_y = self.pos.y - (self.height / 4 * 4 - depth);
    if (state.controls_locked == 0) {
        if (pressed(kButtonCross)) {
            self.vel.y = -4;
            self.script_short_a = 10;
            self.script_short_c = 0;
            self.param_c = 0;
            set_anim(anim::kJump);
        } else {
            if (game.level_ending == 0) {
                self.vel.y = 0x10;
            } else if (self.vel.y > 0) {
                self.vel.y = 0;
            }
            set_anim(anim::kFall);
        }
    }
    if (depth < self.height / 4 && body.death == 0) {
        links.sound(kBankBlasto, 0x26);
        links.voice_hurt(self, -1, 0);
        if (carrying()) {
            die(0, anim::kDieFallen);
            self.vel.y = 0;
            self.gravity = 0;
        } else {
            die(kAnimSetMud, 0);
        }
        body.quicksand_depth = kNoWater;
        body.respawn_height = self.pos.y - 0x1770;
    }
}

void PlayerController::enter_movement_mode() {
    const auto before = static_cast<MovementMode>(body.previous_movement_mode);
    const bool on_floor = (self.contact_flags & kContactFloor) != 0;
    const auto follow = [&] {
        if (camera_mode() != CameraMode::Locked) set_camera_mode(CameraMode::Follow);
    };
    switch (mode()) {
        case MovementMode::Wading:
            follow();
            if (on_floor) {
                set_idle_anim();
            } else {
                set_anim(anim::kFall);
            }
            break;
        case MovementMode::Ground:
        case MovementMode::Unknown1:
            follow();
            if (before == MovementMode::Wading) {
                if (on_floor) set_idle_anim();
            } else if (before != MovementMode::Hanging) {
                if (on_floor) {
                    set_idle_anim();
                } else {
                    set_anim(anim::kFall);
                }
            }
            break;
        case MovementMode::Hanging:
            raise(kEventAboveWater);
            follow();
            body.lost_ledge_anim = -1;
            set_anim(before == MovementMode::UnderWater || before == MovementMode::Wading ? anim::kClimbUp
                                                                                          : anim::kHang);
            break;
        case MovementMode::Jetpack:
            raise(kEventAboveWater);
            body.flight_direction = 0x800;
            body.dodge_state = 0;
            body.dodge_speed = 0;
            follow();
            set_anim(jet::kHover);
            links.voice_event(self, 0x4A, self.rot.y);
            break;
        case MovementMode::UnderWater:
            if (state.controls_locked == 0) set_camera_mode(CameraMode::Swim);
            body.dodge_state = 0;
            body.dodge_speed = 0;
            world.scripts().start(self.self, "splash", "OBJ");
            links.sound_default_volume(PlayerLinks::kMainBank, 0x22);
            set_anim(self.water_y + 1000 < self.pos.y ? swim::kRest : swim::kSurface);
            break;
    }
}

void PlayerController::update_movement_mode() {
    if (state.movement_mode != body.previous_movement_mode && body.death == 0 && state.controls_locked == 0) {
        const s32 set = mode() == MovementMode::Ground && carrying() ? kAnimSetCarry : kAnimSets[state.movement_mode];
        links.anim_bank_select(self, set, 0);
        if (links.anim_bank_use(self, set, 0) == 1) {
            if (mode() == MovementMode::UnderWater) {
                if (self.jetpack) world.scripts().raise_event(self.jetpack, kEventTakenOff);
                reset_camera_offsets(world, slot);
                reset_camera_speeds(world, slot);
            }
            if (static_cast<MovementMode>(body.previous_movement_mode) == MovementMode::UnderWater) {
                // The script is looked for before the event, which can start others.
                ScriptInstance* ripples = world.scripts().find_running(self.self, "ripples");
                const s32 number = ripples != nullptr ? world.scripts().number_of(*ripples) : 0;
                raise(kEventLeftWater);
                if (number != 0) world.scripts().free_script(number);
                reset_camera_offsets(world, slot);
                reset_camera_speeds(world, slot);
            }
            enter_movement_mode();
        } else {
            // The animations are not there yet: stay in the old mode for another frame.
            if (mode() == MovementMode::UnderWater) self.vel.y /= 3;
            // The original also goes back to the -1 that release_camera leaves here, and then never moves again.
            if (body.previous_movement_mode < 0) return;
            state.movement_mode = body.previous_movement_mode;
        }
    }
    body.previous_movement_mode = state.movement_mode;
}

void PlayerController::look_around() {
    const auto yaw_difference = [&] { return angle_difference(self.rot.y, body.camera_wanted_rot.y); };
    if (body.view_active != 0) {  // the view turns as always, he only stands still for it
        if (mode() != MovementMode::UnderWater && body.airborne == 0 && mode() != MovementMode::Hanging) set_idle_anim();
        return;
    }
    s32 pitch = 0;
    s32 yaw = 0;
    if (held(kButtonL1)) {
        pitch = -(state.left_stick_y * kStickLook >> 12);
        yaw = state.left_stick_x * kStickLook >> 12;
        if (held(kButtonLeft)) yaw -= kButtonLook;
        if (held(kButtonRight)) yaw += kButtonLook;
        if (held(kButtonUp)) pitch -= kButtonLook;
        if (held(kButtonDown)) pitch += kButtonLook;
    } else {
        pitch = -(state.right_stick_y * kStickLook >> 12);
        yaw = state.right_stick_x * kStickLook >> 12;
    }
    Vec3s& wanted = body.camera_wanted_rot;
    const s32 aside = yaw_difference();
    if ((yaw < 0 && aside < 0x400) || (yaw > 0 && aside > -0x400)) wanted.y = static_cast<s16>(wanted.y + yaw);

    s32 height = 0;  // of the view between kLookLowest and kLookHighest
    if (mode() != MovementMode::UnderWater) {
        height = angle_difference(0, (wanted.x + state.camera_pitch - 0x13E) & 0xFFF);
        if (body.airborne == 0 && mode() != MovementMode::Hanging) set_idle_anim();
    } else {
        const s32 anim = self.anim_id;
        const bool at_surface = anim == swim::kSurfaceMove || anim == swim::kSurface || anim == swim::kSurfaceLeft ||
                                anim == swim::kSurfaceRight;
        const s32 level = at_surface ? 0xEE4 : (self.rot.x - 0x6AA) & 0xFFF;
        height = angle_difference(level, (wanted.x + state.camera_pitch) & 0xFFF);
    }
    if (height < kLookLowest || height > kLookHighest) {
        const s32 to_highest = angle_difference(height, kLookHighest) / 4;
        const s32 to_lowest = angle_difference(height, kLookLowest) / 4;
        wanted.x = static_cast<s16>(wanted.x + (std::abs(to_lowest) < std::abs(to_highest) ? to_lowest : to_highest));
    }
    if ((pitch < 0 && height < kLookHighest) || (pitch > 0 && height > kLookLowest)) {
        wanted.x = static_cast<s16>(wanted.x + pitch);
    }
    wanted.x &= 0xFFF;
    body.camera_wanted_arm_rot.x = static_cast<s16>((wanted.x + 0x136) & 0xFFF);
    wanted.y &= 0xFFF;
    body.camera_wanted_arm_rot.y = wanted.y;
}

// R3, or L1 with L2 or L3: the camera keeps the present view until the button is pressed again.
void PlayerController::toggle_locked_camera() {
    if (body.view_active != 0) {  // it is turned by hand
        if (camera_mode() == CameraMode::Locked) camera.script_short_a = static_cast<s16>(CameraMode::Follow);
        return;
    }
    if (!pressed(kButtonR3) && !(held(kButtonL1) && (pressed(kButtonL2) || pressed(kButtonL3)))) return;
    if (camera_mode() == CameraMode::Locked) {
        camera.script_short_a = static_cast<s16>(body.saved_camera_mode);
        return;
    }
    set_camera_mode(CameraMode::Locked);
    body.camera_locked_view.x = body.camera_wanted_rot.x & 0xFFF;
    body.camera_locked_view.y = (body.camera_wanted_rot.y - body.wanted_yaw) & 0xFFF;
    body.camera_locked_view.z = (body.camera_wanted_rot.z - self.rot.z) & 0xFFF;
    body.camera_locked_distance = body.camera_wanted_offset.z;
}

void PlayerController::update_weapon() {
    const bool hands_free =
        ((mode() == MovementMode::Ground || mode() == MovementMode::Wading) && self.anim_id != anim::kUse &&
         self.anim_id != anim::kHit) ||
        (mode() == MovementMode::UnderWater && self.anim_id != swim::kUse && self.anim_id != swim::kHit) ||
        mode() == MovementMode::Jetpack;
    if (state.controls_locked != 0 || !hands_free) return;
    const s32 shot = links.weapon_update(self);
    if (shot == 0) return;
    // Standing the legs stay as they are, else the whole body above the feet takes part.
    self.upper_body_bone_limit = body.can_act != 0 && !carrying() ? 0xE : 0x1C;
    links.shoot(self, shot);
    links.upper_anim_restart_now(self, anim::kShotFired);
}

void PlayerController::update_environment() {
    update_death();
    update_surface_hazard();
    body.in_air = 0;
    body.previous_anim = self.anim_id;
    ++body.frames_since_hurt;
    record_safe_position();
    if ((self.contact_flags & kContactFloor) != 0) body.level_start_fall = 0;
    if (game.frame < 20) body.level_start_fall = 1;
    if (body.level_start_fall != 0) state.no_fall_damage = 1;
    keep_inside_levels();
    if ((body.held & kDodgeButtons) == kDodgeButtons && game.cheats_enabled != 0) {
        self.vel.y = -0x96;
        body.held &= ~static_cast<s32>(kDodgeButtons);
    }
    update_water_mode();
    self.tint_color = 0;
    if (body.quicksand_depth != 0) {
        update_quicksand();
    } else if (carrying()) {
        state.max_speed = 0x134;
    } else if (mode() == MovementMode::UnderWater) {
        state.max_speed = 0xF0;
    } else if (mode() == MovementMode::Jetpack) {
        state.max_speed = 0x134;
    } else {
        state.max_speed = 0x119;
    }
    update_movement_mode();

    if (state.controls_locked != 0) {
        if (camera_mode() == CameraMode::Locked) camera.script_short_a = static_cast<s16>(body.saved_camera_mode);
    } else {
        const bool wants_look = held(kButtonL1) || state.right_stick_x != 0 ||
                                (state.right_stick_y != 0 && camera_mode() != CameraMode::Scripted);
        if (wants_look) {
            if (camera_mode() == CameraMode::Locked && pressed(kButtonL1)) {
                camera.script_short_a = static_cast<s16>(body.saved_camera_mode);
            }
            if (camera_mode() != CameraMode::Locked) {
                if (!looking()) {
                    body.saved_camera_mode = camera.script_short_a;
                    set_camera_mode(CameraMode::Look);
                }
                look_around();
            }
        } else if (looking()) {
            camera.script_short_a = static_cast<s16>(body.saved_camera_mode);
        }
        toggle_locked_camera();
        update_weapon();
    }
    read_controls();
}

}  // namespace blasto
