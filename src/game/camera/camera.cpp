#include "game/camera/camera.h"

#include "game/effects/effects.h"
#include "game/math/fixed.h"
#include "game/player/player_controller.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;

constexpr s32 kEventUnderWater = 0x12;
constexpr s32 kEventAboveWater = 0x1B;
constexpr s32 kSenseUnderWater = 0x80;
constexpr s32 kSenseAboveWater = 0x8000;

s16 angle(s32 value) { return static_cast<s16>(value & kAngleMask); }

class CameraController {
public:
    CameraController(World& w, int slot)
        : world(w),
          system(w.system<PlayerSystem>()),
          links(system.links()),
          slot_(slot),
          state(w.player(slot)),
          body(system.body(slot)),
          self(*w.actor(state.camera)),
          player(*w.actor(state.actor)) {}

    void update();

private:
    void follow_view();  // [80041F44]
    void look_as_the_player_does();
    void follow_view_at_once(CameraView kind);
    void look_as_the_diver_does();
    void update_water();
    void update_focus();
    bool update_mode();  // false: a scripted camera took the eye
    bool follow_scripted();
    void move_eye();
    void keep_wall_position();
    void keep_off_water_surface();
    void shake();

    // The actor the camera looks at: the player, or the one a script gave.
    Actor& target() {
        Actor* actor = world.actor(self.creator);
        return actor != nullptr ? *actor : player;
    }
    void set_wanted_yaw(s32 yaw) { body.camera_wanted_rot.y = body.camera_wanted_arm_rot.y = static_cast<s16>(yaw); }
    void set_wanted_roll(s32 roll) { body.camera_wanted_rot.z = body.camera_wanted_arm_rot.z = static_cast<s16>(roll); }
    void raise(s32 event) { world.scripts().raise_event(self.self, event); }

    World& world;
    PlayerSystem& system;
    PlayerLinks& links;
    int slot_;
    PlayerState& state;
    PlayerBody& body;
    Actor& self;
    Actor& player;
};

void CameraController::follow_view() {
    body.camera_turn_factor = state.camera_turn_speed;
    body.camera_arm_factor = state.camera_tilt_speed;
    body.camera_wanted_arm_rot.x = 0;
    body.camera_wanted_arm_rot.z = 0;
    const s16 base_yaw = state.camera_use_target_yaw != 0 ? target().rot.y : static_cast<s16>(body.wanted_yaw);
    if (player.anim_id != anim::kBackflip) {
        set_wanted_yaw(base_yaw);
        set_wanted_roll(target().rot.z);
        const s32 dx = self.pos.x - body.camera_focus.x;
        const s32 dz = self.pos.z - body.camera_focus.z;
        const s32 distance = csqrt(wrap_add(wrap_mul(dx, dx), wrap_mul(dz, dz)) >> 12);
        const s32 pitch = angle(0x1800 - heading_of(body.camera_focus.y - self.pos.y, distance + 0x4B0));
        body.camera_wanted_rot.x = angle(pitch + state.camera_pitch - 0x92);
        // Pressed against a wall the camera rises.
        const s32 wanted = std::abs(body.camera_wanted_offset.z * 2000 / 4096);
        if (distance < wanted) {
            body.camera_wanted_offset.y =
                lerp_fixed(body.camera_wanted_offset.y, state.camera_height - (wanted - distance), 0x200);
        }
    } else {
        set_wanted_yaw(base_yaw);
        body.camera_wanted_offset.z = -0x5B8;
    }
    set_wanted_yaw(angle(body.camera_wanted_rot.y + state.camera_yaw));
    if (body.view_active != 0) look_as_the_player_does();
}

// The player turns the camera round Blasto himself (src/game/player/modern_controls.cpp).
void CameraController::look_as_the_player_does() {
    set_wanted_yaw(angle(body.view_yaw + state.camera_yaw));
    const s32 level = angle(0x1800 - heading_of(-state.camera_height, std::abs(state.camera_distance) + 0x4B0));
    body.camera_wanted_rot.x = angle(level + state.camera_pitch - 0x92 + body.view_pitch);
    body.camera_wanted_arm_rot.x = angle(std::min(body.view_pitch, kHighestArm));
    follow_view_at_once(CameraView::Walking);
}

void CameraController::look_as_the_diver_does() {
    const bool below = state.camera_pitch == 0x400;  // else he swims at the surface
    set_wanted_yaw(body.view_yaw);
    body.camera_wanted_rot.x = body.camera_wanted_arm_rot.x = angle(body.view_pitch - (below ? 0 : 0x12C));
    follow_view_at_once(CameraView::Swimming);
}

