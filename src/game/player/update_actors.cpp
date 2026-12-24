#include "game/actors/actors.h"
#include "game/camera/camera.h"
#include "game/level/collision.h"
#include "game/math/angles.h"
#include "game/player/player_controller.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <limits>

namespace blasto {
namespace {

constexpr s32 kMovesFreely = 0x120C;  // collision_kind: shots and effects, they pass through actors
constexpr s32 kPrevPosInvalid = 2;    // of Actor::new_flags
constexpr s32 kHomeNotSet = 1234567890;

ActorUpdate update_of(const Actor& actor) { return static_cast<ActorUpdate>(actor.update_kind); }

bool touch(World& world, Actor& mover, Actor& other, bool asking) {
    auto& weapons = world.system<Weapons>();
    if (asking) return weapons.actor_blocks(mover, other);
    weapons.actor_touched(mover, other);
    return false;
}

void run_update(World& world, Actor& actor) {
    switch (update_of(actor)) {
        case ActorUpdate::None:
            break;
        case ActorUpdate::Generic:
        case ActorUpdate::GenericRunning:
            update_generic_actor(world, actor);
            break;
        case ActorUpdate::Player:
        case ActorUpdate::PlayerRunning: {
            const int slot = world.player_slot_of(actor.self);
            if (slot < 0) break;
            PlayerController player(world, slot);
            if (update_of(actor) == ActorUpdate::Player) {
                player.init();
            } else {
                player.update();
            }
            break;
        }
        case ActorUpdate::Camera:
        case ActorUpdate::CameraRunning:
            for (int slot = 0; slot < kMaxPlayers; ++slot) {
                if (world.player(slot).camera != actor.self || world.actor(world.player(slot).actor) == nullptr)
                    continue;
                if (update_of(actor) == ActorUpdate::Camera) {
                    init_camera(world, slot);
                } else {
                    update_camera(world, slot);
                }
                break;
            }
            break;
    }
}

// To the body or the camera of the nearest player. A distance along all three axes can be above kFarAway.
s32 nearest_squared(const World& world, const Vec3i& pos, EntityRef PlayerState::*what) {
    s32 nearest = std::numeric_limits<s32>::max();
    for (const PlayerState& player : world.players()) {
        const Actor* actor = player.connected != 0 ? world.actor(player.*what) : nullptr;
        if (actor != nullptr) nearest = std::min(nearest, distance_squared(pos, actor->pos));
    }
    return nearest == std::numeric_limits<s32>::max() ? kFarAway : nearest;
}

}  // namespace

s32 player_distance_squared(const World& world, const Actor& actor) {
    Vec3i pos = actor.pos;
    for (const Actor* a = world.actor(actor.parent); a != nullptr; a = world.actor(a->parent)) {
        pos = {pos.x + a->pos.x, pos.y + a->pos.y, pos.z + a->pos.z};
    }
    return nearest_squared(world, pos, &PlayerState::actor);
}

void update_actors(World& world) {
    CollisionSystem& collisions = collision(world);
    const auto each = [&](auto&& f) {
        // An actor made meanwhile is put before the first one and is not reached; the next one is asked for after the
        // call, as in the original.
        for (Actor* actor = world.actor(world.game().all_actors); actor != nullptr;) {
            const EntityRef self = actor->self;
            const EntityRef next_before = actor->next_actor;
            f(*actor);
            actor = world.actor(self);
            actor = world.actor(actor != nullptr ? actor->next_actor : next_before);
        }
    };
    each([&](Actor& actor) {
        if ((actor.collision_kind & kMovesFreely) != 0 && update_of(actor) != ActorUpdate::GenericRunning &&
            actor.collision_mask != 0 && actor.being_removed == 0) {
            collisions.move(actor, actor.collision_mask);
        }
    });
    each([&](Actor& actor) {
        if (update_of(actor) == ActorUpdate::GenericRunning && actor.being_removed == 0) {
            collisions.move(actor, actor.collision_mask, touch);
        }
    });
    each([&](Actor& actor) {
        if ((actor.new_flags & kPrevPosInvalid) != 0) {
            actor.prev_pos = actor.pos;
            actor.new_flags = static_cast<s16>(actor.new_flags & ~kPrevPosInvalid);
        } else if (actor.home_pos.y == kHomeNotSet) {
            actor.home_pos = actor.pos;
        }
        if (actor.being_removed != 0) {
            world.advance_removal(actor);
            return;
        }
        actor.player_distance_squared = player_distance_squared(world, actor);
        actor.prev_camera_distance_squared = actor.camera_distance_squared;
        actor.camera_distance_squared = nearest_squared(world, actor.pos, &PlayerState::camera);
        collisions.set_updating_actor(actor);
        run_update(world, actor);
    });
}

}  // namespace blasto
