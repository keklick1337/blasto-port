#include "game/player/player_controller.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kKindEnemy = 2;  // of Actor::collision_kind
constexpr s32 kRayWalls = 3;
constexpr s32 kRayFloors = 4;
constexpr s32 kStickRest = 0x28;  // a stick pushed less far does not walk
constexpr s32 kAcceleration = 0x55;
constexpr s32 kJumpKept = 6;     // frames a jump asked for in the air waits for the ground
constexpr s32 kEventPickedUp = 10;  // the babe is let go

constexpr s32 kEventSwimsAtSurface = 0x1C;
constexpr s32 kEventDives = 0x13;
constexpr s32 kDiverUp = 0x871;  // limits of the diver's pitch
constexpr s32 kDiverLevel = 0xFF4;
constexpr s32 kDepthForDodge = 0x190;

constexpr s32 kJetLevel = 0x800;  // flight_direction

constexpr u32 kDirectionButtons = kButtonUp | kButtonRight | kButtonDown | kButtonLeft;
constexpr u32 kDodgeButtons = kButtonL2 | kButtonR2;

// [8005EFD4]
bool enemy_near(World& world, const Actor& self, s32 distance) {
    for (const Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
        if (a != &self && a->being_removed == 0 && (a->collision_kind & kKindEnemy) != 0 &&
            distance_squared(a->pos, self.pos) < distance) {
            return true;
        }
    }
    return false;
}

}  // namespace

void PlayerController::use_and_hit() {
    if (mode() != MovementMode::UnderWater && pressed(kButtonTriangle)) {
        Vec3i direction{};
        add_forward(direction, self.rot.x, body.aim_yaw, self.rot.z, self.depth + 0x1E);
        const RayHit hit = links.cast_ray({self.pos.x, self.pos.y - 0x1CC, self.pos.z}, direction, kRayWalls);
        remember_used(hit);
        Surface surface;
        if (hit && links.surface_of(hit, surface) && surface.tag() != 0 &&
            links.find_tagged(surface.tag(), surface.tag_id)) {
            set_anim_now(anim::kUse);
        }
        if (carrying() && self.anim_id != anim::kUse) links.drop_egg(self);
    }
    // With an enemy in reach the fire button hits.
    if ((body.can_act == 0 && mode() != MovementMode::UnderWater) || !held(kButtonSquare)) return;
    const auto hit_with = [&](s32 anim, s32 reach_squared) {
        if (!enemy_near(world, self, reach_squared)) return;
        self.damage = 200;
        set_anim(anim);
        body.held &= ~static_cast<s32>(kButtonSquare);
    };
    const bool finished = self.anim_status == kAnimFinished;
    if ((mode() == MovementMode::Ground && self.anim_id != anim::kHit) || (self.anim_id == anim::kHit && finished)) {
        hit_with(anim::kHit, 0x77A10);
    }
    if ((mode() == MovementMode::UnderWater && self.anim_id != swim::kHit) ||
        (self.anim_id == swim::kHit && finished)) {
        hit_with(swim::kHit, 0x9C400);
    }
}

void PlayerController::remember_used(const RayHit& hit) {
    body.used_triangle = hit.triangle;
    if (!hit) return;
    body.used_level = hit.level;
    body.used_cell_x = hit.cell_x;
    body.used_cell_z = hit.cell_z;
}

// --- On the ground ---------------------------------------------------------------------------------------------------

