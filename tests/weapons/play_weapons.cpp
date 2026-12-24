// play_weapons GAMEDATA LEVEL TICKS TRACE INPUT PLAN [TICK:WEAPON ...]: like play_level, but after the ticks named the
// player gets a special weapon, and the trace has his weapons in it. shooting.py does the same with the original.
#include "game/weapons/weapons.h"
#include "runner.h"

#include <cstdio>
#include <cstdlib>
#include <map>

int main(int argc, char** argv) {
    if (argc < 7) {
        std::fputs("play_weapons GAMEDATA LEVEL TICKS TRACE INPUT PLAN [TICK:WEAPON ...]\n", stderr);
        return 2;
    }
    lockstep::Run run;
    run.gamedata = argv[1];
    run.level = argv[2];
    run.ticks = std::atoi(argv[3]);
    run.input = argv[5];
    run.plan = argv[6];
    std::map<int, int> gifts;
    for (int i = 7; i < argc; ++i) {
        int tick = 0, weapon = 0;
        if (std::sscanf(argv[i], "%d:%d", &tick, &weapon) == 2) gifts[tick] = weapon;
    }
    std::FILE* out = std::fopen(argv[4], "wb");
    if (out == nullptr) return 2;
    const std::string error = lockstep::play(run, [&](blasto::World& world, int tick, const std::string& line) {
        blasto::Weapons& weapons = world.system<blasto::Weapons>();
        const blasto::PlayerWeapons& w = weapons.player(0);
        std::fprintf(out, "{\"weapons\": [%d, %d, %d, %d, %d], %s\n", w.special_weapon, w.pistol_level, w.ammo,
                     w.pistol_charge, w.special_charge, line.c_str() + 1);
        if (const auto gift = gifts.find(tick); gift != gifts.end()) weapons.give(0, gift->second, 0, 2);
        return true;
    });
    std::fclose(out);
    if (!error.empty()) std::fprintf(stderr, "%s\n", error.c_str());
    return error.empty() ? 0 : 1;
}
