// Nothing of a player's code may be tied to the first slot: a second one plays in the same world.
#include "disc_world.h"
#include "game/player/player_system.h"

#include <cstdlib>
#include <memory>

namespace {

using namespace blasto;

struct Pair {
    std::unique_ptr<World> world;
    Actor& body(int slot) { return *world->actor(world->player(slot).actor); }
};

Pair two_players() {
    Pair pair{std::make_unique<World>(test::disc_source())};
    World& world = *pair.world;
    levels(world).begin_level(1);  // SPORT2
    world.system<PlayerSystem>().create_player(1);
    Actor& second = *world.actor(world.player(1).actor);
    second.pos = second.prev_pos = pair.body(0).pos;
    second.pos.x += 400;
    second.prev_pos.x += 400;
    second.health = 6000;
    world.player(1).lives = 5;
    return pair;
}

TickInput input(s32 tick, u32 first, u32 second) {
    TickInput in;
    if (tick > 200) in.players = {PlayerInput{.buttons = first}, PlayerInput{.buttons = second}};
    return in;
}

s32 moved(const Vec3i& a, const Vec3i& b) { return std::abs(a.x - b.x) + std::abs(a.z - b.z); }

}  // namespace

SH_TEST(second_player_walks_alone) {
    Pair pair = two_players();
    for (s32 tick = 0; tick < 200; ++tick) pair.world->tick({});
    const Vec3i first = pair.body(0).pos, second = pair.body(1).pos;
    for (s32 tick = 201; tick < 215; ++tick) pair.world->tick(input(tick, 0, kButtonUp));
    SH_CHECK(moved(pair.body(0).pos, first) < 100);
    SH_CHECK(moved(pair.body(1).pos, second) > 300);
    SH_CHECK(pair.world->player(0).camera != pair.world->player(1).camera);
    SH_CHECK(moved(pair.world->player(1).camera_pos, pair.world->player(0).camera_pos) > 0);
}

SH_TEST(two_players_play_the_same_twice) {
    Pair one = two_players(), other = two_players();
    for (s32 tick = 0; tick < 900; ++tick) {
        const u32 held = tick / 40 % 3 == 0 ? kButtonUp | kButtonCross : kButtonUp | kButtonRight | kButtonSquare;
        one.world->tick(input(tick, held, kButtonUp));
        other.world->tick(input(tick, held, kButtonUp));
    }
    for (int slot = 0; slot < 2; ++slot) {
        SH_CHECK(one.body(slot).pos == other.body(slot).pos);
        SH_CHECK(one.body(slot).health == other.body(slot).health);
    }
    SH_CHECK(one.world->random().state() == other.world->random().state());
}
