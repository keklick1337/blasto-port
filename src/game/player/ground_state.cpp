#include "game/player/player_controller.h"

#include <algorithm>
#include <cstdlib>
#include <initializer_list>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kUpperBody = 0xE;  // bones below this number follow the upper animation
constexpr s32 kWholeBody = 0x1C;
constexpr s32 kHeadBone = 0x13;
constexpr s32 kTorsoBone = 0xF;

constexpr s32 kAnimSetIdle = 0xB;
constexpr s32 kIdleVariations = 9;

constexpr s32 kYawWithoutWall = 0x400;  // what the original computes from no wall

constexpr s32 kStepLeft = 0x100;
constexpr s32 kStepRight = 0x200;
constexpr s32 kStepLand = 0x400;

constexpr s32 kHurtingFall = 6000;
constexpr s32 kDeadlyFall = 7000;
constexpr s32 kNever = 10000000;  // limits while the level ends
constexpr s32 kNeverDeadly = 100011000;

}  // namespace

// --- Where the body, the chest and the head point --------------------------------------------------------------------

void PlayerController::follow_wanted_yaw(s32 divisor) {
    self.rot.y = static_cast<s16>((self.rot.y + angle_difference(body.wanted_yaw, self.rot.y) / divisor) & kAngleMask);
}

void PlayerController::turn_body() {
    self.move_speed = std::max(std::min(self.move_speed, state.max_speed), -state.max_speed);
    body.airborne = 0;
    const bool scripted = self.anim_set_is_scripted == 1 || state.controls_locked != 0;
    // The chest turns too while looking around.
    const auto look_with_chest = [&] {
        self.look_bone = kHeadBone;
        self.move_speed = 0;
        if (self.anim_status == kAnimPlaying) self.torso_bone = kTorsoBone;
    };
    switch (mode()) {
        case MovementMode::UnderWater:
            if (scripted) {
                self.look_bone = 0;
                self.torso_bone = 0;
                body.aim_yaw = body.wanted_yaw;
            } else {
                if (looking()) {
                    look_with_chest();
                } else {
                    self.torso_bone = 0;
                    self.look_bone = 0;
                }
                body.steady_aim_frames = 0;
                body.turning_feet = 0;
                follow_wanted_yaw(3);
            }
            break;
        case MovementMode::Jetpack:
            self.torso_bone = looking() ? kTorsoBone : 0;
            if (looking()) self.look_bone = kHeadBone;
            body.steady_aim_frames = 0;
            follow_wanted_yaw(4);
            break;
        default:
            if (scripted) {
                body.aim_yaw = body.wanted_yaw;
                break;
            }
            if (self.anim_id == anim::kTurnLeft || self.anim_id == anim::kTurnRight) {
                turn_on_the_spot();
                break;
            }
            body.steady_aim_frames = 0;
            body.turning_feet = 0;
            if (self.anim_id == anim::kBackflip) {
                body.wanted_yaw = self.rot.y;
            } else if (self.anim_id != anim::kWalkBack) {
                if (looking()) {
                    look_with_chest();
                } else {
                    if (self.anim_status == kAnimPlaying)
                        self.torso_bone = self.anim_id == anim::kIdle ? kTorsoBone : 0;
                    self.look_bone = kHeadBone;
                }
            }
            follow_wanted_yaw(3);
            break;
    }
    body.aim_yaw =
        angle_difference(body.wanted_yaw, body.aim_yaw) != 0 ? body.wanted_yaw & kAngleMask : body.wanted_yaw;
    aim_by_view();
}

// Only the upper body follows the wanted yaw at first; the feet step round when it is more than 30 degrees away or has
// not changed for a second.
void PlayerController::turn_on_the_spot() {
    self.look_bone = kHeadBone;
    self.torso_bone = kTorsoBone;
    if ((body.steady_aim_frames > 30 || std::abs(angle_difference(body.wanted_yaw, self.rot.y)) > 0x155) &&
        body.turning_feet == 0) {
        body.steady_aim_frames = 0;
        body.turning_feet = 1;
    }
    if (body.previous_aim_yaw != body.aim_yaw) {
        body.steady_aim_frames = 0;
    } else {
        ++body.steady_aim_frames;
    }
    body.previous_aim_yaw = body.aim_yaw;
}

