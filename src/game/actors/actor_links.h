#pragma once

#include "game/world.h"

#include <memory>

namespace blasto {

// Everything the actors ask of other parts of the game, in one place. The standard one forwards to those parts; the
// comparison with the original gives answers recorded from it instead.
class ActorLinks {
public:
    virtual ~ActorLinks() = default;

    // --- Sound ---
    virtual void play_sound(Actor& actor, s32 sound) = 0;  // of the enemies' bank, at the actor  // [80078204]
    // step: 0x100 left, 0x200 right; low digit: kind of the floor  // [80078260]
    virtual void footstep(Actor& actor, s32 step) = 0;

    // --- Weapons ---
    virtual void shoot(Actor& shooter, s32 kind, const Vec3s& muzzle) = 0;  // [8008E160]

    // --- Level ---
    static constexpr s32 kNoWater = 0xFFFFFF;
    virtual s32 water_height(s32 x, s32 z) = 0;  // [8006F2F4]
    struct Floor {
        s32 surface = 0;   // kind in the low bits of the polygon's flags
        s32 normal_y = 0;  // 4096 = level
    };
    virtual Floor floor_below(const Actor& actor) = 0;  // of Actor::floor_triangle, which is not 0  // [800589CC]
    struct Waypoint {
        Vec3i pos{};
        s32 yaw = 0;
    };
    // Of the actor's level, else of the first one. False: there is no such place.
    virtual bool waypoint(const Actor& actor, s32 number, Waypoint& out) = 0;  // [80055978]
    virtual bool mark(const Actor& actor, s32 number, Vec3i& out) = 0;         // [LevelInstance + 38]
    // The placement an actor comes from; not asked for others.
    virtual s32 placement_range(const Actor& actor) = 0;           // parameter 31, 0 = not given
    virtual bool placement_is_object(const Actor& actor) = 0;      // it is an object of the level
    virtual void placement_gone(Actor& actor) = 0;                 // never again, unless a time is set already
    virtual void placement_respawns(Actor& actor, s32 ticks) = 0;  // below 0: never again

    // --- Player ---
    virtual s32 body_yaw(int slot) = 0;        // direction of the upper body  // [D_800CCD38]
    virtual bool player_in_air(int slot) = 0;  // [D_800CCD14]
};

std::unique_ptr<ActorLinks> make_actor_links(World& world);

}  // namespace blasto
