#include "game/player/player_controller.h"

#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kRayWalls = 3;
constexpr s32 kAnimSetsWithoutVariants = 5;  // their first animation is loaded with them

constexpr s32 kCollideBody = 0x2A7;
constexpr s32 kCollideReaching = 0x2AF;  // also looks for a ledge
constexpr s32 kCollideHanging = 0xAF;
constexpr s32 kCollideClimbing = 0xA5;  // without floors
constexpr s32 kLedgeLostFrames = 5;
constexpr s32 kFallTooFastForLedge = 5000;
constexpr s32 kNever = 0x989298;
constexpr s32 kActorSlips = 0x100;  // Actor::flags: nobody can hold on to it

}  // namespace

PlayerController::PlayerController(World& w, int player_slot)
    : world(w),
      game(w.game()),
      system(w.system<PlayerSystem>()),
      links(system.links()),
      slot(player_slot),
      state(w.player(player_slot)),
      body(system.body(player_slot)),
      self(*w.actor(state.actor)),
      camera(*w.actor(state.camera)) {}

s32 PlayerController::restart_base_anim(s32 anim) {
    links.anim_bank_select(self, 0, 0);
    const s32 result = links.anim_bank_use(self, 0, 0);
    if (result == 1) links.anim_restart(self, anim);
    return result;
}

s32 PlayerController::start_anim_set(s32 set, s32 anim, s32 fallback) {
    const s32 variant = set < kAnimSetsWithoutVariants ? 0 : anim;
    links.anim_bank_select(self, set, variant);
    const s32 result = links.anim_bank_use(self, set, variant);
    switch (result) {
        case 1:
            links.anim_restart(self, anim);
            break;
        case -1:
        case -2:
            restart_base_anim(fallback);
            break;
        case 0:  // still loading: waits where he is
            set_idle_anim();
            self.pos = self.prev_pos;
            break;
        default:
            break;
    }
    return result;
}

void PlayerController::set_state_flag(s32 before, s32 flag, s32 event) {
    if ((before & flag) == 0) raise(event);
    self.sense_results |= flag;
}

s32 PlayerController::contact_kind(ContactSlot which) {
    Surface surface;
    return contact(which, surface) ? surface.kind() : -1;
}

bool PlayerController::used_surface(Surface& out) {
    if (body.used_triangle == 0) return false;
    return links.surface_of({body.used_triangle, body.used_level, body.used_cell_x, body.used_cell_z}, out);
}

void PlayerController::add_forward(Vec3i& target, s32 pitch, s32 yaw, s32 roll, s32 length) {
    add_rotated_forward(target, {static_cast<s16>(pitch), static_cast<s16>(yaw), static_cast<s16>(roll)}, length);
}

// The normal of what the player touches, turned with the actor it belongs to; the last one stays without a contact.
void PlayerController::remember_normal(Vec3i& normal, ContactSlot which, EntityRef owner) {
    Surface surface;
    if (!contact(which, surface)) return;
    const Actor* actor = world.actor(owner);
    normal = actor != nullptr ? apply_rotation(rot_matrix_yxz(actor->rot), surface.normal)
                              : Vec3i{surface.normal.x, surface.normal.y, surface.normal.z};
}

void PlayerController::init() {
    const s16 health = self.health;
    links.apply_character_defaults(self);
    if (health != 0) self.health = health;
    body.respawn_height = kNoRespawnHeight;
    self.gravity = 0;
    self.collision_kind = 1;
    self.sense_flags |= 0x80;
    state.camera_jitter_filter = 2;
    body.gravity_start_frame = game.frame + 20;
    self.update_kind = static_cast<s32>(ActorUpdate::PlayerRunning);
    update();
    links.attach_shadow(self);
    self.floor_found = 0;
}

// --- Hanging and reaching for ledges ---------------------------------------------------------------------------------

