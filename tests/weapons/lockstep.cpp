// bl_weapons_lockstep <gamedata> <level> <input file or "shoot:<seed>"> [ticks] [weapon] [from tick] [counts|health]
//
// The same level in the port and in the original, frame by frame with the same buttons, with a special weapon handed to
// the player if wanted. Says for every field of the actors, the weapons and the seed of rand() when it differs first.
// counts: only the totals of both. health: fails when the player's health ever differs; how ctest runs it.
// It needs imported data and the disc; exit code 77 without them.
#include "engine/log/sh_log.h"
#include "folder.h"
#include "game/level/level_system.h"
#include "game/script/script_system.h"
#include "game/state/fields.h"
#include "game/weapons/weapons.h"
#include "oracle.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace blasto;
namespace fs = std::filesystem;

namespace {

// Walks, turns and jumps now and then, and shoots in all ways: taps, held charge, double taps of the special weapon.
oracle::InputScript shooting(unsigned seed, int from, int ticks) {
    std::mt19937 random(seed);
    const auto pick = [&](int low, int high) { return std::uniform_int_distribution<int>(low, high)(random); };
    static const unsigned kWays[] = {0, 0, 0x1000, 0x1000, 0x2000, 0x8000, 0x3000, 0x9000, 0x4000};
    oracle::InputScript script;
    script.set(0, {});
    unsigned way = 0, trigger = 0;
    int way_left = 0, trigger_left = 0;
    for (int tick = from; tick < ticks; ++tick) {
        if (way_left-- <= 0) way = kWays[pick(0, 8)], way_left = pick(5, 40);
        if (trigger_left-- <= 0) {
            static const unsigned kTriggers[] = {0, 0, 0x80, 0x80, 0x20, 0x20};
            trigger = trigger != 0 && pick(0, 2) != 0 ? 0 : kTriggers[pick(0, 5)];
            trigger_left = pick(0, 1) != 0 ? pick(1, 4) : pick(5, 40);
        }
        script.set(static_cast<unsigned>(tick),
                   {static_cast<oracle::u16>(way | trigger | (pick(0, 40) == 0 ? 0x40u : 0u)), 128, 128, 128, 128});
    }
    return script;
}

struct Lockstep {
    oracle::Machine& m;
    World& world;
    std::set<std::string> known{};
    int reports = 0;
    bool quiet = false;