void PlayerController::steer_on_ground() {
    s32 roll = 0;  // leans into the curve
    if (!looking()) {
        const s32 standing_speed = carrying() ? 0x5A : 0x46;
        const auto turn = [&](s32 by, bool right) {
            if (self.anim_id != anim::kLand) body.wanted_yaw = (body.wanted_yaw + by) & kAngleMask;
            if (body.can_act != 0 && body.turning_feet == 0 && self.move_speed == 0) {
                set_anim_now(right ? anim::kTurnRight : anim::kTurnLeft);
            }
        };
        if (state.left_stick_x != 0) {
            const s32 by = (state.left_stick_x * 0x70E) >> 12;
            if (self.forward_speed != 0) roll = -by;
            turn(by, by > 0);
        }
        // The buttons turn faster the longer they are held.
        const bool left = held(kButtonLeft);
        const u32 button = left ? kButtonLeft : kButtonRight;
        if (held(button)) {
            const s32 step = (self.forward_speed == 0 ? standing_speed : 0x2D) / 10;
            self.script_short_b =
                held_before(button) ? static_cast<s16>(std::min(self.script_short_b + 1, 10)) : s16{1};
            const s32 by = step * self.script_short_b;
            turn(left ? -by : by, !left);
            if (self.forward_speed != 0) roll = left ? self.script_short_b * 8 : -(self.script_short_b * 8);
        }
        if (held(kButtonR1)) body.walking = 1;
        if (state.left_stick_y > kStickRest && state.left_stick_y < 0x78) body.walking = 1;
        if (!held(kButtonL1) && (self.contact_flags & kContactFloor) != 0 && body.death == 0 && body.airborne == 0) {
            if (held(kButtonL2)) {
                set_anim(body.walking != 0 ? anim::kStepLeft : anim::kDodgeLeft);
            } else if (held(kButtonR2)) {
                set_anim(body.walking != 0 ? anim::kStepRight : anim::kDodgeRight);
            }
        }
    }
    self.rot.z = static_cast<s16>(angle_difference(self.rot.z, roll) * 2000 / 4096);
}

void PlayerController::jump_on_ground() {
    // script_short_c: frames after leaving the ground in which a jump still works. param_c: speed of the jump.
    if (self.script_short_c > 0) --self.script_short_c;
    const bool on_floor = (self.contact_flags & kContactFloor) != 0;
    if (on_floor && std::abs(body.ground_normal.y) > 0x800 &&
        (!carrying() || contact_kind(ContactSlot::Ground) != kSurfaceDeadly4)) {
        self.script_short_c = 4;
    }
    if (on_floor) {
        body.camera_freeze.y = 0;
    } else {
        body.in_air = 1;
    }
    // Pressed just before he lands counts when he does, also if it is let go by then.
    if (body.view_jump_frames > 0 && self.script_short_c == 0) --body.view_jump_frames;
    const bool kept = body.view_jump_frames > 0 && self.script_short_c > 0 && self.param_c == 0;
    if (!held(kButtonCross) && !kept) {
        body.jetpack_wanted = 0;
        return;
    }
    const bool again = kept || !held_before(kButtonCross);
    if (self.script_short_c > 0 && self.param_c == 0) {
        if (!again) return;
        body.view_jump_frames = 0;
        // The camera does not follow the hop.
        if (body.camera_freeze.y == 0 && !self.jetpack) body.camera_freeze.y = carrying() ? 0x24 : 0x19;
        self.param_c = carrying() ? -0x4B : -0x3C;
        self.script_short_a = 0;
        set_anim(body.airborne == 0 && self.move_speed > 0 ? anim::kRunJump : anim::kJump);
    } else {
        // Holding the button at the right moment jumps higher.
        if (self.script_short_a == 3) self.param_c -= carrying() ? 0x2D : 0x1E;
        if (again) body.jetpack_wanted = 1;
        if (again && body.view_active != 0 && !self.jetpack) body.view_jump_frames = kJumpKept;
    }
}

void PlayerController::choose_ground_speed() {
    if (looking()) return;
    const s32 stick = state.left_stick_y;
    if (body.airborne != 0) {
        if (std::abs(body.takeoff_speed - self.move_speed) >= 0x1000 && game.cheats_enabled == 0) return;
        if (held(kButtonUp) || stick > kStickRest) {
            self.move_speed += kAcceleration;
        } else if (held(kButtonDown) || stick < -kStickRest) {
            self.move_speed -= kAcceleration;
        } else {
            self.move_speed = 0;
        }
        return;
    }
    if (held(kButtonUp)) {
        self.move_speed += kAcceleration;
    } else if (held(kButtonDown)) {
        self.move_speed -= kAcceleration;
    } else {
        self.move_speed = 0;
    }
    if (std::abs(stick) > kStickRest) self.move_speed = (stick * 0x119400 / 0x80000) << body.walking;
}