void PlayerController::update_upper_anim() {
    if (body.can_act == 0) body.idle_frames = 0;
    const auto advance = [&](s32 speed) {
        if (links.upper_anim_advance(self, self.upper_anim_id, speed, 0x100) != kAnimFinished) return;
        self.upper_body_bone_limit = 0;
        links.upper_anim_set_now(self, anim::kIdle);
    };
    switch (self.upper_anim_id) {
        case anim::kIdle:
            self.upper_body_bone_limit = 0;
            self.upper_anim_frame = self.anim_frame;
            self.upper_anim_next_frame = self.anim_next_frame;
            break;
        case anim::kStumble:
            body.idle_frames = 0;
            body.frames_since_hurt = 0;
            self.upper_body_bone_limit = kUpperBody;
            advance(0x100);
            break;
        case anim::kShotFired:
            body.idle_frames = 0;
            advance(0x119);
            break;
        case anim::kShotFired2:
            body.idle_frames = 0;
            self.upper_body_bone_limit = body.can_act != 0 && !carrying() ? kUpperBody : kWholeBody;
            advance(0x119);
            break;
        default:
            break;
    }
}

void PlayerController::turn_torso() {
    const auto ease = [](s16& value, s32 target, s32 divisor) {
        value = static_cast<s16>((value + angle_difference(target, value) / divisor) & kAngleMask);
    };
    if (looking()) {
        const s32 limit = 0x38E;
        const s32 pitch = std::clamp(angle_difference(body.camera_wanted_rot.x, self.rot.x), -limit, limit);
        const s32 yaw = std::clamp(angle_difference(body.camera_wanted_rot.y, self.rot.y), -limit, limit);
        ease(self.torso_rot.x, (pitch + 0x12C) & kAngleMask, 4);
        ease(self.torso_rot.y, -yaw & kAngleMask, 2);
        ease(self.torso_rot.z, 0, 4);
        ease(self.look_rot.y, (self.rot.y - self.torso_rot.y - body.camera_wanted_rot.y) & kAngleMask, 5);
    } else {
        const bool aims = body.view_active != 0 && body.view_aim_frames != 0;
        ease(self.torso_rot.x, aims ? body.view_pitch & kAngleMask : 0, 4);
        ease(self.torso_rot.y, (self.rot.y - body.aim_yaw) & kAngleMask, 2);
        ease(self.torso_rot.z, 0, 4);
        ease(self.look_rot.y, (self.rot.y - self.torso_rot.y - body.wanted_yaw) & kAngleMask, 5);
    }
}

// --- On foot ---------------------------------------------------------------------------------------------------------

void PlayerController::apply_wading_drag() {
    if (mode() != MovementMode::Wading) return;
    self.vel.x = self.vel.x * 2500 / 4096;
    self.vel.z = self.vel.z * 2500 / 4096;
    self.forward_speed = static_cast<s16>(self.forward_speed * 2800 / 4096);
}

void PlayerController::floor_step(s32 step) { links.footstep(self, step | links.surface_below(self)); }