// The eye goes round with the view in the same tick; only what he walks is followed slowly.
void CameraController::follow_view_at_once(CameraView kind) {
    body.camera_view = static_cast<s32>(kind);
    body.camera_view_pitch = body.view_pitch;
    body.camera_turned_yaw = body.view_turned_yaw;
    body.camera_turn_factor = body.camera_arm_factor = 0x1000;
    const Vec3i before = apply_rotation(rot_matrix_yxz(self.rot), state.camera_offset);
    const Vec3i after = apply_rotation(rot_matrix_yxz(body.camera_wanted_arm_rot), state.camera_offset);
    // A wall may hold the eye nearer than the arm is long.
    const s32 arm = std::max(std::abs(before.x) + std::abs(before.y) + std::abs(before.z), 1);
    const Vec3i eye{self.pos.x - body.camera_last_focus.x, self.pos.y - body.camera_last_focus.y,
                    self.pos.z - body.camera_last_focus.z};
    const s32 part = std::min((std::abs(eye.x) + std::abs(eye.y) + std::abs(eye.z)) * 256 / arm, 256);
    state.camera_pos.x += (after.x - before.x) * part / 256;
    state.camera_pos.y += (after.y - before.y) * part / 256;
    state.camera_pos.z += (after.z - before.z) * part / 256;
}

void CameraController::update_water() {
    s32 height = links.water_height(self.pos.x, self.pos.z);
    if (height > kNoWater - 1) {
        height = state.movement_mode == static_cast<s32>(MovementMode::UnderWater) ? -kNoWater : kNoWater;
    }
    self.water_y = height;
    if (self.water_y < self.pos.y) {
        if ((self.sense_results & kSenseUnderWater) == 0) raise(kEventUnderWater);
        self.sense_results = (self.sense_results | kSenseUnderWater) & ~kSenseAboveWater;
    } else {
        if ((self.sense_results & kSenseAboveWater) == 0) raise(kEventAboveWater);
        self.sense_results = (self.sense_results | kSenseAboveWater) & ~kSenseUnderWater;
    }
}

void CameraController::update_focus() {
    if (self.script_short_a == static_cast<s16>(CameraMode::Death)) return;
    const Actor& focus = target();
    if (body.camera_freeze.x > 0) {
        --body.camera_freeze.x;
    } else {
        body.camera_focus.x = focus.pos.x;
        body.camera_focus.z = focus.pos.z;
    }
    if (body.camera_freeze.y > 0) {
        --body.camera_freeze.y;
    } else {
        body.camera_focus.y = focus.pos.y - focus.height;
    }
}

bool CameraController::follow_scripted() {
    Actor* scripted = world.actor(self.object_a);
    if (!self.object_a) {
        self.creator = state.actor;
        self.script_short_a = static_cast<s16>(CameraMode::Follow);
        return false;
    }
    if (scripted == nullptr || scripted->being_removed != 0) {
        if (self.creator != state.actor) release_camera(world, slot_);
        return false;
    }
    const s32 turn = scripted->script_int_a == 0 ? 4096 : 4096 / scripted->script_int_a;
    state.camera_rot = lerp_rotation(state.camera_rot, scripted->rot, turn);
    const s32 step = scripted->script_int_b == 0 ? 4096 : 4096 / scripted->script_int_b;
    state.camera_pos = lerp_position(state.camera_pos, scripted->pos, step, step);
    self.pos = scripted->pos;
    body.camera_wanted_offset.z = state.camera_distance;
    return false;
}