// Keeps the walking player from stepping over an edge.
void PlayerController::guard_edge() {
    if (state.edge_guard_mode == 0 || (state.edge_guard_mode == 1 && self.anim_id != anim::kStartWalk)) {
        body.edge_guard_active = 0;
    }
    if (body.edge_guard_active != 0 && body.airborne == 0 && self.anim_id != anim::kRunJump &&
        state.no_fall_damage == 0 && state.edge_guard_disabled == 0) {
        const auto stands_at_edge = [&] { return self.anim_id == anim::kEdgeStop && self.active_anim_set == 0; };
        if (self.move_speed > 0) {
            if (stop_at_edge()) set_anim(anim::kEdgeStop);
            if (stands_at_edge() && (self.anim_frame >> 8) < links.anim_last_frame(self, anim::kEdgeStop) - 5) {
                self.move_speed = 0;
            }
        } else {
            if (self.move_speed == 0) stop_at_edge();
            if (stands_at_edge()) set_idle_anim();
        }
        if (self.ground_actor) body.edge_guard_active = 0;
    } else {
        body.edge_guard_active = self.ground_triangle != 0 && !self.ground_actor ? 1 : 0;
    }
}

void PlayerController::control_ground() {
    self.drag = {0x200, 0x1000, 0x200};
    if (body.gravity_start_frame < game.frame || self.ground_triangle != 0) {
        body.gravity_start_frame = game.frame;
        self.gravity = 12;
    }
    body.walking = 0;
    steer_on_ground();
    self.rot.x = 0;
    self.bottom_offset = 0;
    jump_on_ground();
    choose_ground_speed();
    guard_edge();
    if (!looking() && (held(kButtonDown) || state.left_stick_y < -kStickRest) && pressed(kButtonCross) &&
        self.anim_id != anim::kBackflip && body.airborne == 0) {
        if (!carrying()) {
            set_anim(anim::kBackflip);
        } else if (restart_base_anim(anim::kBackflip) != 0) {
            self.height = 0x320;
            world.scripts().raise_event(self.mount, kEventPickedUp, self.self.id);
            self.mount = {};
        }
    }
    if (self.pos.y - self.floor_y < -0xFA && body.death == 0 && body.airborne == 0 && self.anim_id != anim::kBackflip &&
        body.quicksand_depth == 0 && ++body.off_ground_frames >= 5) {
        set_anim(anim::kFall);
        body.airborne = 1;
        body.off_ground_frames = 0;
    }
}

// --- In water --------------------------------------------------------------------------------------------------------

void PlayerController::use_in_water() {
    if (!pressed(kButtonTriangle)) return;
    Vec3i direction{};
    const bool upright = self.anim_id == swim::kSurface || self.anim_id == swim::kSurfaceMove;
    add_forward(direction, upright ? self.rot.x : self.rot.x + 0x400, self.rot.y, self.rot.z, self.depth + 0x64);
    const RayHit hit = links.cast_ray(self.pos, direction, kRayWalls);
    remember_used(hit);
    Surface surface;
    if (hit && links.surface_of(hit, surface) && surface.tag() != 0 &&
        links.find_tagged(surface.tag(), surface.tag_id)) {
        set_anim_now(swim::kUse);
    }
}

void PlayerController::swim_dodge(s32 left_anim, s32 right_anim, s32 speed) {
    if (self.water_y + kDepthForDodge >= self.pos.y) return;
    const auto dodge = [&](u32 button, s32 anim, s32 direction) {
        if (!held_before(button)) {
            links.sound_on_actor(self, kBankEffects, 0x29);
            body.dodge_speed = static_cast<s16>(speed * direction);
        } else {
            body.dodge_speed = static_cast<s16>(0x28 * direction);
        }
        set_anim(anim);
    };
    if (held(kButtonL2)) {
        if (self.anim_id != left_anim) dodge(kButtonL2, left_anim, 1);
    } else if (held(kButtonR2) && self.anim_id != right_anim) {
        dodge(kButtonR2, right_anim, -1);
    }
}

