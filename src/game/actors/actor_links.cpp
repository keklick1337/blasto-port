#include "game/actors/actor_links.h"

#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/sound/sound_system.h"
#include "game/weapons/weapons.h"

namespace blasto {
namespace {

// Everything is looked up when it is asked for: the parts register after the actors.
class GameActorLinks final : public ActorLinks {
public:
    explicit GameActorLinks(World& world) : world_(world) {}

    void play_sound(Actor& actor, s32 sound) override {
        SoundSystem& sounds = world_.system<SoundSystem>();
        sounds.play_on_actor(&actor, sounds.enemy_bank(), sound);
    }
    void footstep(Actor& actor, s32 step) override {
        SoundSystem& sounds = world_.system<SoundSystem>();
        sounds.play_footstep(&actor, sounds.main_bank(), step);
    }
    void shoot(Actor& shooter, s32 kind, const Vec3s& muzzle) override {
        world_.system<Weapons>().spawn_shot(shooter, kind, shooter.shot_parameter, &muzzle);
    }
    s32 water_height(s32 x, s32 z) override { return levels(world_).water_height(x, z); }
    Floor floor_below(const Actor& actor) override {
        const TriangleRef floor = collision(world_).contact_triangle(actor, CollisionSystem::Contact::FloorBelow);
        return floor ? Floor{floor.triangle->surface(), floor.triangle->normal.y} : Floor{0, 0x1000};
    }
    bool waypoint(const Actor& actor, s32 number, Waypoint& out) override {
        const fmt::Waypoint* point = levels(world_).waypoint(actor.level, number);
        if (point != nullptr) out = {point->position, point->yaw};
        return point != nullptr;
    }
    bool mark(const Actor& actor, s32 number, Vec3i& out) override {
        const LevelData* data = levels(world_).data(actor.level ? actor.level : world_.first_level());
        if (data == nullptr || number < 0 || static_cast<std::size_t>(number) >= data->marks.size()) return false;
        out = data->marks[static_cast<std::size_t>(number)];
        return true;
    }
    s32 placement_range(const Actor& actor) override {
        const PlacementState* placement = levels(world_).placement(actor);
        return placement != nullptr ? placement->parameter(fmt::placement_parameter::kActivationRadius) : 0;
    }
    bool placement_is_object(const Actor& actor) override {
        const PlacementState* placement = levels(world_).placement(actor);
        return placement != nullptr && placement->is_level_object != 0;
    }
    void placement_gone(Actor& actor) override {
        PlacementState* placement = levels(world_).placement(actor);
        if (placement != nullptr && placement->respawn_time == 0) placement->respawn_time = kNeverRespawns;
    }
    void placement_respawns(Actor& actor, s32 ticks) override {
        levels(world_).set_respawn_time(actor, ticks < 0 ? kNeverRespawns : world_.game().game_time + ticks);
    }
    s32 body_yaw(int slot) override { return world_.system<PlayerSystem>().body(slot).aim_yaw; }
    bool player_in_air(int slot) override { return world_.system<PlayerSystem>().body(slot).in_air != 0; }

private:
    World& world_;
};

}  // namespace

std::unique_ptr<ActorLinks> make_actor_links(World& world) { return std::make_unique<GameActorLinks>(world); }

}  // namespace blasto
