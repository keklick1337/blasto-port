#pragma once

#include "game/state/types.h"

namespace blasto {

// Actors that act together under a name (join_group). Scripts of kind COMMON run on it.
struct Group {
    EntityRef self{};                 // port handle of this record
    s32 first_script = 0;             // 000 first ScriptInstance that runs on it, newest first; 0 = none
    s32 first_trigger = 0;            // 004 first Trigger, newest first; 0 = none
    s32 first_message = 0;            // 00C first Message, newest first; 0 = none
    EntityRef next{};                 // 014 list of all groups
    EntityRef prev{};                 // 018
    Name8 name{};                     // 01C
    s32 number = 0;                   // 024 groups are found by name and number
    EntityRef first_member{};         // 028 actors linked by next_in_group
    EntityRef object_a{};             // 02C actor slot of the group scripts
    EntityRef object_b{};             // 030 second actor slot
    s32 script_int_a = 0;             // 03C free variable
    s32 script_int_b = 0;             // 040 free variable
    EntityRef object_c{};             // 054 third actor slot
    // 0A0 not 0 = when the last member leaves, event 2 is raised instead of removing the group
    s16 persistent = 0;
};

// What the simulation knows of a loaded model; the picture data belongs to the view.
struct Model {
    EntityRef self{};                 // port handle of this record
    Name8 name{};                     // 01C model name
    s16 use_count = 0;                // 038 actors using it
    s32 bone_count = 0;               // 040 bones of the model, 0 = it has none; read once by the script byeBye
    s32 last_used_time = 0;           // 048 GameState.game_time of the last release
    EntityRef level{};                // port level whose object it is, null = from a file of its own
};

}  // namespace blasto