bool PlayerController::reaches_for_ledge() const {
    if (body.airborne != 0 && !carrying() && self.vel.y > 0 && std::abs(self.pos.y - self.floor_y) > 100) return true;
    return mode() == MovementMode::Hanging && self.anim_id != anim::kClimbUp && body.death == 0;
}

// A wall at his side ends the way along the ledge.
bool PlayerController::wall_beside() {
    s32 side = 0;
    if (self.anim_id == anim::kShuffleLeft) side = -0x400;
    if (self.anim_id == anim::kShuffleRight) side = 0x400;
    if (side == 0) return false;
    Vec3i direction{self.vel.x, 0, self.vel.z};
    add_forward(direction, 0, (self.rot.y + side) & kAngleMask, 0, 0x78);
    return static_cast<bool>(
        links.cast_ray({self.pos.x, self.pos.y - self.height + 150, self.pos.z}, direction, kRayWalls));
}

void PlayerController::turn_to_ledge() {
    if (self.wall_triangle == 0) return;
    if (self.anim_id == anim::kHang) {
        if (body.ledge_turn_frames > 0) --body.ledge_turn_frames;
    } else {
        body.ledge_turn_frames = 5;
    }
    Surface wall;
    if (body.ledge_turn_frames <= 0 || !contact(ContactSlot::Wall, wall)) return;
    // The original turns with the ledge's actor, not with the wall's.
    const Actor* owner = world.actor(self.ledge_actor);
    const s32 yaw = ((owner != nullptr ? owner->rot.y : 0) + surface_yaw(wall) + 0x800) & kAngleMask;
    body.wanted_yaw =
        (body.wanted_yaw - angle_difference(body.wanted_yaw & kAngleMask, yaw) * 1500 / 4096) & kAngleMask;
}

void PlayerController::move_with_ledge() {
    const s32 wall_before = self.wall_triangle;
    const s32 ledge_before = self.ledge_triangle;
    if (mode() == MovementMode::Hanging) {
        self.pos.x += self.vel.x;
        self.pos.z += self.vel.z;
        self.vel.x = 0;
        self.vel.z = 0;
        if (self.ground_triangle == 0 && self.ledge_triangle != 0) add_forward(self.vel, 0, self.rot.y, 0, 0x14);
    }
    self.collision_mask = kCollideBody;
    if (!carrying() && body.death == 0 && self.water_y > self.pos.y) {
        const s32 fallen = self.pos.y - body.fall_start_y;
        if (fallen < (game.level_ending != 0 ? kNever : kFallTooFastForLedge)) {
            self.collision_mask = mode() == MovementMode::Hanging ? kCollideHanging : kCollideReaching;
        }
    }
    links.move(self, self.collision_mask, PlayerLinks::Contact::Player);
    remember_normal(body.ledge_normal, ContactSlot::Ledge, self.ledge_actor);

    if (body.lost_ledge_frames >= kLedgeLostFrames && self.ledge_triangle == 0) {
        if (mode() == MovementMode::Hanging) {
            set_mode(MovementMode::Ground);
            set_anim(anim::kJump);
            add_forward(self.vel, 0, self.rot.y, 0, -200);
        }
        body.lost_ledge_frames = 0;
        return;
    }
    const bool was_hanging = mode() == MovementMode::Hanging;
    const s32 wall = self.wall_triangle != 0 ? contact_kind(ContactSlot::Wall) : 0;
    const s32 ledge = self.ledge_triangle != 0 ? contact_kind(ContactSlot::Ledge) : kSurfaceSlippery;
    const Actor* owner = world.actor(self.ledge_actor);
    const bool slips = owner != nullptr && (owner->flags & kActorSlips) != 0;
    const bool blocked = wall_beside();
    const bool holds = !slips && ledge != kSurfaceSlippery && ledge != kSurfaceFire && wall != kSurfaceSlippery &&
                       ledge != kSurfaceDeadly6 && body.ledge_normal.y > 3000 && !blocked;
    if (holds) {
        set_mode(MovementMode::Hanging);
        self.vel.y = 0;
        self.forward_speed = 0;
        turn_to_ledge();
    }
    if (!was_hanging || holds) {
        body.lost_ledge_frames = 0;
        return;
    }
    if (!self.ledge_actor) {
        self.pos = self.prev_pos;
        if (++body.lost_ledge_frames >= kLedgeLostFrames) {
            body.lost_ledge_anim = self.anim_id;
            set_anim(anim::kHang);
        }
    }
    self.wall_triangle = wall_before;
    self.ledge_triangle = ledge_before;
}

