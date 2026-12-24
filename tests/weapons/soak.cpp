// bl_weapons_soak <gamedata> [ticks] [players]
//
// Shoots its way through every level with every weapon, without the original: looks for crashes (with sanitizers), and
// whether a world stored in the middle of a fight goes on exactly as the one that was not. By hand: needs imported
// data.
#include "engine/log/sh_log.h"
#include "folder.h"
#include "game/level/geometry.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

using namespace blasto;

namespace {

class Fingers {  // of one player: walks, turns, jumps and shoots at random
public:
    explicit Fingers(unsigned seed) : random_(seed) {}
    u32 next() {
        static constexpr u32 kWays[] = {
            0, kButtonUp, kButtonUp, kButtonUp | kButtonRight, kButtonUp | kButtonLeft, kButtonRight, kButtonDown};
        static constexpr u32 kTriggers[] = {0, kButtonSquare, kButtonCircle, kButtonCircle, kButtonL1 | kButtonSquare};
        if (way_left_-- <= 0) way_ = kWays[pick(0, 6)], way_left_ = pick(5, 40);
        if (trigger_left_-- <= 0) trigger_ = kTriggers[pick(0, 4)], trigger_left_ = pick(1, 25);
        return way_ | trigger_ | (pick(0, 30) == 0 ? kButtonCross : 0u);
    }

private:
    int pick(int low, int high) { return std::uniform_int_distribution<int>(low, high)(random_); }
    std::mt19937 random_;
    u32 way_ = 0, trigger_ = 0;
    int way_left_ = 0, trigger_left_ = 0;
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::fputs("bl_weapons_soak <gamedata> [ticks] [players]\n", stderr), 2;
    const int ticks = argc > 2 ? std::atoi(argv[2]) : 1200;
    const int players = argc > 3 ? std::atoi(argv[3]) : 1;
    ShLog_Init();
    ShLog_SetTerminalStream(stderr);
    int failures = 0;
    for (s32 level = 0; level < 50; ++level) {
        if (level_name(level).empty()) continue;
        auto world = std::make_unique<World>(test::folder(argv[1]));
        levels(*world).begin_level(level);
        if (levels(*world).finished() != 0) continue;
        std::vector<Fingers> fingers;
        for (int slot = 0; slot < players; ++slot) fingers.emplace_back(static_cast<unsigned>(level * 10 + slot));
        for (int slot = 1; slot < players; ++slot) world->system<PlayerSystem>().create_player(slot);
        std::unique_ptr<World> copy;
        std::size_t most_shots = 0, shots = 0, kills = 0;
        world->scripts().on_event = [&kills](EntityRef, s32 event, std::span<const s32>) { kills += event == 2; };
        bool same = true;
        for (int tick = 1; tick < ticks && levels(*world).finished() == 0; ++tick) {
            TickInput input;
            for (int slot = 0; slot < players; ++slot) {
                input.players[static_cast<std::size_t>(slot)].buttons = fingers[static_cast<std::size_t>(slot)].next();
            }
            if (tick % 100 == 0) {
                for (int slot = 0; slot < players; ++slot) {
                    const s32 weapon = kWeaponRapid + (tick / 100 + slot) % 7;
                    world->system<Weapons>().give(slot, weapon, 0, 2);
                    if (copy) copy->system<Weapons>().give(slot, weapon, 0, 2);
                }
            }
            world->tick(input);
            if (copy) copy->tick(input);
            if (same && copy && copy->hash() != world->hash()) {
                same = false;
                ++failures;
                std::printf("%s: the restored world differs from tick %d\n", std::string(level_name(level)).c_str(),
                            tick);
            }
            if (tick == ticks / 2) {
                copy = std::make_unique<World>(test::folder(argv[1]));
                if (!copy->load_state(world->save_state())) {
                    ++failures;
                    std::printf("%s: cannot be restored\n", std::string(level_name(level)).c_str());
                    copy.reset();
                }
            }
            shots = 0;
            for (Actor* a = world->actor(world->game().all_actors); a != nullptr; a = world->actor(a->next_actor)) {
                shots += (a->flags & 0x1000) != 0;
            }
            most_shots = std::max(most_shots, shots);
        }
        std::printf("%-9s most shots at once %3zu, at the end %3zu, killed %zu%s\n",
                    std::string(level_name(level)).c_str(), most_shots, shots, kills, same ? "" : "  DIFFERS");
        std::fflush(stdout);
    }
    std::printf("%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