bool PlayerController::climb_out_of_water(s32 reach, s32 pitch, s32 roll) {
    Vec3i from{};
    add_forward(from, pitch, self.rot.y, roll, reach);
    from = {self.pos.x + from.x, self.water_y - 300, self.pos.z + from.z};
    const RayHit hit = links.cast_ray(from, {0, 400, 0}, kRayFloors);
    Surface floor;
    if (!hit || !links.surface_of(hit, floor) || floor.normal.y < 0xB54) return false;
    const LevelInstance* hit_level = world.level(hit.level);
    self.rot.x = 0;
    const s32 height = (floor.vertex_y[0] + floor.vertex_y[1] + floor.vertex_y[2]) / 3;
    self.move_speed = 0x100;
    self.forward_speed = 0x100;
    self.pos.y = height - (hit_level != nullptr ? hit_level->offset.y : 0) + 750;
    self.param_c = 0;
    stop_velocity();
    set_mode(MovementMode::Hanging);
    return true;
}

// Swims upright with the head out of the water.
void PlayerController::control_at_surface() {
    raise(kEventSwimsAtSurface);
    self.bottom_offset = 0;
    self.gravity = 0;
    if (looking()) {
        self.move_speed /= 2;
    } else {
        if (held(kButtonTriangle)) self.anim_status = kAnimPlaying;
        swim_dodge(swim::kSurfaceLeft, swim::kSurfaceRight, 0x64);
        if (held(kButtonUp | kButtonCross) || state.left_stick_y > 0x50) {
            if (((self.contact_flags & kContactSides) != 0 || self.wall_triangle != 0) &&
                climb_out_of_water(self.depth + 0x64, 0, 0)) {
                links.sound_on_actor(self, kBankEffects, 0x28);
                links.voice_climb(self);
                return;
            }
            self.move_speed += 8;
        } else if (held(kButtonDown)) {
            self.move_speed -= 8;
        } else {
            self.move_speed /= 2;
        }
        if (state.left_stick_y != 0) self.move_speed = state.left_stick_y;
        self.move_speed = std::clamp(self.move_speed, -0xBC, 0xBC);
        if ((static_cast<u32>(body.held) & (kButtonCross | kDodgeButtons)) == kButtonCross &&
            (self.anim_id != swim::kSurface || self.anim_status == kAnimPlaying)) {
            self.rot.x = static_cast<s16>(self.rot.x - 0xCC);
            self.move_speed += 0x80;
        } else if (std::abs(static_cast<s32>(self.rot.x)) > 0x2D) {
            self.rot.x = static_cast<s16>(angle_difference(self.rot.x, 0) >= 0 ? self.rot.x - 0x2D : self.rot.x + 0x2D);
        } else {
            self.rot.x = 0;
        }
    }
    self.rot.x &= kAngleMask;
    add_forward(self.vel, 0, self.rot.y, self.rot.z, self.forward_speed);
}

// Under water the body lies along its movement: pitch 0x871 straight up .. 0xFF4 level.
void PlayerController::control_diving() {
    raise(kEventDives);
    if (self.rot.x == 0) self.rot.x = kDiverLevel;
    if (looking()) {
        self.move_speed /= 2;
    } else {
        swim_dodge(swim::kDodgeLeft, swim::kDodgeRight, 0x6E);
        if (held(kButtonDown) && state.left_stick_y >= -kStickRest) {
            if (body.swim_turn_frames != 0) --body.swim_turn_frames;
        } else {
            body.swim_turn_frames = 3;
        }
        if (((body.swim_turn_frames != 0 && held(kButtonDown)) || state.left_stick_y < -kStickRest) &&
            pressed(kButtonCross) && self.anim_id != swim::kTurnRound) {
            set_anim(swim::kTurnRound);
        }
        const auto tilt = [&](s32 pitch) { self.rot.x = static_cast<s16>(pitch); };
        if (self.anim_id != swim::kTurnRound) {
            if (held(kButtonUp)) {
                tilt(std::max(self.rot.x - 0x38, kDiverUp));
            } else if (held(kButtonDown)) {
                tilt(std::min(self.rot.x + 0x22, kDiverLevel));
            }
        }
        const bool brakes = held(kButtonR1);
        if (held(kButtonCross)) {
            self.move_speed = brakes ? self.move_speed * 0x7E9 / 4096 : self.move_speed + 8;
            body.walking = 0;
        } else {
            self.move_speed = self.move_speed * (brakes ? 0x7E9 : 0xFD2) / 4096;
            body.walking = 1;
            // Near the surface he rises by himself.
            if (self.pos.y < self.water_y + 800 && self.rot.x > 0xAAA) tilt(self.rot.x + 11);
        }
        const s32 pitch = self.rot.x - state.left_stick_y * 0x30 / 128;
        tilt(state.left_stick_y > 0 ? std::max(static_cast<s32>(static_cast<s16>(pitch)), kDiverUp)
                                    : std::min(static_cast<s32>(static_cast<s16>(pitch)), kDiverLevel));
    }
    self.gravity = 0;
    self.rot.x &= kAngleMask;
    add_forward(self.vel, (self.rot.x + 0x400) & kAngleMask, self.rot.y, self.rot.z, self.forward_speed);
}

