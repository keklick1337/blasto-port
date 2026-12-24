// The player, the camera and the buttons against the original's own code: every call it makes in some minutes of play
// with made-up input is done again on a copy of its state. Needs the disc image; levels begin without a snapshot.
#include "framework/sh_test.h"
#include "player_compare.h"

#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <random>

namespace {

using blasto::test::PlayerCompare;
using oracle::u16;
using oracle::u32;

oracle::InputScript made_up_input(u32 seed, u32 ticks) {
    struct Habit {
        u32 button;
        u32 percent;
    };
    // L2 R2 L1 R1, the symbols, R3 L3, the directions: mostly forward and jumping, sometimes everything at once.
    constexpr Habit kHabits[] = {{0x1, 8},     {0x2, 8},     {0x4, 8},    {0x8, 12},  {0x10, 12},
                                 {0x40, 35},   {0x80, 25},   {0x400, 2},  {0x200, 2}, {0x1000, 45},
                                 {0x4000, 12}, {0x8000, 15}, {0x2000, 15}};
    constexpr u32 kLasts[] = {1, 2, 3, 5, 8, 13, 25, 40};
    std::minstd_rand random(seed);
    const auto below = [&](u32 limit) { return static_cast<u32>(random() >> 4) % limit; };
    oracle::InputScript script;
    for (u32 tick = 0; tick < ticks; tick += kLasts[below(std::size(kLasts))]) {
        oracle::PadInput pad;
        for (const Habit& habit : kHabits) {
            if (below(100) < habit.percent) pad.buttons = static_cast<u16>(pad.buttons | habit.button);
        }
        if (below(100) < 35) {
            pad.lx = static_cast<oracle::u8>(below(256));
            pad.ly = static_cast<oracle::u8>(below(3) == 0 ? below(256) : below(128));
        }
        if (below(100) < 6) {
            pad.rx = static_cast<oracle::u8>(below(256));
            pad.ry = static_cast<oracle::u8>(below(256));
        }
        script.set(tick, pad);
    }
    return script;
}

struct Run {
    const char* level;
    u32 seed;
    u32 ticks;
    u32 jetpack_at;  // 0: none
};

void same_as_the_original(const Run& run) {
    oracle::Config config;
    config.draw = false;
    config.analog_pad = true;
    if (const char* given = std::getenv("BLASTO_DISC")) config.disc = given;
    const std::filesystem::path root = BL_PROJECT_DIR;
    for (const auto& path : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (config.disc.empty() && std::filesystem::exists(path)) config.disc = path.string();
    }
    if (config.disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
    oracle::Machine machine(config);
    machine.start_level(oracle::Machine::level_id(run.level));
    machine.set_input_script(made_up_input(run.seed, run.ticks));
    PlayerCompare compare(machine);
    compare.max_reports = 3;
    compare.report = [](const std::string& text) { std::printf("  %s\n", text.c_str()); };
    if (run.jetpack_at != 0) {
        compare.changes.push_back({run.jetpack_at, "", {"0x80062D60", "player", "str:jetpac", "str:OBJ", "0"}});
    }
    machine.run_ticks(run.ticks);
    std::printf("  %s: %d calls, %d different, %zu states\n", run.level, compare.updates, compare.failures,
                compare.anims_seen.size());
    SH_CHECK(compare.updates > static_cast<int>(run.ticks));
    SH_CHECK(compare.anims_seen.size() > 5);
    SH_CHECK(compare.failures == 0);
}

}  // namespace

SH_TEST(player_on_foot) { same_as_the_original({"SPORT2", 1, 1500, 0}); }
SH_TEST(player_among_shots_and_deaths) { same_as_the_original({"CITY1", 2, 2500, 0}); }
SH_TEST(player_under_water) { same_as_the_original({"DESERT1", 3, 2000, 0}); }
SH_TEST(player_in_the_mine_field) { same_as_the_original({"DESRTSWM", 4, 1500, 0}); }
SH_TEST(player_with_the_jetpack) { same_as_the_original({"CITY1", 5, 2000, 60}); }
