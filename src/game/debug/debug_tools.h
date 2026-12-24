// What a developer may do to a running world besides playing it: put something in front of the player, take enemies
// away, move him, look which scripts run where. The debug menu (src/app/screens/debug_menu.h), the console and tests
// use it; the game itself never does. All of it is plain functions without state of their own: a world on which none
// was called is the same as without this file, bit by bit.
//
// Those that change the world start scripts and make sounds, so they belong inside a tick, in a function of
// Phase::Status (src/app/game/debug_aids.h): World::events() is emptied when a tick begins.
#pragma once

#include "formats/blasto/nmc.h"
#include "game/world.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::debug {

// --- Things ----------------------------------------------------------------------------------------------------------

enum class ThingKind : u8 { Enemy, Babe, Pickup, Trap };

// A model with the script that makes it live, as some level has it: with the parameters it stands there with.
struct Thing {
    Name8 model{}, script{};
    ThingKind kind = ThingKind::Enemy;
    s32 level_id = 0;
    std::array<s32, fmt::kPlacementParameters> parameters{};
};

// Everything the placements of all levels know that can stand anywhere: no doors, platforms and triggers, which are
// parts of their level. Sorted by kind and name; each pair of model and script once, with the parameters of the present
// level when it is there. Reads the placement files of all levels when it is called for the first time.
std::vector<Thing> known_things(World& world);

// Makes it in front of the player on the floor there, `distance` away or as far as the way is free. Without a
// placement: it does not come back and counts for nothing. Null when there is no such model or nobody plays.
Actor* make_thing(World& world, int slot, const Thing& thing, s32 distance);

// --- Actors ----------------------------------------------------------------------------------------------------------

bool is_enemy(const Actor& actor);  // and alive; also the machines: saucers, turrets, hover boards
std::string_view model_name(const World& world, const Actor& actor);  // "" without a model
s32 distance(const World& world, int slot, const Actor& actor);       // to the player, in units

// All that are neither a part of another actor nor a player nor his camera, the nearest first.
std::vector<EntityRef> actors_by_distance(const World& world, int slot);
// The living enemies within `radius` of the player; 0 = all there are.
std::vector<EntityRef> enemies_near(const World& world, int slot, s32 radius);

// As a shot of the player does that is strong enough: its scripts let it die.
void kill(World& world, int slot, Actor& actor);
// Without a trace and for good: it leaves no wreck and its placement does not bring it back.
void remove(World& world, Actor& actor);

// --- The player ------------------------------------------------------------------------------------------------------

void refill(World& world, int slot);  // health, ammunition, air
// Sets him somewhere without hurting him by the fall.
void place_player(World& world, int slot, const Vec3i& pos);
// To the start of the level or the last checkpoint, whichever he reached last.
void to_checkpoint(World& world, int slot);
bool has_jetpack(const World& world, int slot);
void give_jetpack(World& world, int slot);
void take_jetpack(World& world, int slot);
void drop_weapon(World& world, int slot);  // the special one

// --- Levels ----------------------------------------------------------------------------------------------------------

struct LevelStart {
    s32 level_id = 0;
    std::string name;  // of its files
    int starts = 1;    // number of start points that are used, the first ones
};
// The levels one can begin in: all with things of their own, but the gallery. Most passages between them have none.
std::vector<LevelStart> playable_levels(World& world);

// A flag of the level that some placement of it names, and what stands there with it.
struct LevelFlag {
    s32 number = 0;
    std::string things;  // "SDOR1A, TRIGOBJ"
};
std::vector<LevelFlag> level_flags(const World& world);  // of the level that is played
bool flag_is_set(const World& world, s32 number);
void set_flag(World& world, s32 number, bool on);

// --- Scripts ---------------------------------------------------------------------------------------------------------

struct RunningScript {
    std::string name;    // as other scripts find it, else that of its file
    std::string script;  // whose code runs
    std::string file;
    std::string part;  // of that script: "hit" of `function part.hit`; "" = the function given to script()
    s32 address = 0;   // where it goes on (ScriptInstance::pc)
    std::string code() const { return part.empty() ? script : script + "." + part; }
    s32 wait_frames = 0;  // before that
    bool paused = false;
    int depth = 0;  // child of the one before it
};
std::vector<RunningScript> scripts_of(const World& world, EntityRef owner);
// Of all objects together.
s32 running_scripts(const World& world);

}  // namespace blasto::debug
