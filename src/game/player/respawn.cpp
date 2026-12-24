#include "game/player/player_controller.h"

namespace blasto {
namespace {

constexpr s32 kSafePositions = 16;
constexpr s32 kReasonAfterDeath = 0x4E;
constexpr s32 kAnimSetJetpack = 2;
constexpr s32 kAnimSetSwim = 3;

}  // namespace

void PlayerController::store_safe_position() {
    SafePosition& entry = state.safe_positions[state.safe_position_index];
    entry.pos = self.pos;
    entry.valid = 1;
    state.safe_position_index = (state.safe_position_index + 1) & (kSafePositions - 1);
}

// Only places where the player lands on flat, harmless ground of the level count.
void PlayerController::record_safe_position() {
    Surface ground;
    const bool on_level = contact(ContactSlot::Ground, ground);
    if (body.death != 0) return;
    s32 kind = 0;
    if (mode() != MovementMode::UnderWater) {
        if (self.vel.y <= 0 || !on_level || self.ground_actor || body.ground_normal.y < 0x801 ||
            (self.contact_flags & kContactAnyWall) != 0) {
            return;
        }
        kind = ground.kind();
    }
    if (kind == kSurfaceDeadly6 || kind == kSurfaceDeadly4 || kind == kSurfaceFire || kind == kSurfaceNone5 ||
        kind == kSurfaceSlippery) {
        return;
    }
    store_safe_position();
}

bool PlayerController::restore_safe_position(Vec3i& out) {
    for (s32 i = 0; i < kSafePositions; ++i) {
        const SafePosition& entry = state.safe_positions[(state.safe_position_index + i) & (kSafePositions - 1)];
        if (entry.valid == 0) continue;
        out = entry.pos;
        self.vel = {};
        self.forward_speed = 0;
        self.move_speed = 0;
        self.contact_flags &= ~kContactAnyWall;
        return true;
    }
    out = game.start_pos;
    return false;
}

void PlayerController::clear_safe_positions() {
    state.safe_position_index = 0;
    for (SafePosition& entry : state.safe_positions) entry = {};
}

void PlayerController::reset_safe_positions() {
    clear_safe_positions();
    store_safe_position();
}

void PlayerController::respawn(s32 reason) {
    if (game.level_ending == 0) game.next_level = game.level_id;
    body.hazard_voice_timer = 0;
    links.begin_loading();
    Actor* pack = jetpack();
    Vec3i safe{};
    if (!self.mount && pack != nullptr && body.respawn_height != kNoRespawnHeight) {
        if (pack->script_short_b < 0x5DC) pack->script_short_b = 0x5DC;
        self.pos.y = self.prev_pos.y = body.respawn_height;
    } else if (restore_safe_position(safe) && (reason & kReasonAfterDeath) != 0 && mode() != MovementMode::UnderWater) {
        self.prev_pos = self.pos = safe;
    }
    // In FORT1 the flight begins again at the start.
    if (pack != nullptr) {
        for (const LevelInstance* level = world.level(world.first_level()); level != nullptr;
             level = world.level(level->next)) {
            if (level->state != static_cast<s32>(LevelLoadState::Active) || level->level_id != 17) continue;
            pack->script_short_b = 0x2EE;
            self.pos = game.start_pos;
            break;
        }
    }
    body.fall_start_y = self.pos.y;
    self.hidden = 0;
    self.bone_scale = {};
    self.scaled_bone = 0;
    body.gravity_start_frame = game.frame + 30;
    self.gravity = 0;
    self.move_speed = 0;
    self.forward_speed = 0;
    body.quicksand_depth = 0;
    body.death = 0;
    self.vel = {0, 1, 0};
    reset_camera_offsets(world, slot);
    reset_camera_speeds(world, slot);
    state.controls_locked = 0;
    links.reset_weapons(self);
    if (self.anim_set_is_scripted == 1) {
        s32 set = carrying() ? 1 : 0;
        if (mode() == MovementMode::UnderWater) set = kAnimSetSwim;
        if (mode() == MovementMode::Jetpack) set = kAnimSetJetpack;
        links.anim_bank_select(self, set, 0);
        links.anim_bank_use(self, set, 0);
    }
    set_anim_now(anim::kIdle);
    body.previous_movement_mode = -1;
}

}  // namespace blasto