bool CameraController::update_mode() {
    switch (static_cast<CameraMode>(self.script_short_a)) {
        case CameraMode::Right:
            set_wanted_yaw(angle(body.wanted_yaw + 0x400));
            follow_view();
            break;
        case CameraMode::Follow: {
            // Falling fast tilts the view down.
            const s32 pitch = state.camera_pitch;
            if (body.camera_freeze.y == 0 && player.vel.y > 0x32) {
                state.camera_pitch = pitch - (player.vel.y - 0x32) * 0x1B58 / 4096;
            }
            follow_view();
            set_wanted_roll(0);
            state.camera_pitch = pitch;
            break;
        }
        case CameraMode::Left:
            set_wanted_yaw(angle(body.wanted_yaw - 0x155));
            follow_view();
            break;
        case CameraMode::Circle:
            set_wanted_yaw(angle(body.camera_wanted_rot.y + 0x22));
            follow_view();
            break;
        case CameraMode::Locked:
            set_wanted_yaw(angle(body.wanted_yaw + body.camera_locked_view.y));
            set_wanted_roll(angle(body.camera_locked_view.z));
            body.camera_wanted_offset.z = body.camera_locked_distance;
            body.camera_wanted_rot.x = angle(body.camera_locked_view.x);
            body.camera_wanted_arm_rot.x = angle(body.camera_wanted_rot.x + 0x136);
            break;
        case CameraMode::Look:
            if (state.movement_mode != static_cast<s32>(MovementMode::Hanging) && state.right_stick_x == 0 &&
                state.right_stick_y == 0 && self.water_y >= self.pos.y && body.death == 0) {
                if (Effects* effects = world.find_system<Effects>()) {
                    effects->draw_look_frame(slot_, body.camera_wanted_rot.y - body.wanted_yaw, self.rot.x);
                }
            }
            set_wanted_roll(0);
            if (body.view_active != 0) {  // it looks around all the time: nothing moves when he stops for it
                if (state.movement_mode == static_cast<s32>(MovementMode::UnderWater)) {
                    look_as_the_diver_does();
                } else {
                    look_as_the_player_does();
                }
                break;
            }
            body.camera_wanted_offset.y = -1000;
            break;
        case CameraMode::Swim: {
            const Actor& focus = target();
            body.camera_focus.y = focus.pos.y - (focus.height >> 1);
            body.camera_turn_factor = state.camera_turn_speed;
            body.camera_arm_factor = state.camera_tilt_speed;
            set_wanted_yaw(body.wanted_yaw);
            body.camera_wanted_rot.x = body.camera_wanted_arm_rot.x = angle(focus.rot.x + state.camera_pitch);
            set_wanted_roll(focus.rot.z);
            if (body.view_active != 0) look_as_the_diver_does();
            break;
        }
        case CameraMode::CircleTurning: {
            set_wanted_yaw(angle(body.camera_wanted_rot.y + 0x22));
            Actor& focus = target();
            focus.rot.y = static_cast<s16>(self.param_a);
            focus.look_rot.y = 0;
            focus.torso_rot.y = 0;
            follow_view();
            break;
        }
        case CameraMode::Scripted:
            return follow_scripted();
        case CameraMode::Near:
            body.camera_wanted_offset.y = 0x6E;
            body.camera_focus.y -= 0x6E;
            player.rot.x = 0;
            follow_view();
            break;
        case CameraMode::Follow8:
        case CameraMode::Death:
            follow_view();
            break;
    }
    return true;
}

// Remembers which wall the camera touched, so that it does not tremble between two of them while nothing moves.
void CameraController::keep_wall_position() {
    if (state.camera_jitter_filter == 0) return;
    if (body.death != 0) body.camera_wall_before = 0;
    const bool moved = body.camera_last_focus != body.camera_focus || body.camera_last_yaw != body.camera_wanted_rot.y;
    if (body.camera_wall_before != 0 && body.camera_wall == 0 && self.wall_triangle == body.camera_wall_before &&
        !moved) {
        self.pos = self.prev_pos;
    } else {
        body.camera_wall_before = body.camera_wall;
        body.camera_wall = self.wall_triangle;
    }
    body.camera_last_focus = body.camera_focus;
    body.camera_last_yaw = body.camera_wanted_rot.y;
}

// The eye never comes so close to the surface that the picture would cut through it.
void CameraController::keep_off_water_surface() {
    if (self.pos.y > self.water_y + 0x12C || self.pos.y < self.water_y - 1000) return;
    body.camera_follow_factor = 0x800;
    self.pos.y = self.water_y >= self.pos.y ? self.water_y - 0x4E2 : self.water_y + 0x12C;
}

void CameraController::shake() {
    const s32 step = body.camera_shake * body.camera_lift_factor / 4096;
    if ((world.game().frame & 1) != 0) {
        state.camera_pos.y += step;
    } else {
        body.camera_shake /= 2;
        state.camera_pos.y -= step;
    }
}