// The feet step round until they stand below the shoulders again.
void PlayerController::step_round() {
    const s32 before = self.anim_frame;
    const auto steps = [&](s32 first, s32 second, std::initializer_list<s32> alone) {
        if (carrying()) {
            links.anim_step(self, false, before, self.anim_frame, first, kStepLeft);
            links.anim_step(self, false, before, self.anim_frame, second, kStepRight);
            return;
        }
        bool once = false;
        for (const s32 frame : alone) {
            links.anim_step(self, once, before, self.anim_frame, frame, once ? kStepLeft : kStepRight);
            once = !once;
        }
    };
    if (self.anim_id == anim::kTurnLeft) {
        loop(anim::kTurnLeft, 0x80, 0x40);
        steps(0x253, 0x257, {0x5B, 0x5E, 0x62, 0x65});
    }
    if (self.anim_id == anim::kTurnRight) {
        loop(anim::kTurnRight, 0x80, 0x40);
        steps(0x264, 0x268, {0xBB, 0xBE, 0xC3, 0xC6});
    }
    const s32 difference = angle_difference(body.wanted_yaw, self.rot.y);
    if (self.anim_status == kAnimFinished || std::abs(difference) < 0x71) {
        floor_step(kStepLeft);
        set_idle_anim();
        body.turning_feet = 0;
    }
    if (difference < -0x200) self.rot.y = static_cast<s16>((body.wanted_yaw + 0x200) & kAngleMask);
    if (difference > 0x200) self.rot.y = static_cast<s16>((body.wanted_yaw - 0x200) & kAngleMask);
}

// After standing a while he plays one of nine little scenes.
void PlayerController::wait_for_performance() {
    loop(anim::kIdle, 0x80, 0x2A);
    if (self.anim_status != kAnimFinished || carrying() || looking()) return;
    if (body.idle_frames++ <= 60 || state.controls_locked != 0 || links.is_loading()) return;
    links.anim_bank_select(self, kAnimSetIdle, body.idle_variation);
    const s32 result = links.anim_bank_use(self, kAnimSetIdle, body.idle_variation);
    if (result == 0) return;
    if (result == 1) links.anim_restart(self, body.idle_variation);
    body.idle_frames = 0;
    body.idle_variation = world.random().below(kIdleVariations);
}

void PlayerController::idle_state() {
    self.forward_speed = 0;
    body.can_act = 1;
    if (body.turning_feet != 0) {
        step_round();
    } else {
        wait_for_performance();
    }
    if (self.anim_status == kAnimPlaying) self.param_c = 0;
    if ((self.contact_flags & kContactAnyWall) == kContactFront && self.move_speed > 0 && body.quicksand_depth == 0) {
        Surface wall;
        // Where two levels overlap the wall may be noted under a cell of the other one. The original then reads memory
        // without a polygon, mostly zeros: steep.
        const bool noted = self.wall_triangle != 0 && (contact(ContactSlot::Wall, wall) || !self.wall_actor);
        const bool steep = noted && wall.normal.y <= 0xAF0 && body.ground_normal.y >= 0xAF0;
        if (mode() == MovementMode::Wading && climb_out_of_water(self.depth - 0x78, self.rot.x, self.rot.z)) {
            links.voice_climb(self);
        } else if (steep) {
            set_anim(anim::kPush);
        }
    } else if (self.move_speed > 0) {
        if (mode() == MovementMode::Wading) {
            set_anim(anim::kWade);
        } else {
            set_anim(body.walking != 0 ? anim::kStartWalk : anim::kStartRun);
        }
    }
    if (self.move_speed < 0) set_anim(state.left_stick_y < -0x73 ? anim::kRunBack : anim::kWalkBack);
}

void PlayerController::use_state() {
    self.forward_speed = 0;
    loop(anim::kUse, 0x80, 0x40);
    Surface used;
    if (used_surface(used)) {
        const s32 facing = (surface_yaw(used) + 0x800) & kAngleMask;
        body.wanted_yaw = (body.wanted_yaw - angle_difference(body.wanted_yaw & kAngleMask, facing) / 4) & kAngleMask;
        const bool touches = carrying() ? self.anim_status == kAnimFinished
                                        : self.anim_frame == (links.anim_first_frame(self, anim::kUse) + 5) << 8;
        if (touches) use_surface(used);
    }
    if (self.anim_status == kAnimFinished) set_idle_anim();
}

