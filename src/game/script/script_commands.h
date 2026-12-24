#pragma once

#include "game/state/types.h"

namespace blasto {

class World;

// The commands that belong to the interpreter itself (pathkern.c of the original): scripts, triggers, messages, shared
// values, arrays, groups, random numbers.
void register_script_commands(World& world);

// The level number a shared value is kept under: neighbouring levels are one place for them.  // [800626B0]
s16 shared_level_id(s32 level_id);

}  // namespace blasto
