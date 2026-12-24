#include "game/level/water.h"

#include "game/level/level_system.h"

namespace blasto {

s32 water_height(World& world, s32 x, s32 z) {
    for (const LevelInstance* level = world.level(world.first_level()); level != nullptr;
         level = world.level(level->next)) {
        const LevelData* data = levels(world).data(level->self);
        if (level->state != static_cast<s32>(LevelLoadState::Active) || data == nullptr) continue;
        const fmt::Level& grid = data->geometry->file;
        const s32 cell_x = (x + level->offset.x - grid.origin.x) / grid.cell_width;
        const s32 cell_z = (z + level->offset.z - grid.origin.z) / grid.cell_depth;
        const LoadedCell* cell = data->cell(cell_x, cell_z);
        if (cell == nullptr) continue;
        // The water polygons come after all others.
        const TriangleLists& lists = data->geometry->cells[static_cast<std::size_t>(data->cell_index(cell_x, cell_z))];
        const auto first = static_cast<std::size_t>(lists.starts[4]);
        if (first < cell->triangles.size()) return cell->triangles[first].vertices[0].y - level->offset.y;
    }
    return kNoWaterHeight;
}

}  // namespace blasto