void PlayerController::push_state() {
    const s32 before = self.anim_frame;
    Surface wall;
    const bool touches = self.wall_triangle != 0;
    if (self.anim_status == kAnimStarted) {
        body.push_yaw = contact(ContactSlot::Wall, wall) ? (surface_yaw(wall) + 0x800) & kAngleMask : kYawWithoutWall;
    }
    body.push_frames = !touches && self.anim_status != kAnimStarted ? body.push_frames - 1 : 6;
    if (touches) {
        self.forward_speed = static_cast<s16>(self.move_speed / 5);
        body.wanted_yaw -= angle_difference(body.wanted_yaw & kAngleMask, body.push_yaw) / 4;
        if (self.anim_status == kAnimFinished && contact(ContactSlot::Wall, wall)) use_surface(wall);
    } else if (body.push_frames >= 4) {
        self.forward_speed = static_cast<s16>(self.move_speed / 5);
    } else {
        self.forward_speed /= 2;
    }
    loop(anim::kPush, 0x80, 0x40);
    if ((game.frame & 1) != 0 && touches && !self.wall_actor) self.pos = self.prev_pos;
    if (self.anim_status == kAnimPlaying && (self.move_speed <= 0 || body.push_frames == 0)) set_idle_anim();
    links.anim_step(self, true, before, self.anim_frame, 0x17F, kStepLeft);
    links.anim_step(self, false, before, self.anim_frame, 0x189, kStepRight);
}

void PlayerController::hit_state() {
    const s32 before = self.anim_frame;
    self.upper_body_bone_limit = 0;
    loop(anim::kHit, 0x100, 0x40);
    links.anim_sound(self, true, before, self.anim_frame, 0xD7, kBankEffects, 0x35);
    links.anim_sound(self, false, before, self.anim_frame, 0xDE, kBankEffects, 0x35);
    if (self.anim_status == kAnimFinished) set_idle_anim();
}

void PlayerController::start_moving(s32 anim, s32 divisor, s32 step_frame, s32 next) {
    const s32 before = self.anim_frame;
    self.forward_speed = static_cast<s16>(self.move_speed / divisor);
    loop(anim, 0x80, 0x80);
    if (self.move_speed <= 0 || self.wall_triangle != 0) set_idle_anim();
    links.anim_step(self, true, before, self.anim_frame, step_frame, kStepLeft);
    if (self.anim_status == kAnimFinished) set_anim_now(next);
}

void PlayerController::moving_state(s32 anim) {
    const bool runs = anim == anim::kRun;
    const s32 before = self.anim_frame;
    self.forward_speed = static_cast<s16>(self.move_speed / (runs ? 5 : 10));
    loop(anim, runs ? self.move_speed : self.move_speed / 2, 0x55);
    if (self.anim_status == kAnimPlaying) self.param_c = 0;
    if (runs) {
        links.anim_step(self, true, before, self.anim_frame, carrying() ? 0x1FB : 0x12, kStepLeft);
        links.anim_step(self, false, before, self.anim_frame, carrying() ? 0x1ED : 0x1E, kStepRight);
    } else if (carrying()) {
        links.anim_step(self, false, before, self.anim_frame, 0x1D8, kStepRight);
        links.anim_step(self, true, before, self.anim_frame, 0x1DE, kStepLeft);
    } else {
        links.anim_step(self, true, before, self.anim_frame, 1, kStepLeft);
        links.anim_step(self, false, before, self.anim_frame, 9, kStepRight);
    }
    if (self.move_speed <= 0 || self.wall_triangle != 0) set_idle_anim();
    if (runs) {
        if (body.walking != 0) set_anim(anim::kWalk);
        if (self.water_y < self.pos.y - 0x10A) {
            set_mode(MovementMode::Wading);
            set_anim(anim::kWade);
        }
    } else if (body.walking == 0) {
        set_anim(anim::kRun);
    }
}

void PlayerController::wade_state() {
    self.forward_speed = static_cast<s16>(self.move_speed / 10);
    loop(anim::kWade, self.move_speed, 0x55);
    if (self.anim_status == kAnimPlaying) self.param_c = 0;
    if (self.move_speed <= 0 || self.wall_triangle != 0) set_idle_anim();
    if (self.water_y >= self.pos.y - self.height / 3) set_mode(MovementMode::Ground);
}

