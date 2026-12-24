// Every level of the disc in a world.
#include "disc_world.h"

#include "game/script/script_system.h"

#include <chrono>
#include <cstdio>

using namespace blasto;

namespace {

int count_actors(const World& world) {
    int count = 0;
    for (const Actor* actor = world.actor(world.game().all_actors); actor; actor = world.actor(actor->next_actor))
        ++count;
    return count;
}

}  // namespace

SH_TEST(level_every_level_loads_and_runs) {
    const DataSource source = test::disc_source();
    for (s32 id = 0; id < 50; ++id) {
        if (level_name(id).empty() || id == 30 || id == 31) continue;  // TEST1 and TEST2 are not on the disc
        World world(source);
        levels(world).begin_level(id);
        const LevelInstance* level = world.level(world.first_level());
        SH_CHECK(level != nullptr);
        if (level == nullptr) continue;
        const Actor* player = world.actor(world.player(0).actor);
        for (int tick = 0; tick < 300; ++tick) world.tick({});
        player = world.actor(world.player(0).actor);
        SH_CHECK(player != nullptr);
        std::printf("%-9s player %6d %6d %6d  actors %3d  placements %3zu  hash %016llx\n",
                    std::string(level_name(id)).c_str(), player->pos.x, player->pos.y, player->pos.z,
                    count_actors(world), levels(world).data(world.first_level())->placements.size(),
                    static_cast<unsigned long long>(world.hash()));
        std::fflush(stdout);
    }
}
