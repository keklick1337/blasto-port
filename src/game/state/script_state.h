#pragma once

#include "game/state/types.h"

#include <vector>

// State of the script interpreter (docs/ARCHITECTURE.md, section 5; docs/SCRIPTING.md). The records live in pools of
// the ScriptSystem and refer to each other by number: 1 = first slot of the pool, 0 = none. Offsets are those of the
// records of BLASTO.EXE (pathkern.c).
namespace blasto {

// An entry of the value stack: arguments and local variables. `ref` is the variable an argument was read from: storing
// into the argument changes that variable, while reading the argument keeps giving `value`.
struct StackValue {
    s32 value = 0;
    // Kind of the variable `object`/`slot` name.
    enum class RefKind : s32 { None = 0, Field = 1, Stack = 2 } kind = RefKind::None;
    s32 object = 0;  // Field: EntityRef of the owner; Stack: number of the ScriptInstance
    s32 slot = 0;    // Field: index in fields(); Stack: index from the bottom of its value stack
};

// ScriptInstance::flags.
constexpr s32 kScriptStop = 1;      // removed after this pass
constexpr s32 kScriptSignalled = 2; // the last signal was not consumed (signal_script, signal_parent)
constexpr s32 kScriptWaiting = 4;   // wait_frames counts down

struct ScriptInstance {
    s32 in_use = 0;
    s32 next = 0;             // 00 list of all scripts in running order: new ones run last
    s32 prev = 0;             // 04
    s32 next_sibling = 0;     // 08 scripts of the owner, or children of the same parent; newest first
    s32 prev_sibling = 0;     // 0C
    s32 parent = 0;           // 10
    s32 first_child = 0;      // 14
    s32 first_trigger = 0;    // 18 triggers that end with this script
    std::vector<s32> calls;   // 1C operands of expressions, saved subjects, return addresses
    std::vector<StackValue> values;  // 20 arguments and locals; script variable -1 is the last one
    s32 module = 0;           // 24 loaded module item (ScriptLibrary) the code belongs to
    s32 entry = 0;            // 28 entry of the item: the script's name
    s32 pc = 0;               // 2C word index; from 0x100000 on: code of the COMMON item of the same module
    s16 wait_frames = 0;      // 30
    u16 pause_count = 0;      // 32 not 0 = the script does not run
    EntityRef owner{};        // 34 object it belongs to: `self` in Lua
    Name8 name{};             // 38 found by this name: stop_script, signal_script, pause_script
    s32 result = 0;           // 40 the accumulator
    EntityRef subject{};      // 44 object of the running `with` block, null = owner
    s32 flags = 0;            // 48
    s32 player = -1;          // port: slot of the player who set the script off, -1 = take the nearest one
};

// Trigger::flags.
constexpr s32 kTriggerKeep = 1;     // stays after it was raised
constexpr s32 kTriggerDisabled = 2; // set by pause_all with argument 1: starts only when pause_count is 0

// "When this event is raised on the object, start this script."
struct Trigger {
    s32 in_use = 0;
    s32 next = 0;             // 00 triggers of the owner, newest first
    s32 prev = 0;             // 04
    s32 next_global = 0;      // 08 list of the triggers with event numbers above 0xFFFF
    s32 prev_global = 0;      // 0C
    s32 next_of_script = 0;   // 10
    s32 prev_of_script = 0;   // 14
    s32 script = 0;           // 28 script it ends with, 0 = lives until it is raised or removed
    s32 module = 0;           // 3C code to run
    s32 entry = 0;            // 40
    s32 pc = 0;               // 44 offset from the entry, or an address of the COMMON item (>= 0x100000)
    u16 pause_count = 0;      // 4A
    EntityRef owner{};        // 4C
    s32 event = 0;            // 64
    s32 flags = 0;            // 68
};

// A message to an object: kept until a script of the object receives it (receive_message), oldest first.
struct Message {
    s32 in_use = 0;
    s32 next = 0;             // 00 messages of the receiver, newest first
    s32 prev = 0;             // 04
    EntityRef sender{};       // 08
    s32 type = 0;             // 0C
    s32 count = 0;            //    number of arguments
    s32 args[8]{};            // 10
};

// A named number shared by scripts and saved with the game: doors opened, switches used (D_801F6148).
struct SharedValue {
    Name8 name{};
    s16 number = 0;           // 08
    s16 level_id = 0;         // 0A level it belongs to, neighbouring levels are merged
    s32 value = 0;            // 0C
};

// An array of numbers of the scripts (create_array).
struct ScriptArray {
    s32 id = 0;
    std::vector<s32> values;
};

}  // namespace blasto
