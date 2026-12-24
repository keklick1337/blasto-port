#pragma once

#include "game/state/types.h"

namespace blasto {

// A loaded part of a level (one BLF + NMC file). At most two are loaded: the one the player is in and its neighbour. Scripts
// of kind LEVEL run on it.
struct LevelInstance {
    EntityRef self{};                 // port handle of this record
    s32 first_script = 0;             // 000 first ScriptInstance that runs on it, newest first; 0 = none
    s32 first_trigger = 0;            // 004 first Trigger, newest first; 0 = none
    s32 first_message = 0;            // 00C first Message, newest first; 0 = none
    EntityRef next{};                 // 014 list of the loaded levels
    EntityRef prev{};                 // 018 prev
    s32 stream_cursor = 0;            // 048 next placement checked by the spawner
    Vec3i offset{};                   // 068 world = level local - offset
    s32 level_id = 0;                 // 078 number of the level, 0..49; its name is in the level table
    s32 serial = 0;                   // 07C unique number of this load
    s32 load_frame = 0;               // 080 GameState.frame when it was created
    s32 state = 0;                    // 084 0 loading, 1 active, 2 unloading
    s32 visible = 0;                  // 088 drawn when not 0
    s32 unload_frame = 0;             // 08C -1 = none; the memory is freed 10 frames later
    s32 script_int_a = 0;             // 090 free variable of the level scripts
    // 094 running count of living enemies over one pass; -1 = the all-killed event was raised, -2 at start
    s32 enemy_scan = 0;
    s32 enemy_count = 0;              // 098 placements of kind 1
    s32 view_distance = 0;            // 0A0 3500 by default
    EntityRef object_a{};             // 0E4 object slot of the level scripts
    s32 background_red = 0;           // 10C background red
    s32 background_green = 0;         // 110 background green
    s32 background_blue = 0;          // 114 background blue
    s32 sky_id = 0;                   // 118 index into D_800BFB2C
    Vec3i start_pos{};                // 11C player start
    s32 has_start = 0;                // 12C 1 = main level with start and colours, 0 = connecting part
    // port level flags (doors opened, enemies killed ...), kept while the player is elsewhere; scripts:
    // set_level_flag
    u8 flags[512]{};
    s16 shared_values[128]{};         // port numbers for the scripts of the level: LevelPlacement::values, set_level_value
};

enum class LevelLoadState : s32 { Loading = 0, Active = 1, Unloading = 2 };

// Polygons of a level or of a model that carry the same tag: switches, lights, water jets, conveyor belts. Scripts of
// kind TAGGED run on it.
struct TaggedObject {
    EntityRef self{};                 // port handle of this record
    s32 first_script = 0;             // 000 first ScriptInstance that runs on it, newest first; 0 = none
    s32 first_trigger = 0;            // 004 first Trigger, newest first; 0 = none
    s32 first_message = 0;            // 00C first Message, newest first; 0 = none
    EntityRef next{};                 // 014 list of all tagged objects
    EntityRef prev{};                 // 018 prev
    EntityRef next_of_owner{};        // 01C list of the actor (Actor.tagged_objects) or of the level cell
    EntityRef prev_of_owner{};        // 020 prev of owner
    EntityRef actor{};                // 024 owner when the polygons belong to an actor's model, else null
    // 028 number of the name in the level or model, from 1; the script is [name, TAGGED]
    s32 tag = 0;
    s32 id = 0;                       // 02C objects with the same tag and another id are separate
    s32 polygon_count = 0;            // 030 polygon count
    s32 script_int_a = 0;             // 034 free variable
    s32 script_int_b = 0;             // 038 free variable
    s32 script_int_c = 0;             // 03C free variable
    s32 script_int_d = 0;             // 040 free variable
    s32 active = 0;                   // 044 1; 0 = asleep, woken by event 2
    s32 billboards = 0;               // 048 billboard numbers freed with the object
    s32 billboards_2 = 0;             // 04C ? freed with the object
    Vec3i pos{};                      // 050 position of its first vertex
    EntityRef level{};                // 060 level
    s32 cell = 0;                     // 068 level cell that created it: x | z<<16, -1 for actor models
    EntityRef object_a{};             // 078 actor slot of the scripts: who touched or shot it
    Vec3i vector_a{};                 // 080 vector of the scripts
    Vec3i vector_b{};                 // 090
    Vec3i vector_c{};                 // 0A0
    Vec3i vector_d{};                 // 0B0
};

}  // namespace blasto
