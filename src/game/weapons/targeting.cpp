// Who a shot flies at.

#include "game/math/angles.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/vectors.h"
#include "game/weapons/weapons.h"

namespace blasto {

using namespace weapons;

namespace {

constexpr s32 kTargetRange = 0x27BC86AA;  // squared

bool can_be_hit(const Actor& actor, s32 mask) {
    return (actor.collision_kind & mask) != 0 && actor.health > 0 && actor.being_removed == 0;
}

s32 flat_length_squared(const Vec3i& v) { return wrap_add(wrap_mul(v.x, v.x), wrap_mul(v.z, v.z)); }

}  // namespace

s32 Weapons::head_shot_height(const Actor& actor, s32 code, s32 damage) {
    if (shot_weapon(code) != kWeaponPistol || shot_charge(code) == 0 || damage < actor.health) return 0;
    return links_->weak_spot(actor, shot_level(code)).height;
}

Actor* Weapons::find_aim_target(const Vec3i& from, Vec3i& velocity, s32 code, s32 widen) {
    const WeaponDefinition& weapon = kWeapons[static_cast<std::size_t>(shot_weapon(code))];
    const bool at_player = (weapon.flags & kWeaponOfEnemy) != 0;
    Actor* best = nullptr;
    s32 best_distance = kTargetRange;
    for (Actor* a = world_.actor(world_.game().root_actors); a != nullptr; a = world_.actor(a->next_sibling)) {
        if (!can_be_hit(*a, at_player ? kKindPlayer : kShootable)) continue;
        Vec3i to = vector_difference(a->pos, from);
        const s32 distance = vector_length_squared(to);
        if (distance >= best_distance) continue;
        const s32 head = at_player ? 0 : head_shot_height(*a, code, weapon.damage);
        if (head != 0) {
            to.y -= head;
        } else if (a->bottom_offset == 0) {
            to.y -= three_quarters(a->height);
        }
        // Less than 45 degrees down, and inside the cone round the direction in the plane.
        Vec3i flat{to.x, 0, to.z};
        if (to.y >= vector_set_length(flat, weapon.speed)) continue;
        if (wrap_sub(distance_squared_flat(flat, velocity), widen) >= wrap_mul(flat_length_squared(flat), 81) >> 12) {
            continue;
        }
        vector_set_length(to, weapon.speed);
        best_distance = distance;
        velocity = to;
        best = a;
    }
    return best;
}

Actor* Weapons::find_nearest_target(const Vec3i& from, Vec3i& direction, s32 length, s32 mask, Search mode, int slot) {
    vector_set_length(direction, length);
    Actor* best = nullptr;
    s32 best_distance = kTargetRange;
    for (Actor* a = world_.actor(world_.game().root_actors); a != nullptr; a = world_.actor(a->next_sibling)) {
        if (!can_be_hit(*a, mask)) continue;
        if (mode == Search::ConeNotLocked && is_locked(slot, a->self)) continue;
        Vec3i to = vector_difference(a->pos, from);
        const s32 distance = vector_length_squared(to);
        if (distance >= best_distance) continue;
        to.y = 0;
        if (vector_set_length(to, length) == 0) continue;
        if (mode == Search::Anywhere || distance_squared_flat(to, direction) < flat_length_squared(to) >> 1) {
            best_distance = distance;
            best = a;
        }
    }
    return best;
}

bool Weapons::find_target_again(Actor& shot) {
    const WeaponDefinition& weapon = kWeapons[static_cast<std::size_t>(shot_weapon(shot.shot_code) % kWeaponCount)];
    const s32 mask = (weapon.flags & kWeaponOfEnemy) != 0 ? kKindPlayer : kKindEnemy;
    const Actor* target =
        find_nearest_target(shot.pos, shot.vel, weapon.speed, mask, Search::Anywhere, slot_of_shot(shot));
    shot.object_a = target != nullptr ? target->self : EntityRef{};
    return target != nullptr;
}

Actor* Weapons::find_nuke_shot(EntityRef of) {
    Actor* found = nullptr;
    for (Actor* a = world_.actor(world_.game().all_actors); a != nullptr; a = world_.actor(a->next_actor)) {
        const s32 weapon = shot_weapon(a->shot_code);
        if (links_->model_name(*a) != "NUKE2" || (weapon != kWeaponHeatSeeker && weapon != kShotHeatSeekerPart) ||
            a->object_b || a->object_c || (a->flags & kFlagDying) != 0) {
            continue;
        }
        found = a;
        if (a->object_a == of) break;
    }
    return found;
}

int Weapons::slot_of_shot(const Actor& shot) const {
    const int slot = shot.shooter ? world_.player_slot_of(shot.shooter) : -1;
    return slot >= 0 ? slot : world_.nearest_player(shot.pos);
}

}  // namespace blasto