void PlayerController::edge_stop_state() {
    self.forward_speed = static_cast<s16>(self.move_speed);
    if (loop(anim::kEdgeStop, 0x100, 0x40) == kAnimFinished) {
        set_idle_anim();
        body.edge_guard_active = 0;
    }
    if (self.move_speed < 0 || self.wall_triangle != 0) set_idle_anim();
}

void PlayerController::sidestep_state(s32 anim, s32 step) {
    self.forward_speed = 0;
    if (loop(anim, 0x100, 0x80) == kAnimFinished) {
        floor_step(step);
        set_idle_anim();
    }
    apply_wading_drag();
    stop_at_edge();
}

void PlayerController::fall_off_backwards() {
    if (self.floor_y - self.pos.y <= 200) return;
    set_anim(anim::kFall);
    body.takeoff_speed = 0x2000;
    self.vel.x = 0;
    self.vel.z = 0;
    self.forward_speed = 0;
    self.move_speed = 0;
}

void PlayerController::back_state() {
    if (pressed(kButtonDown)) set_anim(anim::kRunBack);
    const auto stop = [&] {
        set_idle_anim();
        self.forward_speed = 0;
    };
    if (self.anim_frame >> 8 >= links.anim_first_frame(self, anim::kWalkBack) + 6 && self.move_speed >= 0) stop();
    const s32 before = self.anim_frame;
    self.forward_speed = -0x12;
    if (loop(anim::kWalkBack, 0x100, 0x100) == kAnimFinished) stop();
    apply_wading_drag();
    fall_off_backwards();
    const s32 first = links.anim_first_frame(self, anim::kWalkBack);
    links.anim_step(self, true, before, self.anim_frame, first + 10, kStepLeft);
    links.anim_step(self, true, before, self.anim_frame, first + 13, kStepRight);
}

void PlayerController::run_back_state() {
    const s32 before = self.anim_frame;
    body.airborne = 1;
    if (carrying()) {
        if (loop(anim::kWalkBack, 0x100, 0x100) == kAnimFinished) {
            set_idle_anim();
            self.forward_speed = 0;
        } else {
            self.forward_speed = -0x33;
        }
    } else if (loop(anim::kRunBack, 0x100, 0x100) == kAnimFinished && self.move_speed >= 0) {
        set_idle_anim();
    }
    links.anim_step(self, true, before, self.anim_frame, links.anim_first_frame(self, anim::kRunBack) + 9, kStepLeft);
    apply_wading_drag();
    fall_off_backwards();
}

void PlayerController::backflip_state() {
    const auto let_go = [&] {
        if (!carrying()) return;
        self.mount = {};
        self.active_anim_set = 0;
    };
    if (loop(anim::kBackflip, 0x100, 0x100) == kAnimFinished) {
        if ((self.contact_flags & kContactFloor) != 0) floor_step(kStepLand);
        set_idle_anim();
        let_go();
    }
    apply_wading_drag();
    if (self.anim_frame >> 8 >= links.anim_first_frame(self, anim::kBackflip) + 0x18 &&
        (self.contact_flags & kContactFloor) == 0) {
        set_anim(anim::kFall);
        let_go();
    }
}

// --- In the air ------------------------------------------------------------------------------------------------------

bool PlayerController::has_jetpack_fuel() {
    const Actor* pack = jetpack();
    return pack != nullptr && !carrying() && pack->script_short_b > 0;
}

bool PlayerController::fell_more_than(s32 height, s32 while_ending) const {
    const s32 fallen = self.pos.y - body.fall_start_y;
    return fallen > (game.level_ending != 0 ? while_ending : height);
}