void PlayerController::control_swimming() {
    self.drag = {0xA00, 0xA00, 0xA00};
    self.rot.z = 0;
    body.fall_start_y = self.pos.y;
    if (!looking()) {
        use_in_water();
        steer_slowly();
    }
    self.bottom_offset = static_cast<s16>(self.height / 2);
    if (self.anim_id == swim::kSurfaceMove || self.anim_id == swim::kSurface || self.anim_id == swim::kSurfaceLeft ||
        self.anim_id == swim::kSurfaceRight) {
        control_at_surface();
    } else {
        control_diving();
    }
}

void PlayerController::steer_slowly() {
    if (const s32 turn = state.left_stick_x / 3; turn != 0) body.wanted_yaw = (body.wanted_yaw + turn) & kAngleMask;
    if (looking()) return;
    if (held(kButtonLeft)) body.wanted_yaw = (body.wanted_yaw - 0x28) & kAngleMask;
    if (held(kButtonRight)) body.wanted_yaw = (body.wanted_yaw + 0x28) & kAngleMask;
}

// --- Hanging on a ledge ----------------------------------------------------------------------------------------------

void PlayerController::control_hanging() {
    self.drag = {0x200, 0x1000, 0x200};
    self.rot.x = 0;
    self.rot.z = 0;
    self.bottom_offset = 0;
    self.vertical_root_motion = 1;
    if (looking()) return;
    const u32 buttons = static_cast<u32>(body.held);
    if (state.left_stick_y > 0x64 || (buttons & (kDirectionButtons & ~kButtonDown)) == kButtonUp ||
        pressed(kButtonCross)) {
        links.voice_climb(self);
        set_anim(anim::kClimbUp);
        self.forward_speed = 0;
        self.move_speed = 0;
        self.param_c = 0;
        stop_velocity();
    }
    if (self.anim_id == anim::kHang && self.anim_status == kAnimPlaying) {
        if ((state.left_stick_x < 0 || held(kButtonLeft | kButtonL2)) && body.lost_ledge_anim != anim::kShuffleLeft) {
            body.lost_ledge_anim = -1;
            set_anim_now(anim::kShuffleLeft);
        }
        if ((state.left_stick_x > 0 || held(kButtonRight | kButtonR2)) && body.lost_ledge_anim != anim::kShuffleRight) {
            body.lost_ledge_anim = -1;
            set_anim_now(anim::kShuffleRight);
        }
    }
    if (state.left_stick_y < -0x64 || (buttons & (kDirectionButtons & ~kButtonUp)) == kButtonDown ||
        (self.floor_y - self.pos.y < 0x64 && self.anim_id != anim::kClimbUp)) {
        set_mode(MovementMode::Ground);
        self.script_short_a = 0;
        set_anim_now(anim::kJump);
        self.move_speed = 0;
        self.param_c = 0;
        stop_velocity();
        add_forward(self.vel, 0, self.rot.y, 0, -200);
    }
}

// --- Jetpack ---------------------------------------------------------------------------------------------------------

