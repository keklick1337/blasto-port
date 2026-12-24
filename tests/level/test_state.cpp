// A stored world goes on like the one it was stored from.
#include "disc_world.h"

#include <cstdio>
#include <string>

using namespace blasto;

namespace {

// Runs, turns, jumps and shoots, the same way in every world.
TickInput input_at(int tick) {
    TickInput input;
    PlayerInput& player = input.players[0];
    if (tick % 200 < 150) player.buttons |= kButtonUp;
    if (tick % 90 < 12) player.buttons |= kButtonRight;
    if (tick % 130 > 120) player.buttons |= kButtonLeft;
    if (tick % 70 < 4) player.buttons |= kButtonCross;
    if (tick % 45 < 10) player.buttons |= kButtonSquare;
    return input;
}

}  // namespace

SH_TEST(level_state_goes_on_after_loading) {
    const DataSource source = test::disc_source();
    for (s32 id = 0; id < 50; ++id) {
        if (level_name(id).empty() || id == 30 || id == 31) continue;  // TEST1 and TEST2 are not on the disc
        const std::string name(level_name(id));
        World first(source);
        levels(first).begin_level(id);
        for (int tick = 0; tick < 700; ++tick) {
            if (tick % 233 == 40) {
                const std::vector<u8> stored = first.save_state();
                World second(source);
                SH_CHECK(second.load_state(stored));
                SH_CHECK(second.hash() == first.hash());
                SH_CHECK(second.save_state() == stored);
                World again(source);
                SH_CHECK(again.load_state(stored));
                int different = -1;
                for (int more = 0; more < 100 && different < 0; ++more) {
                    second.tick(input_at(tick + more));
                    again.tick(input_at(tick + more));
                    if (second.hash() != again.hash()) different = more;
                }
                if (different >= 0) {
                    std::printf("%s: two copies of tick %d part after %d\n", name.c_str(), tick, different);
                }
                SH_CHECK(different < 0);
                // The first world goes the same way.
                World third(source);
                SH_CHECK(third.load_state(stored));
                for (int more = 0; more < 100; ++more, ++tick) {
                    first.tick(input_at(tick));
                    third.tick(input_at(tick));
                    if (first.hash() == third.hash()) continue;
                    std::printf("%s: stored at %d, different after tick %d\n", name.c_str(), tick - more, tick);
                    SH_CHECK(false);
                    break;
                }
            }
            first.tick(input_at(tick));
        }
    }
}