// A deep fall switches the jetpack on by itself.
bool PlayerController::start_jetpack_in_fall() {
    if (!has_jetpack_fuel() || (!fell_more_than(kHurtingFall, kNever) && body.jetpack_wanted == 0)) return false;
    set_mode(MovementMode::Jetpack);
    return true;
}

// The first frames of a jump: the speed of the button, and the jetpack when it is pressed again.
bool PlayerController::take_off() {
    if (self.script_short_a < 5) {
        self.vel.y = self.param_c;
        return true;
    }
    if (body.jetpack_wanted == 0 || !has_jetpack_fuel()) return true;
    set_mode(MovementMode::Jetpack);
    return false;
}

void PlayerController::jump_state() {
    if (!take_off()) return;
    body.airborne = 1;
    ++self.script_short_a;
    self.forward_speed = static_cast<s16>(self.move_speed / 4);
    if (once(anim::kJump, 0x100, 0x100) == kAnimFinished ||
        (self.script_short_a >= 6 && (self.contact_flags & kContactFloor) != 0)) {
        set_anim_now(anim::kFall);
        self.script_short_a = 0;
    }
}

void PlayerController::run_jump_state() {
    if (!take_off()) return;
    body.airborne = 1;
    self.forward_speed = static_cast<s16>(self.move_speed / 4);
    ++self.script_short_a;
    if (once(anim::kRunJump, 0x100, 0x80) == kAnimFinished) {
        set_anim(anim::kRunJumpAir);
        self.script_short_a = 0;
    }
}

void PlayerController::die_of_landing() {
    if (!fell_more_than(kHurtingFall, kNever)) return;
    links.sound(kBankBlasto, 0x27);
    die(0, anim::kDieFallen);
}

void PlayerController::check_long_fall() {
    if (body.death == 0 && state.no_fall_damage == 0) {
        if (fell_more_than(kDeadlyFall, kNeverDeadly)) die(0, anim::kLongFall);
    } else {
        body.fall_start_y = self.pos.y;
    }
    state.no_fall_damage = 0;
}

void PlayerController::fall_state() {
    if (start_jetpack_in_fall()) return;
    body.airborne = 1;
    self.forward_speed = static_cast<s16>(self.move_speed / 4);
    const s32 before = self.anim_frame;
    loop(anim::kFall, 0x100, 0x80);
    if (++self.script_short_a != 1 && (self.contact_flags & kContactFloor) != 0) {
        if (self.vel.y <= 0) {
            self.vel.y = -self.vel.y;
        } else if (body.quicksand_depth == 0) {
            floor_step(kStepLand);
            if (self.move_speed > 0) {
                set_anim(body.walking != 0 ? anim::kWalk : anim::kRun);
                self.param_c = 0;
                self.script_short_a = 0;
            } else {
                set_anim_now(anim::kLand);
            }
        }
        if (body.death == 0 && state.no_fall_damage == 0) die_of_landing();
    }
    check_long_fall();
    links.anim_step(self, true, before, self.anim_frame, 0x8D, kStepLand);
}

void PlayerController::run_jump_air_state() {
    if (start_jetpack_in_fall()) return;
    body.airborne = 1;
    self.forward_speed = static_cast<s16>(self.move_speed / 4);
    once(anim::kRunJumpAir, 0x100, 0x80);
    if (self.script_short_a++ >= 0 && (self.contact_flags & kContactFloor) != 0) {
        if (self.vel.y <= 0) {
            self.vel.y = -self.vel.y;
        } else {
            floor_step(kStepLand);
            if (self.move_speed > 0) {
                set_anim_now(body.walking != 0 ? anim::kWalk : anim::kRun);
                self.param_c = 0;
                self.script_short_a = 0;
            } else {
                set_anim(anim::kRunJumpLand);
            }
        }
        if (body.death == 0 && state.no_fall_damage == 0) {
            die_of_landing();
        } else {
            body.fall_start_y = self.pos.y;
        }
        state.no_fall_damage = 0;
    }
    check_long_fall();
}