void PlayerController::control_flying() {
    const s32 speed = wrap_add(wrap_mul(self.vel.x, self.vel.x), wrap_mul(self.vel.z, self.vel.z));
    self.drag = {0xED8, 0xED8, 0xED8};
    if (body.death == 0) body.respawn_height = self.pos.y;
    if (const s32 turn = state.left_stick_x / 3; turn != 0) body.wanted_yaw = (body.wanted_yaw + turn) & kAngleMask;
    if (looking()) {
        hover();
        return;
    }
    if (held(kButtonLeft)) body.wanted_yaw = (body.wanted_yaw - 0x28) & kAngleMask;
    if (held(kButtonRight)) body.wanted_yaw = (body.wanted_yaw + 0x28) & kAngleMask;

    s32 left_flame = 0;
    s32 right_flame = 0;
    const auto flames = [&](s32 size) {
        if (left_flame + right_flame == 0) left_flame = right_flame = size;
    };
    s32& direction = body.flight_direction;
    if (held(kButtonUp)) {
        direction = std::max(direction - 0x5B, 0x1B0);
        if (speed < 0xE10) add_forward(self.vel, 0, self.rot.y, 0, 8);
        left_flame = right_flame = 7;
    } else if (held(kButtonDown)) {
        direction = std::min(direction + 0x5B, 0xC00);
        if (speed < 0xE10) add_forward(self.vel, 0x800, self.rot.y, 0, 8);
        left_flame = right_flame = 7;
    } else if (held(kButtonR1) || direction < 0x400) {
        direction -= angle_difference(direction, 0x400) / 6;
    } else if (!held(kButtonCross)) {
        direction -= angle_difference(direction, kJetLevel) / 8;
    }
    if (state.left_stick_y != 0) direction = (kJetLevel - state.left_stick_y * 8) & kAngleMask;
    const s32 dodge_drift = dodge_in_flight(left_flame, right_flame);

    s32 pitch = 0;  // of the body
    if (held(kButtonL1 | kButtonR1)) {
        --self.script_short_b;
        if (self.gravity > 0) --self.gravity;
        if (body.dodge_speed == 0 && !held(kButtonCross)) {
            // With a free view he hovers whenever no key is held: there it brakes instead of stopping dead.
            const s32 kept = body.view_active != 0 ? 3 : 0;
            self.vel.x = self.vel.x * kept / 4;
            self.vel.z = self.vel.z * kept / 4;
        }
        if (held(kButtonCross) && speed < 0x1324 && self.vel.y > -0x46) {
            flames(0xF);
            add_forward(self.vel, 0x800, self.rot.y, self.rot.z, held(kButtonDown) ? 0xF : -0xF);
        } else {
            self.vel.y = self.vel.y * 0xE10 / 4096;
            flames(7);
        }
        if (!held(kButtonCross)) pitch = (direction - 0x600) * 2000 / 4096 & kAngleMask;
    } else {
        if (held(kButtonCross)) {
            self.gravity = 0;
            if (direction < 0x400 && self.vel.y > 0) self.vel.y /= 2;
            if (self.vel.y > -0x47 && speed < 0xE10) {
                add_forward(self.vel, (direction + 0x400) & kAngleMask, self.rot.y, self.rot.z, -0x14);
                if (self.vel.y < -0x46) self.vel.y = -0x46;
            }
            flames(10);
        } else {
            self.gravity = static_cast<s16>(11 - dodge_drift);
        }
        pitch = (direction - kJetLevel) * 1000 / 4096 & kAngleMask;
    }
    self.rot.z = 0;
    self.rot.x = static_cast<s16>((self.rot.x - angle_difference(self.rot.x, pitch) / 3) & kAngleMask);
    choose_flight_anim(speed, left_flame, right_flame);

    Actor* pack = jetpack();
    if (pack != nullptr) {
        // The sizes of the two flames.
        if (left_flame > 0) pack->script_short_a = static_cast<s16>(lerp_fixed(pack->script_short_a, left_flame, 2000));
        if (right_flame > 0) {
            pack->script_short_c = static_cast<s16>(lerp_fixed(pack->script_short_c, right_flame, 2000));
        }
    }
    if (pack == nullptr || (self.contact_flags & kContactFloor) != 0) {
        body.respawn_height = kNoRespawnHeight;
        self.script_short_b = 0;
        set_idle_anim();
        set_mode(MovementMode::Ground);
    }
}