// Pulling himself up he stays with the moving object he held on to.
void PlayerController::move_climbing() {
    const EntityRef ground = self.ground_actor;
    const EntityRef ledge = self.ledge_actor;
    links.move(self, kCollideClimbing, PlayerLinks::Contact::Player);
    const auto gone = [&](EntityRef ref) {
        const Actor* actor = world.actor(ref);
        return ref && (actor == nullptr || actor->no_object_collision != 0 || actor->being_removed != 0);
    };
    if (gone(ground) || gone(ledge)) return;
    self.ground_actor = ground;
    self.ledge_actor = ledge;
}

void PlayerController::update_body_size() {
    const Vec3s size = links.body_size(self);
    const bool hits = (self.anim_id == anim::kHit && mode() == MovementMode::Ground) ||
                      (self.anim_id == swim::kHit && mode() == MovementMode::UnderWater);
    if (hits) {
        self.width = static_cast<s16>(size.x + 0x384);
        self.height = static_cast<s16>(size.y + 0x12C);
    } else {
        self.damage = 0;
        self.width = size.x;
        self.height = size.y;
    }
    if (mode() == MovementMode::UnderWater) {
        if (self.anim_id == swim::kSurface || self.anim_id == swim::kSurfaceLeft ||
            self.anim_id == swim::kSurfaceRight) {
            self.height = static_cast<s16>(size.y - 200);
            self.depth = 600;
        } else {
            self.depth = 1400;
        }
    } else if (mode() == MovementMode::Jetpack) {
        self.depth = static_cast<s16>(lerp_fixed(self.depth, size.z + 200, 1000));
    } else if ((self.contact_flags & kContactFloor) == 0 || body.airborne != 0 ||
               (mode() == MovementMode::Ground && self.anim_id == anim::kWalkBack) || mode() == MovementMode::Hanging) {
        self.depth = 280;
    } else {
        self.depth = static_cast<s16>(lerp_fixed(self.depth, size.z, 1000));
    }
}

void PlayerController::update() {
    const s32 floor_before = self.floor_triangle;
    body.quicksand_depth = 0;
    body.hazard = 0;
    if (reaches_for_ledge()) {
        move_with_ledge();
    } else {
        if (self.anim_id == anim::kClimbUp) {
            move_climbing();
        } else {
            links.move(self, kCollideBody, PlayerLinks::Contact::Player);
        }
        remember_normal(body.ledge_normal, ContactSlot::Ledge, self.ledge_actor);
    }
    remember_normal(body.ground_normal, ContactSlot::Ground, self.ground_actor);
    remember_normal(body.floor_normal, ContactSlot::Floor, self.ground_actor);
    links.store_ground_normal(slot, body.ground_normal);
    // Just come back to life he cannot walk into the lava again.
    if (state.invulnerable == 2 && self.floor_triangle != 0) {
        const s32 kind = contact_kind(ContactSlot::Floor);
        if (kind == kSurfaceDeadly6 || kind == kSurfaceDeadly4) {
            self.floor_triangle = floor_before;
            self.pos.x = self.prev_pos.x;
            self.pos.z = self.prev_pos.z;
        }
    }
    update_body_size();
    update_environment();
    update_state();
    if (links.is_loading()) self.pos = self.prev_pos;
    links.update_weapon_effects(self);
    links.apply_floor_force(self);
}

}  // namespace blasto