void PlayerController::land_state(s32 anim, s32 blend) {
    self.forward_speed = 0;
    body.takeoff_speed = self.move_speed;
    if (once(anim, 0x100, blend) == kAnimFinished || self.move_speed > 0) {
        if (self.move_speed > 0) {
            set_anim(body.walking != 0 ? anim::kWalk : anim::kRun);
        } else {
            set_idle_anim();
        }
        self.vel.y = 1;
        self.param_c = 0;
        self.script_short_a = 0;
    }
    // The original compares a frame with a 24.8 number: true at once.
    if (links.anim_first_frame(self, anim) + 5 < self.anim_frame) self.param_c = 0;
}

// --- Hanging ---------------------------------------------------------------------------------------------------------

void PlayerController::hanging_state(s32 anim) {
    body.airborne = 1;
    self.vel.y = 0;
    if (anim != anim::kHang) {
        if (once(anim, 0x80, 0x80) == kAnimFinished) set_anim(anim::kHang);
        return;
    }
    loop(anim::kHang, 0x80, 0x40);
    if (fell_more_than(kHurtingFall, kNever)) die(0, anim::kLongFall);
    body.off_ground_frames = 0x64;
    body.takeoff_yaw = body.wanted_yaw;
    body.takeoff_speed = self.move_speed;
    body.fall_start_y = self.pos.y;
}

void PlayerController::climb_up_state() {
    const s32 before = self.anim_frame;
    self.vel.y = 0;
    self.forward_speed = 5;
    if (once(anim::kClimbUp, 0x80, 0x55) == kAnimFinished) {
        body.previous_movement_mode = 0;
        set_mode(MovementMode::Ground);
        set_anim_now(anim::kIdle);
    }
    links.anim_step(self, false, before, self.anim_frame, 0xEA, kStepLeft);
    links.anim_step(self, true, before, self.anim_frame, 0xF0, kStepRight);
}

// --- Dying -----------------------------------------------------------------------------------------------------------

void PlayerController::watch_death() {
    set_camera_mode(CameraMode::Death);
    set_camera_offsets(world, slot, -0x96, 0, -0x5DC, -0x5DC);
}

void PlayerController::crushed_state() {
    self.scale.y /= 2;
    self.pos = self.prev_pos;
    self.forward_speed = 0;
    self.move_speed = 0;
    once(anim::kCrushed, 0x80, 0x2A);
    if (self.script_short_a++ > 30) request_game_exit(world, slot, kExitCrushed);
}

void PlayerController::die_state() {
    self.forward_speed = static_cast<s16>(self.move_speed / 10);
    state.controls_locked = 1;
    const s32 before = self.anim_frame;
    if (once(anim::kDie, 0x80, carrying() ? 0x19 : 0x100) == kAnimFinished) {
        if ((self.contact_flags & kContactFloor) != 0) {
            body.death = 0;
            die(0, anim::kDieFallen);
        } else {
            watch_death();
        }
    }
    if (self.script_short_a++ >= 30) request_game_exit(world, slot, kExitDied);
    links.anim_step(self, true, before, self.anim_frame, 0x115, kStepLeft);
    body.turning_feet = 0;
}

void PlayerController::die_fallen_state() {
    ++self.script_short_a;
    if (self.anim_status == kAnimStarted) floor_step(kStepFallDead);
    state.controls_locked = 1;
    self.move_speed = 0;
    self.forward_speed = 0;
    self.vel.y = 0;
    watch_death();
    if (once(anim::kDieFallen, 0x80, carrying() ? 0x19 : 0x100) == kAnimFinished && self.script_short_a < 30) {
        request_game_exit(world, slot, kExitFell);
    }
    if (self.script_short_a >= 30) request_game_exit(world, slot, kExitDied);
    body.turning_feet = 0;
}

