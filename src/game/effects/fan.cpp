#include "game/actors/actors.h"
#include "game/actors/skeleton.h"
#include "game/effects/effects.h"
#include "game/player/player_links.h"
#include "game/player/player_system.h"
#include "game/script/script_events.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"

#include <cstdlib>

// The fans of the levels: they blow actors away on one side and pull them into the blades on the other.
namespace blasto {

namespace {

constexpr s32 kMovedKinds = 0x4803;  // Actor::collision_kind: players, enemies ...
constexpr s32 kLoopOfFan = 0x840;    // LoopSound::id
constexpr s32 kDeathByBlades = 0xF;  // animation
constexpr s32 kHeadBone = 0x12;

// How strong the wind is `distance` from the fan.
s32 wind(s32 distance, s32 force) {
    return wrap_mul(wrap_mul(40 - (wrap_mul(std::abs(distance), 0x1040) >> 18), force), 12) >> 12;
}

void kill(World& world, Actor& actor, EntityRef fan) {
    const int slot = world.player_slot_of(actor.self);
    ScriptSystem& scripts = world.scripts();
    if (slot < 0) {
        scripts.raise_event(actor.self, script_event::hit, fan.id);
        actor.health = 0;
        scripts.raise_event(actor.self, script_event::killed, fan.id);
        return;
    }
    PlayerSystem& players = world.system<PlayerSystem>();
    if (players.body(slot).death != 0 || world.player(slot).invulnerable != 0) return;
    actor.health = 0;
    players.links().anim_set(actor, kDeathByBlades);
    kill_player(world, slot, 0, kDeathByBlades);
    actor.move_speed = 0;
    actor.vel = {};
    actor.script_short_a = 0;
    world.system<Effects>().burst_bone(actor, kHeadBone);
}

// side 1: from the fan to `end` it pulls, -1: it blows.  // [80095D6C]
void move_actors(World& world, const Actor& fan, s32 force, s32 side, const Vec3i& end) {
    if (fan.script_int_a < 0xA3) return;
    EntityRef next = world.game().all_actors;
    while (Actor* actor = world.actor(next)) {
        next = actor->next_actor;
        if (actor->parent || (actor->collision_kind & kMovedKinds) == 0 || actor->health <= 0) continue;
        if (std::abs(actor->pos.y - fan.pos.y) >= (fan.height >> 2) * 3) continue;
        const bool along_x = std::abs(end.x) > std::abs(end.z);
        const s32 across = along_x ? fan.pos.z - actor->pos.z : fan.pos.x - actor->pos.x;
        if (std::abs(across) >= 3000) continue;
        const s32 from = along_x ? fan.pos.x : fan.pos.z;
        const s32 to = along_x ? end.x : end.z;
        const s32 at = along_x ? actor->pos.x : actor->pos.z;
        s32& speed = along_x ? actor->vel.x : actor->vel.z;
        const bool ahead = from < to;
        if (ahead ? (at <= from || at >= to) : (at <= to || at >= from)) continue;
        const s32 change = side * wind(at - from, force);
        speed += ahead ? -change : change;
        if (side == 1 && std::abs(at - from) < 300) kill(world, *actor, fan.self);
    }
}

}  // namespace

// [80095C94]
void Effects::burst_bone(Actor& actor, s32 bone) {
    SoundSystem& sounds = world_.system<SoundSystem>();
    sounds.stop_centred_speech();
    sounds.play(static_cast<u32>(id4("bl01")), 0x27);
    actor.scaled_bone = bone;
    actor.bone_scale = {};
    create_emitter(EmitterType::RedSmoke, actor_point_to_world(world_, actor, {}, true, bone), 0x10);
}

// [800961DC]
void Effects::update_fan(Actor& fan) {
    const s32 strength = fan.script_int_a;
    if (LoopSound* sound = world_.system<SoundSystem>().find_loop(fan.self, kLoopOfFan)) {
        const s32 volume = (strength * 1200) >> 12;
        sound->volume_percent = volume >= 21 ? 0 : volume * 5 - 100;
        sound->note_offset = ((strength * 360) >> 12) - 30;
    }
    move_actors(world_, fan, strength, 1, fan.vector_a);
    move_actors(world_, fan, strength, -1, fan.vector_b);
}

void register_fan(World& world) {
    world.scripts().commands().bind("update_fan",
                                    [&world](Call&, Actor& actor) { world.system<Effects>().update_fan(actor); });
}

}  // namespace blasto
