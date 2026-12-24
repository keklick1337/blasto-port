// A level made by hand, as tests of other parts do: it exists, but nothing of it was loaded.
#include "disc_world.h"

using namespace blasto;

SH_TEST(level_without_loaded_data_runs) {
    DataSource nothing;
    nothing.read = [](const std::string&) -> std::optional<std::string> { return std::nullopt; };
    nothing.list = [](const std::string&) { return std::vector<std::string>{}; };
    for (const bool two : {false, true}) {
        World world(nothing);
        LevelInstance& level = world.create_level(0);
        level.state = static_cast<s32>(LevelLoadState::Active);
        if (two) world.create_level(7).state = static_cast<s32>(LevelLoadState::Active);
        Actor& body = world.create_actor();
        PlayerState& player = world.player(0);
        player.connected = 1;
        player.actor = body.self;
        player.level = world.first_level();
        world.game().level_streaming_enabled = 1;
        world.game().next_level = -1;
        // Beyond frame 30, from which neighbours are looked for.
        for (int tick = 0; tick < 60; ++tick) world.tick({});
        SH_CHECK(world.game().frame == 60);
        SH_CHECK(world.level(world.first_level()) != nullptr);
    }
}