    void differ(const std::string& what, long mine, long theirs) {
        // Numbers of actors change; a field is reported once per model.
        if (!known.insert(what).second || ++reports > 60 || quiet) return;
        std::printf("frame %d: %s = %ld, the original %ld\n", world.game().frame, what.c_str(), mine, theirs);
    }
    std::string model_of(oracle::u32 actor) {
        const oracle::u32 model = m.r32(actor + 0x64);
        return model != 0 ? m.string_at(model + 0x1C, 8) : "-";
    }
    s32 load(oracle::u32 record, const FieldInfo& f) {
        const oracle::u32 a = record + static_cast<oracle::u32>(f.original_offset);
        switch (f.type) {
            case FieldType::S8:
                return static_cast<s8>(m.r8(a));
            case FieldType::U8:
                return m.r8(a);
            case FieldType::S16:
                return m.rs16(a);
            case FieldType::U16:
                return m.r16(a);
            default:
                return m.rs32(a);
        }
    }
    void compare() {
        const oracle::u32 game = m.game();
        std::vector<oracle::u32> theirs;
        for (oracle::u32 a = m.r32(game + 0x48); a != 0; a = m.r32(a + 0x1C)) theirs.push_back(a);
        std::vector<Actor*> mine;
        for (Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
            mine.push_back(a);
        }
        const auto count = [&](const char* name, auto&& is, auto&& is_ours) {
            long a = 0, b = 0;
            for (oracle::u32 actor : theirs) b += is(actor);
            for (const Actor* actor : mine) a += is_ours(*actor);
            if (a != b) differ(name, a, b);
        };
        count(
            "number of shots", [&](oracle::u32 a) { return (m.r32(a + 0xC8) & 0x1000) != 0; },
            [](const Actor& a) { return (a.flags & 0x1000) != 0; });
        if (mine.size() != theirs.size()) {
            differ("number of actors", static_cast<long>(mine.size()), static_cast<long>(theirs.size()));
        }
        for (std::size_t i = 0; i < std::min(mine.size(), theirs.size()); ++i) {
            const Model* model = world.model(mine[i]->model);
            const std::string name = model != nullptr ? std::string(model->name.view()) : "-";
            if (name != model_of(theirs[i])) {
                differ("place " + std::to_string(i) + " of the list: " + name + " is " + model_of(theirs[i]), 0, 0);
                break;
            }
            for (const FieldInfo& f : fields_of(StructId::Actor)) {
                // Numbers of ours, addresses there.
                static const std::set<std::string_view> kSkipped = {"update_kind", "placement", "shadow",
                                                                    "has_own_matrix"};
                if (f.original_offset < 0 || f.type == FieldType::Name || kSkipped.contains(f.name)) continue;
                s32 a = read_field(mine[i], f), b = load(theirs[i], f);
                if (f.type == FieldType::Ref) a = a != 0, b = b != 0;
                if (f.name.starts_with("first_") || f.name == "billboards") a = a != 0, b = b != 0;
                if (a != b) differ(name + "." + std::string(f.name), a, b);
            }
        }
        const PlayerWeapons& w = world.system<Weapons>().player(0);
        const auto variable = [&](const char* name, long value, oracle::u32 address) {
            if (value != m.rs16(address)) differ(name, value, m.rs16(address));
        };
        variable("special_weapon", w.special_weapon, 0x800CD432);
        variable("pistol_level", w.pistol_level, 0x800CD434);
        variable("ammo", w.ammo, 0x800CD436);
        variable("pistol_charge", w.pistol_charge, 0x800CD51C);
        variable("special_charge", w.special_charge, 0x800CD51E);
        variable("ammo_display_timer", w.ammo_display_timer, 0x800CD540);
        if (world.random().state() != m.r32(seed)) {
            differ("seed of rand", static_cast<long>(world.random().state()), static_cast<long>(m.r32(seed)));
        }
    }
    oracle::u32 seed = 0;
    void find_seed() {  // the word rand() loads: a lui and a lw with the same base register
        oracle::u32 high[32]{};
        const oracle::u32 rand = m.address_of("rand");
        for (oracle::u32 a = rand; a < rand + 0x20; a += 4) {
            const oracle::u32 w = m.r32(a);
            if (w >> 26 == 0x0F) high[w >> 16 & 31] = w << 16;
            const oracle::u32 base = high[w >> 21 & 31];
            if (w >> 26 == 0x23 && base != 0) {
                seed = base + static_cast<oracle::u32>(static_cast<s16>(w));
                return;
            }
        }
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fputs(
            "bl_weapons_lockstep <gamedata> <level> <input or shoot:seed> [ticks] [weapon] [from] [counts|health]\n",
            stderr);
        return 2;
    }
    const int ticks = argc > 4 ? std::atoi(argv[4]) : 900;
    const int weapon = argc > 5 ? std::atoi(argv[5]) : 0;
    const int from = argc > 6 ? std::atoi(argv[6]) : 200;
    const bool health_only = argc > 7 && std::string(argv[7]) == "health";
    const bool counts = argc > 7;
    if (!test::folder(argv[1]).read("version.json")) {
        std::fputs("no imported data\n", stderr);
        return 77;
    }
    oracle::Config config;
    config.draw = false;
    const fs::path root = BL_PROJECT_DIR;
    if (const char* env = std::getenv("BLASTO_DISC")) config.disc = env;
    for (const auto& p : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (config.disc.empty() && fs::exists(p)) config.disc = p.string();
    }
    if (config.disc.empty()) {
        std::fputs("no disc image\n", stderr);
        return 77;
    }
    oracle::Machine machine(config);
    const int level = oracle::Machine::level_id(argv[2]);
    machine.start_level(level);
    ShLog_Init();
    ShLog_SetTerminalStream(stderr);
    World world(test::folder(argv[1]));
    levels(world).begin_level(level);
    const std::string input = argv[3];
    const oracle::InputScript script = input.starts_with("shoot:")
                                           ? shooting(static_cast<unsigned>(std::atoi(input.c_str() + 6)), from, ticks)
                                           : oracle::InputScript::load(input);
    Lockstep lockstep{machine, world};
    lockstep.quiet = counts;
    machine.run_ticks(1);
    lockstep.find_seed();
    world.tick({});
    const auto frame = [&] { return machine.game() != 0 ? machine.rs32(machine.game() + 0x60) : 0; };
    for (int waits = 0; frame() < world.game().frame && waits < 300; ++waits) machine.run_ticks(1);
    std::printf("both at frame %d and %d\n", world.game().frame, frame());
    std::set<u32> seen;
    std::map<int, int> fired, fired_there;
    constexpr s32 kKilled = 2;  // the event scripts of an enemy die by
    int killed = 0, killed_there = 0;
    world.scripts().on_event = [&](EntityRef, s32 event, std::span<const s32>) { killed += event == kKilled; };
    machine.on_call(0x8006371C, [&](oracle::Machine& m) {
        killed_there += static_cast<s32>(m.arg(1)) == kKilled;
        return false;
    });
    machine.on_call(0x8008E160, [&](oracle::Machine& m) {
        ++fired_there[static_cast<int>(m.arg(1) & 0xFF)];
        return false;
    });
    for (int tick = 1; tick < ticks; ++tick) {
        if (tick == from && weapon != 0) {
            machine.call(0x800942EC, {static_cast<oracle::u32>(weapon), 0, 2});
            world.system<Weapons>().give(0, weapon, 0, 2);
        }
        const oracle::PadInput pad = script.at(static_cast<oracle::u32>(tick));
        machine.set_input(pad);
        const s32 before = frame();
        for (int waits = 0; frame() == before && waits < 600; ++waits) machine.run_ticks(1);
        TickInput in;
        in.players[0].buttons = pad.buttons;
        world.tick(in);
        if (world.game().frame != frame()) lockstep.differ("frame", world.game().frame, frame());
        for (Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
            if ((a->flags & 0x1000) != 0 && seen.insert(static_cast<u32>(a->self.id)).second)
                ++fired[a->shot_code & 0xFF];
        }
        const s32 health = world.actor(world.player(0).actor)->health;
        const s32 health_there = machine.rs16(machine.player() + 0x3E4);
        if (health_only && health != health_there) {
            std::printf("frame %d: health %d, the original %d\n", world.game().frame, health, health_there);
            return 1;
        }
        lockstep.compare();
        if (lockstep.reports > 60 && !counts) break;
    }
    std::printf("%d frames, %d fields differ\n", world.game().frame, lockstep.reports);
    const auto totals = [](const char* whose, const std::map<int, int>& shots, int health, int ammo, int killed) {
        std::printf("%s: health %d, ammo %d, killed %d, shots:", whose, health, ammo, killed);
        for (const auto& [number, count] : shots) std::printf(" %d x weapon %d", count, number);
        std::printf("\n");
    };
    totals("port    ", fired, world.actor(world.player(0).actor)->health, world.system<Weapons>().player(0).ammo,
           killed);
    totals("original", fired_there, machine.rs16(machine.player() + 0x3E4), machine.rs16(0x800CD436), killed_there);
    return health_only || lockstep.reports == 0 ? 0 : 1;
}