void CameraController::move_eye() {
    state.camera_offset = lerp_offset(state.camera_offset, body.camera_wanted_offset, body.camera_offset_factor,
                                      body.camera_offset_factor);
    state.camera_rot = lerp_rotation(state.camera_rot, body.camera_wanted_rot, body.camera_turn_factor);
    self.rot = lerp_rotation(self.rot, body.camera_wanted_arm_rot, body.camera_arm_factor);
    self.vel = apply_rotation(rot_matrix_yxz(self.rot), state.camera_offset);
    self.pos = body.camera_focus;
    links.move(self, self.collision_mask, PlayerLinks::Contact::None);
    keep_wall_position();
    keep_off_water_surface();
    state.camera_pos = lerp_position(state.camera_pos, self.pos, body.camera_follow_factor, body.camera_lift_factor);
    state.camera_above_water = self.water_y < self.pos.y ? 0 : 1;
    shake();
}

void CameraController::update() {
    body.camera_view = static_cast<s32>(CameraView::None);
    update_water();
    update_focus();
    body.camera_follow_factor = state.camera_follow_speed;
    body.camera_lift_factor = state.camera_follow_speed / 2;
    body.camera_wanted_offset = {0, state.camera_height, state.camera_distance};
    body.camera_offset_factor = state.camera_offset_speed;
    self.creator = self.script_short_a == static_cast<s16>(CameraMode::Scripted) ? self.object_a : state.actor;
    if (update_mode()) move_eye();
}

}  // namespace

void init_camera(World& world, int slot) {
    PlayerState& state = world.player(slot);
    PlayerBody& body = world.system<PlayerSystem>().body(slot);
    Actor& self = *world.actor(state.camera);
    const Actor& player = *world.actor(state.actor);
    self.script_short_a = static_cast<s16>(CameraMode::Follow);
    self.script_short_b = 0xD;
    self.creator = state.actor;
    self.update_kind = static_cast<s32>(ActorUpdate::CameraRunning);
    body.camera_freeze = {};
    set_camera_defaults(world, slot, 0x50, 0, -1000, -0x64A);
    reset_camera_offsets(world, slot);
    reset_camera_speeds(world, slot);
    state.camera_pos = player.pos;
    self.collision_mask = 0x1080;
    self.radius = 0xC8;
    self.sense_flags |= 0x80;
    self.water_y = player.water_y;
    update_camera(world, slot);
}

void update_camera(World& world, int slot) { CameraController(world, slot).update(); }

void set_camera_offsets(World& world, int slot, s32 pitch, s32 yaw, s32 height, s32 distance) {
    PlayerState& state = world.player(slot);
    state.camera_pitch = pitch;
    state.camera_yaw = yaw;
    state.camera_height = height;
    state.camera_distance = distance;
}

void reset_camera_offsets(World& world, int slot) {
    PlayerState& state = world.player(slot);
    set_camera_offsets(world, slot, state.default_camera_pitch, state.default_camera_yaw, state.default_camera_height,
                       state.default_camera_distance);
    if (Actor* camera = world.actor(state.camera)) camera->script_short_d = 0;
}

void set_camera_defaults(World& world, int slot, s32 pitch, s32 yaw, s32 height, s32 distance) {
    PlayerState& state = world.player(slot);
    const bool unchanged =
        state.camera_pitch == state.default_camera_pitch && state.camera_yaw == state.default_camera_yaw &&
        state.camera_height == state.default_camera_height && state.camera_distance == state.default_camera_distance;
    state.default_camera_pitch = pitch;
    state.default_camera_yaw = yaw;
    state.default_camera_height = height;
    state.default_camera_distance = distance;
    if (unchanged) reset_camera_offsets(world, slot);
}

void set_camera_speeds(World& world, int slot, s32 turn, s32 tilt, s32 follow, s32 offset) {
    PlayerState& state = world.player(slot);
    state.camera_turn_speed = turn;
    state.camera_tilt_speed = tilt;
    state.camera_follow_speed = follow;
    state.camera_offset_speed = offset;
}

void reset_camera_speeds(World& world, int slot) { set_camera_speeds(world, slot, 0x400, 0xC00, 0x400, 0x100); }

void release_camera(World& world, int slot) {
    PlayerState& state = world.player(slot);
    PlayerBody& body = world.system<PlayerSystem>().body(slot);
    Actor* camera = world.actor(state.camera);
    if (camera == nullptr) return;
    camera->creator = state.actor;
    if (const Actor* scripted = world.actor(camera->object_a)) camera->pos = scripted->pos;
    state.camera_pos = camera->pos;
    body.camera_wanted_offset.z = state.camera_distance;
    body.previous_movement_mode = -1;
    camera->object_a = {};
    camera->script_short_a = static_cast<s16>(CameraMode::Follow);
}

}  // namespace blasto
