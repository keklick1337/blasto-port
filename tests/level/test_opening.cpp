// The first moments of a level are not shown (view/world/opening.h).
#include "disc_world.h"

#include "view/world/opening.h"

using namespace blasto;
using view::world_shows;

namespace {

s32 level_number(std::string_view name) {
    s32 number = 0;
    while (level_name(number) != name) ++number;
    return number;
}

}  // namespace

SH_TEST(first_picture_when_the_time_of_a_level_begins) {
    const DataSource source = test::disc_source();
    const s32 babes = level_number("BABES");
    for (const char* name : {"SPORT1", "CITY1", "DESERT1", "FORT5", "SPORT2", "BABES"}) {
        World world(source);
        levels(world).begin_level(level_number(name));
        SH_CHECK(!world_shows(world.game()));
        for (int tick = 1; tick <= 30; ++tick) {
            world.tick({});
            SH_CHECK(world_shows(world.game()) == (tick >= 22));
            // The time stands still among the babes.
            if (world.game().level_id != babes) SH_CHECK(world_shows(world.game()) == (world.game().game_time > 0));
        }
    }
}

SH_TEST(first_picture_of_the_next_level_waits_too) {
    World world(test::disc_source());
    levels(world).begin_level(level_number("SPORT1"));
    for (int tick = 0; tick < 60; ++tick) world.tick({});
    const s32 next = level_number("CITY1");
    world.game().next_level = next;
    for (int tick = 0; tick < 200 && world.game().level_id != next; ++tick) world.tick({});
    SH_CHECK(world.game().level_id == next);
    int hidden = 0;
    for (; hidden < 100 && !world_shows(world.game()); ++hidden) world.tick({});
    SH_CHECK(hidden == 22);
}

SH_TEST(first_picture_of_a_loaded_state_comes_at_once) {
    const DataSource source = test::disc_source();
    World world(source);
    levels(world).begin_level(level_number("SPORT1"));
    for (int tick = 0; tick < 100; ++tick) world.tick({});
    World loaded(source);
    SH_CHECK(loaded.load_state(world.save_state()));
    SH_CHECK(world_shows(loaded.game()));
    SH_CHECK(view::opening_alpha(loaded.game(), 0.25f) == 0.25f);
}

SH_TEST(first_picture_does_not_come_out_of_the_dark_one) {
    GameState game;
    game.frame = view::kFirstPicture;
    SH_CHECK(view::opening_alpha(game, 0.25f) == 1.f);
    ++game.frame;
    SH_CHECK(view::opening_alpha(game, 0.25f) == 0.25f);
}
