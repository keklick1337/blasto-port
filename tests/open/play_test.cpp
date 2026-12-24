// The levels of the disc as another program would leave them: without the numbers that only the game's own writer
// knows. The player must stand where he stands in the exact ones.

#include "framework/disc_data.h"
#include "framework/sh_test.h"
#include "game/level/level_system.h"
#include "game/level/level_table.h"
#include "game/player/player_system.h"
#include "open/support.h"
#include "weapons/folder.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {

using namespace blasto;

DataSource without_exact_numbers(DataSource data) {
    data.read = [read = data.read](const std::string& path) -> std::optional<std::string> {
        auto bytes = read(path);
        if (!bytes || !path.ends_with(".glb")) return bytes;
        const auto stripped = test::without_exact({bytes->begin(), bytes->end()});
        return std::string(stripped.begin(), stripped.end());
    };
    return data;
}

struct Standing {
    bool there = false;
    Vec3i position;
    s32 floor = 0, height = 0, health = 0;
};

Standing after_300_ticks(const DataSource& data, s32 level, s32 start) {
    World world(data);
    world.system<LevelSystem>().begin_level(level, start);
    constexpr int kTicks = 300;
    for (int i = 0; i < kTicks; ++i) world.tick({});
    Standing out;
    const Actor* player = world.actor(world.player(0).actor);
    out.there = player != nullptr && world.game().level_id == level && world.system<LevelSystem>().finished() == 0;
    if (player == nullptr) return out;
    out.position = player->pos;
    out.floor = player->floor_y;
    out.height = player->bottom_offset;
    out.health = player->health;
    return out;
}

SH_TEST(disc_levels_derived_are_playable) {
    const auto root = test::imported_data(BL_WORK_DIR);
    if (root.empty() || !std::filesystem::exists(root / "levels.json")) SH_SKIP("no imported data (BLASTO_DATA)");
    const DataSource data = test::folder(root.parent_path()), bare = without_exact_numbers(data);
    const LevelTable table(data);
    std::size_t runs = 0, on_floor = 0;
    s32 most = 0;
    for (const open::LevelEntry& level : table.levels()) {
        if (!data.read("convert/levels/" + level.name + ".json")) continue;  // a part of another one
        for (s32 start = 0; start < 3; ++start) {
            const Standing a = after_300_ticks(data, level.number, start);
            const Standing b = after_300_ticks(bare, level.number, start);
            const s32 off = std::max({std::abs(a.position.x - b.position.x), std::abs(a.position.y - b.position.y),
                                      std::abs(a.position.z - b.position.z)});
            const s32 above = b.floor - (b.position.y + b.height);
            const bool good =
                a.there == b.there && a.health == b.health && off <= 8 && std::abs(a.floor - b.floor) <= 8;
            if (!good) {
                std::printf("    %s %d: at %d %d %d, floor %d; exact %d %d %d, floor %d\n", level.name.c_str(), start,
                            b.position.x, b.position.y, b.position.z, b.floor, a.position.x, a.position.y, a.position.z,
                            a.floor);
            }
            SH_CHECK(good);
            // Not all: some levels are swum or flown, and most name two starts in the void that nothing uses.
            constexpr s32 kStands = 8;
            ++runs, on_floor += std::abs(above) < kStands, most = std::max(most, off);
        }
    }
    std::printf("    %zu starts, %zu on the floor; at most %d units beside\n", runs, on_floor, most);
    SH_CHECK(runs == 45 && on_floor == 26);
}

}  // namespace