void PlayerController::long_fall_state() {
    self.vel.y = 200;
    body.in_air = 1;
    watch_death();
    if (self.anim_status == kAnimStarted) links.voice_long_fall(self);
    if (loop(anim::kLongFall, 0x100, 0x40) == kAnimFinished) request_game_exit(world, slot, kExitFell);
    if ((self.contact_flags & kContactFloor) != 0 && body.quicksand_depth == 0) {
        links.voice_stop_centred();
        links.sound(kBankBlasto, 0x27);
        body.death = 0;
        die(0, anim::kDieFallen);
    }
    if (self.script_short_a++ >= 30) request_game_exit(world, slot, kExitDied);
}

void PlayerController::update_ground_state() {
    if (self.anim_set_is_scripted == 1 || static_cast<u16>(self.active_anim_set) == 4) {
        update_special_anim();
    } else {
        switch (self.anim_id) {
            case anim::kIdle:
            case anim::kTurnLeft:
            case anim::kTurnRight:
                idle_state();
                break;
            case anim::kEdgeStop:
                edge_stop_state();
                break;
            case anim::kStartWalk:
                start_moving(anim::kStartWalk, 10, 0x391, anim::kWalk);
                break;
            case anim::kStartRun:
                start_moving(anim::kStartRun, 5, 0x398, anim::kRun);
                break;
            case anim::kCrushed:
                crushed_state();
                break;
            case anim::kRunBack:
                run_back_state();
                break;
            case anim::kUse:
                use_state();
                break;
            case anim::kHit:
                hit_state();
                break;
            case anim::kPush:
                push_state();
                break;
            case anim::kDieFallen:
                die_fallen_state();
                break;
            case anim::kWalk:
            case anim::kRun:
                moving_state(self.anim_id);
                break;
            case anim::kStumble:
                self.forward_speed = static_cast<s16>(self.move_speed / 10);
                if (once(anim::kStumble, 0x80, 0x100) == kAnimFinished) set_idle_anim();
                body.turning_feet = 0;
                break;
            case anim::kDie:
                die_state();
                break;
            case anim::kRunJump:
                run_jump_state();
                break;
            case anim::kRunJumpAir:
                run_jump_air_state();
                break;
            case anim::kRunJumpLand:
                land_state(anim::kRunJumpLand, 0x80);
                break;
            case anim::kJump:
                jump_state();
                break;
            case anim::kFall:
                fall_state();
                break;
            case anim::kLand:
                land_state(anim::kLand, 0x100);
                break;
            case anim::kLongFall:
                long_fall_state();
                break;
            case anim::kStepLeft:
            case anim::kDodgeLeft:
                sidestep_state(self.anim_id, kStepLeft);
                break;
            case anim::kStepRight:
            case anim::kDodgeRight:
                sidestep_state(self.anim_id, kStepRight);
                break;
            case anim::kWade:
                wade_state();
                break;
            case anim::kWalkBack:
                back_state();
                break;
            case anim::kBackflip:
                backflip_state();
                break;
            case anim::kHang:
            case anim::kShuffleLeft:
            case anim::kShuffleRight:
                hanging_state(self.anim_id);
                break;
            case anim::kClimbUp:
                climb_up_state();
                break;
            default:
                break;
        }
    }
    apply_hazard_damage(0, mode() == MovementMode::Hanging ? anim::kLongFall : anim::kDie);
}

void PlayerController::update_state() {
    turn_body();
    update_upper_anim();
    body.can_act = 0;
    if (body.death == 0) self.scale.y = 0x1000;
    switch (mode()) {
        case MovementMode::UnderWater:
            update_swimming_state();
            break;
        case MovementMode::Jetpack:
            update_flying_state();
            break;
        default:
            update_ground_state();
            break;
    }
    if ((self.contact_flags & kContactFloor) != 0) {
        body.off_ground_frames = 0;
        body.takeoff_yaw = body.wanted_yaw;
        body.takeoff_speed = self.move_speed;
        body.fall_start_y = self.pos.y;
    }
    if (mode() == MovementMode::Hanging) {
        self.torso_bone = 0;
        self.look_bone = 0;
    }
    turn_torso();
}

}  // namespace blasto
