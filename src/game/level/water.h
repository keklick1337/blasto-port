#pragma once

#include "game/world.h"

namespace blasto {

constexpr s32 kNoWaterHeight = 0xFFFFFF;

// Height of the water surface in the cell at x, z, kNoWaterHeight when it has none.  // [8006F2F4]
s32 water_height(World& world, s32 x, s32 z);

}  // namespace blasto