// Looking around in the air: stays where he is.
void PlayerController::hover() {
    --self.script_short_b;
    if (self.gravity > 0) --self.gravity;
    self.vel.y = self.vel.y * 0xE10 / 4096;
    if (Actor* pack = jetpack()) {
        pack->script_short_a = static_cast<s16>(lerp_fixed(pack->script_short_a, 5, 2000));
        pack->script_short_c = static_cast<s16>(lerp_fixed(pack->script_short_c, 5, 2000));
    }
}

// Returns what the dodge takes from the gravity.
s32 PlayerController::dodge_in_flight(s32& left_flame, s32& right_flame) {
    s16& speed = body.dodge_speed;
    s16& phase = body.dodge_state;
    if (phase == 0) {
        if (!held(kDodgeButtons)) return 0;
        const s32 direction = held(kButtonL2) ? 1 : -1;
        speed = static_cast<s16>(0x82 * direction);
        phase = static_cast<s16>(0x17 * direction);
        return 11;
    }
    const u32 buttons = static_cast<u32>(body.held) & kDodgeButtons;
    if ((phase == 1 && !held(kButtonL2)) || (phase == -1 && !held(kButtonR2)) || (phase < 0 && buttons == kButtonL2) ||
        (phase > 0 && buttons == kButtonR2)) {
        speed = 0;
        phase = 0;
    }
    if (phase != 0) {
        self.vel.x = 0;
        self.vel.z = 0;
        add_forward(self.vel, 0, (self.rot.y - 0x400) & kAngleMask, self.rot.z, speed);
        if (phase < 0) {
            speed = static_cast<s16>(-0x41 - (-speed - 0x41) * 0xF0A / 4096);
            if (phase < -1) ++phase;
            left_flame = 9;
            right_flame = 6;
        } else {
            speed = static_cast<s16>((speed - 0x41) * 0xF0A / 4096 + 0x41);
            if (phase > 1) --phase;
            left_flame = 6;
            right_flame = 9;
        }
    }
    return 11;
}

void PlayerController::choose_flight_anim(s32 speed, s32& left_flame, s32& right_flame) {
    const bool playing = self.anim_status == kAnimPlaying;
    if (speed <= 0x640 && std::abs(self.vel.y) <= 0x1E) {
        if (playing) set_anim(jet::kHover);
        return;
    }
    const s32 heading = (heading_of(self.vel.x, self.vel.z) - self.rot.y) & kAngleMask;
    if (wrap_mul(self.vel.y, self.vel.y) < speed) {
        if (heading > 0x200 && heading < 0x600) {
            set_anim(jet::kLeft);
        } else if (heading > 0x600 && heading < 0xA00) {
            if (playing) set_anim(jet::kBack);
        } else if (heading > 0xA00 && heading < 0xE00) {
            set_anim(jet::kRight);
        } else if (playing) {
            set_anim(jet::kForward);
        }
    } else if (self.vel.y > 0) {
        if (playing) set_anim(jet::kSink);
        if (left_flame + right_flame == 0) left_flame = right_flame = 3;
    } else if (playing) {
        set_anim(jet::kRise);
    }
}

void PlayerController::read_controls() {
    if (mode() != MovementMode::Jetpack && mode() != MovementMode::UnderWater) {
        add_forward(self.vel, self.rot.x, self.rot.y, self.rot.z, self.forward_speed);
    }
    if (state.controls_locked != 0) return;
    if (mode() != MovementMode::Hanging) use_and_hit();
    self.gravity = 0;
    self.vertical_root_motion = 0;
    switch (mode()) {
        case MovementMode::Ground:
        case MovementMode::Unknown1:
        case MovementMode::Wading:
            control_ground();
            break;
        case MovementMode::UnderWater:
            control_swimming();
            break;
        case MovementMode::Hanging:
            control_hanging();
            break;
        case MovementMode::Jetpack:
            control_flying();
            break;
    }
}

}  // namespace blasto
