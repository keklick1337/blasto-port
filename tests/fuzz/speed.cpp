// bl_speed <gamedata> [ticks] [level]
//
// What the simulation of each level costs: the time of loading it, then of its ticks, with a player that runs, turns,
// jumps and shoots. The clock is the processor time of the thread, so that other work of the machine counts little.
#include "engine/log/sh_log.h"
#include "engine/script/script_state.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/weapons/weapons.h"
#include "weapons/folder.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace blasto;

namespace {

double milliseconds() {
#if defined(CLOCK_THREAD_CPUTIME_ID)
    timespec t{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0)
        return static_cast<double>(t.tv_sec) * 1e3 + static_cast<double>(t.tv_nsec) / 1e6;
#endif
    using Milliseconds = std::chrono::duration<double, std::milli>;
    return Milliseconds(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::fputs("bl_speed <gamedata> [ticks] [level]\n", stderr), 2;
    const int ticks = argc > 2 ? std::atoi(argv[2]) : 3000;
    const s32 only = argc > 3 ? std::atoi(argv[3]) : -1;
    ShLog_Init();
    ShLog_SetTerminalStream(stderr);
    const DataSource data = test::folder(argv[1]);
    std::printf("%-10s %9s %9s %9s %9s %7s\n", "level", "load ms", "mean ms", "99% ms", "worst ms", "actors");
    for (s32 level = 0; level < 50; ++level) {
        if (level_name(level).empty() || (only >= 0 && level != only)) continue;
        double begin = milliseconds();
        World world(data);
        world.system<LevelSystem>().begin_level(level);
        while (world.game().frame < 3 && world.system<LevelSystem>().finished() == 0) world.tick({});
        const double load = milliseconds() - begin;
        if (world.system<LevelSystem>().finished() != 0) {
            std::printf("%-10s cannot be loaded\n", std::string(level_name(level)).c_str());
            continue;
        }
        std::mt19937 random(static_cast<unsigned>(level));
        std::vector<double> took;
        double sum = 0;
        std::size_t most = 0;
        TickInput input;
        for (int t = 0; t < ticks && world.game().level_id == level; ++t) {
            if (t % 20 == 0) {
                constexpr u32 kWays[] = {kButtonUp, kButtonUp | kButtonLeft, kButtonUp | kButtonRight, kButtonLeft};
                u32& held = input.players[0].buttons;
                held = kWays[random() % 4];
                if (random() % 3 == 0) held |= kButtonCross;
                if (random() % 2 == 0) held |= kButtonSquare;
            }
            if (t % 100 == 0) world.system<Weapons>().refill(0);
            begin = milliseconds();
            world.tick(input);
            took.push_back(milliseconds() - begin);
            sum += took.back();
            std::size_t actors = 0;
            for (Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor))
                ++actors;
            most = std::max(most, actors);
        }
        if (took.empty()) continue;
        std::sort(took.begin(), took.end());
        std::printf("%-10s %9.1f %9.3f %9.3f %9.3f %7zu\n", std::string(level_name(level)).c_str(), load,
                    sum / static_cast<double>(took.size()), took[took.size() * 99 / 100], took.back(), most);
        std::fflush(stdout);
    }
    return 0;
}
