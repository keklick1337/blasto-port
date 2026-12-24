// bl_fuzz <gamedata> [seed] [ticks] [level] [calm]
//
// Plays at random, without a window: every button and stick, the modern view, menus, map, continues, weapons, wounds,
// deaths, jumps to any place of a level, changes of the level in any order. While it runs, worlds restored from a
// stored state go beside it for a while and must stay equal; at the end the whole run is made again and must give the
// same hash. Says so when a script fails, a tick takes long or something grows. `level`: the first one, -1 = by the
// seed. `calm`: buttons only, no jumps and changes, for the growth over a long time.
#include "engine/log/sh_log.h"
#include "engine/script/script_state.h"
#include "game/level/level_system.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"
#include "weapons/folder.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace blasto;

namespace {

constexpr s32 kLevelCount = 50;
constexpr double kSlowTick = 0.5;  // seconds; far above what even a build with sanitizers needs

struct Totals {
    long moving = 0, changes = 0, jumps = 0, restores = 0, wounds = 0, gives = 0, requests = 0;
};

std::size_t resident_kib() {
    std::ifstream status("/proc/self/status");
    for (std::string line; std::getline(status, line);)
        if (line.starts_with("VmRSS:")) return std::strtoul(line.c_str() + 6, nullptr, 10);
    return 0;
}

struct Counts {
    std::size_t actors = 0, scripts = 0, triggers = 0, messages = 0, groups = 0, models = 0, tagged = 0, state = 0;
};

Counts count(World& world) {
    Counts c;
    for (Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) ++c.actors;
    for (Group* g = world.group(world.game().groups); g != nullptr; g = world.group(g->next)) ++c.groups;
    for (TaggedObject* t = world.tagged_object(world.first_tagged_object()); t != nullptr;
         t = world.tagged_object(t->next))
        ++c.tagged;
    world.each_model([&](const Model&) { ++c.models; });
    c.scripts = world.scripts().scripts().count();
    c.triggers = world.scripts().triggers().count();
    c.messages = world.scripts().messages().count();
    c.state = world.save_state().size();
    return c;
}

void print(const char* what, const Counts& c) {
    std::printf(
        "  %s: actors %zu scripts %zu triggers %zu messages %zu groups %zu models %zu tagged %zu state %zu, %zu KiB\n",
        what, c.actors, c.scripts, c.triggers, c.messages, c.groups, c.models, c.tagged, c.state, resident_kib());
    std::fflush(stdout);
}

// What the most triggers wait for: a leak of the scripts shows here.
void print_triggers(World& world) {
    std::map<std::string, int> kinds;
    for (const Trigger& trigger : world.scripts().triggers().records()) {
        if (trigger.in_use == 0) continue;
        const ScriptItem& item = world.scripts().library().item(trigger.module);
        ++kinds[item.name.str() + "/" + item.entries[static_cast<std::size_t>(trigger.entry)].name.str() + " pc " +
                std::to_string(trigger.pc) + " event " + std::to_string(trigger.event) + " owner " +
                std::to_string(static_cast<int>(trigger.owner.kind()))];
    }
    for (const auto& [name, count] : kinds)
        if (count > 4) std::printf("    %4d triggers of %s\n", count, name.c_str());
}

class Hands {
public:
    explicit Hands(unsigned seed) : random_(seed) { modern_ = one_in(2); }

    int pick(int low, int high) { return low + static_cast<int>(random_() % static_cast<unsigned>(high - low + 1)); }
    bool one_in(int n) { return random_() % static_cast<unsigned>(n) == 0; }

    PlayerInput input() {
        if (left_-- <= 0) {
            left_ = pick(1, 45);
            held_ = {};
            static constexpr u32 kWays[] = {
                kButtonUp,    kButtonUp, kButtonUp | kButtonLeft, kButtonUp | kButtonRight, kButtonDown, kButtonLeft,
                kButtonRight, 0};
            if (!modern_ || one_in(8)) held_.buttons = kWays[pick(0, 7)];
            for (const u32 b : {kButtonL2, kButtonR2, kButtonL1, kButtonR1, kButtonTriangle})
                if (one_in(9)) held_.buttons |= b;
            for (const u32 b : {kButtonSquare, kButtonCircle, kButtonCross})
                if (one_in(3)) held_.buttons |= b;
            if (modern_ || one_in(6)) {
                held_.left_x = static_cast<s8>(pick(-127, 127));
                held_.left_y = static_cast<s8>(one_in(3) ? pick(-127, 127) : 127);
                held_.right_x = static_cast<s8>(one_in(3) ? pick(-128, 127) : 0);
                held_.right_y = static_cast<s8>(one_in(3) ? pick(-128, 127) : 0);
            }
            if (one_in(400)) modern_ = !modern_;
            held_.has_view = modern_ ? 1 : 0;
            turn_ = one_in(20) ? pick(-32768, 32767) : pick(-120, 120);
            tilt_ = one_in(20) ? pick(-32768, 32767) : pick(-40, 40);
        }
        PlayerInput in = held_;
        if (modern_) {
            in.view_yaw = static_cast<s16>(turn_);
            in.view_pitch = static_cast<s16>(tilt_);
        }
        if (one_in(150)) in.buttons |= kButtonStart;
        if (one_in(150)) in.buttons |= kButtonSelect;
        if (one_in(12)) in.buttons ^= 1u << pick(0, 15);
        return in;
    }

private:
    std::mt19937 random_;
    bool modern_ = false;
    PlayerInput held_{};
    int left_ = 0, turn_ = 0, tilt_ = 0;
};

s32 some_level(Hands& hands) {
    for (;;) {
        const s32 id = hands.pick(0, kLevelCount - 1);
        if (!level_name(id).empty() && id != 30 && id != 31) return id;
    }
}

// A place of a loaded level something of the level knows, or any other.
Vec3i some_place(World& world, Hands& hands) {
    std::vector<LevelInstance*> loaded;
    for (LevelInstance* l = world.level(world.first_level()); l != nullptr; l = world.level(l->next))
        loaded.push_back(l);
    if (loaded.empty() || hands.one_in(40))
        return {hands.pick(-2000000, 2000000), hands.pick(-60000, 60000), hands.pick(-2000000, 2000000)};
    const LevelInstance* level = loaded[static_cast<std::size_t>(hands.pick(0, static_cast<int>(loaded.size()) - 1))];
    const LevelData* data = levels(world).data(level->self);
    Vec3i place{};
    if (data == nullptr) return place;
    if (!data->placements.empty() && hands.one_in(2)) {
        place = data->placements[static_cast<std::size_t>(hands.pick(0, static_cast<int>(data->placements.size()) - 1))]
                    .pos();
    } else if (!data->waypoints.empty() && hands.one_in(2)) {
        const auto& w =
            data->waypoints[static_cast<std::size_t>(hands.pick(0, static_cast<int>(data->waypoints.size()) - 1))];
        place = w.position;
    } else if (hands.one_in(2)) {
        place = data->link_points[static_cast<std::size_t>(hands.pick(0, 149))];
    } else if (const Actor* body = world.actor(world.player(0).actor)) {
        place = {body->pos.x + hands.pick(-9000, 9000), body->pos.y + hands.pick(-4000, 1000),
                 body->pos.z + hands.pick(-9000, 9000)};
    }
    place.y -= hands.pick(0, 1500);
    return place;
}

// What a hand does besides the pad. Only through functions of the world that take the same in a restored one.
struct Act {
    enum class Kind {
        None,
        Jump,
        Change,
        Neighbour,
        Give,
        Upgrade,
        Refill,
        Wound,
        Kill,
        Respawn,
        Request
    } kind = Kind::None;
    Vec3i place{};
    s32 a = 0, b = 0;
};

Act some_act(World& world, Hands& hands, bool calm) {
    Act act;
    if (hands.one_in(90)) return {Act::Kind::Request, {}, hands.pick(0, 8), hands.pick(-1, 11)};
    if (hands.one_in(200)) return {Act::Kind::Give, {}, kWeaponRapid + hands.pick(0, 6), hands.pick(0, 3)};
    if (hands.one_in(700)) return {Act::Kind::Refill, {}, 0, 0};
    if (calm) return act;
    if (hands.one_in(250)) return {Act::Kind::Jump, some_place(world, hands), 0, 0};
    if (hands.one_in(1200)) return {Act::Kind::Change, {}, some_level(hands) | hands.pick(0, 2) << 6, 0};
    if (hands.one_in(3000)) return {Act::Kind::Change, {}, hands.one_in(2) ? kNextLevelRestart : hands.pick(0, 255), 0};
    if (hands.one_in(1500)) return {Act::Kind::Neighbour, {}, some_level(hands), 0};
    if (hands.one_in(400)) return {Act::Kind::Wound, {}, hands.pick(1, 4000), 0};
    if (hands.one_in(1500)) return {Act::Kind::Kill, {}, hands.pick(0, 12), hands.pick(-60, 60)};
    if (hands.one_in(1500)) return {Act::Kind::Respawn, {}, hands.pick(0, 15), 0};
    if (hands.one_in(1000)) return {Act::Kind::Upgrade, {}, 0, 0};
    return act;
}

void apply(World& world, const Act& act, TickInput& input) {
    Actor* body = world.actor(world.player(0).actor);
    GameState& game = world.game();
    Weapons& weapons = world.system<Weapons>();
    switch (act.kind) {
        case Act::Kind::None:
            break;
        case Act::Kind::Jump:
            if (body == nullptr) break;
            body->pos = act.place;
            body->vel = {};
            break;
        case Act::Kind::Change:
            if (game.next_level == kNextLevelNone) game.next_level = act.a, game.seamless_level_change = 0;
            break;
        case Act::Kind::Neighbour:
            if (game.next_level == kNextLevelNone) game.next_level = act.a, game.seamless_level_change = 1;
            break;
        case Act::Kind::Give:
            weapons.give(0, act.a, 0, act.b);
            break;
        case Act::Kind::Upgrade:
            weapons.give_laser_upgrade(0);
            break;
        case Act::Kind::Refill:
            weapons.refill(0);
            break;
        case Act::Kind::Wound:
            if (body != nullptr) damage_actor(world, *body, {}, act.a);
            break;
        case Act::Kind::Kill:
            if (body != nullptr) kill_player(world, 0, act.a, act.b);
            break;
        case Act::Kind::Respawn:
            if (body != nullptr) respawn_player(world, 0, act.a);
            break;
        case Act::Kind::Request:
            input.players[0].request = static_cast<MenuRequest>(act.a);
            input.players[0].request_value = static_cast<s16>(act.b);
            break;
    }
}

struct Beside {
    std::unique_ptr<World> world;
    int left = 0;
};

struct Outcome {
    u64 hash = 0;
    int failures = 0;
};

Outcome play(const DataSource& data, unsigned seed, int ticks, s32 level, bool calm, bool again, Totals& totals) {
    Outcome out;
    Hands hands(seed);
    std::mt19937 stores(seed + 1);  // of its own: the second run stores nothing and must do the same otherwise
    if (level < 0) level = some_level(hands);
    auto world = std::make_unique<World>(data);
    levels(*world).begin_level(level);
    // A second one plays along in some runs, with the inputs of the first one some time ago.
    const bool two = hands.one_in(4);
    if (two) world->system<PlayerSystem>().create_player(1);
    std::array<PlayerInput, 64> past{};
    Beside beside;
    std::uint64_t script_errors = 0;
    s32 last_level = -1;
    std::string last_name = "?";
    int games = 1;
    const auto fail = [&](int tick, const std::string& what) {
        ++out.failures;
        std::printf("FAIL seed %u tick %d %s: %s\n", seed, tick, last_name.c_str(), what.c_str());
        std::fflush(stdout);
    };
    for (int tick = 1; tick <= ticks; ++tick) {
        if (world->game().level_id != last_level) {
            last_level = world->game().level_id;
            last_name = std::string(level_name(last_level));
            ++totals.changes;
        }
        TickInput input;
        input.players[0] = hands.input();
        PlayerInput& old = past[static_cast<std::size_t>(tick) % past.size()];
        if (two) input.players[1] = std::exchange(old, input.players[0]);
        const Act act = some_act(*world, hands, calm);
        totals.jumps += act.kind == Act::Kind::Jump;
        totals.wounds += act.kind == Act::Kind::Wound || act.kind == Act::Kind::Kill;
        totals.gives += act.kind == Act::Kind::Give;
        totals.requests += act.kind == Act::Kind::Request;
        apply(*world, act, input);
        const auto begin = std::chrono::steady_clock::now();
        world->tick(input);
        totals.moving += world->game().paused == 0;
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        if (took > kSlowTick && world->game().frame > 2) fail(tick, "a tick took " + std::to_string(took) + " s");
        if (const auto errors = world->scripts().lua().errors(); errors != script_errors) {
            script_errors = errors;
            fail(tick, "script: " + world->scripts().lua().last_error());
        }
        if (beside.world) {
            TickInput same = input;
            same.players[0].request = {};
            same.players[0].request_value = 0;
            apply(*beside.world, act, same);
            beside.world->tick(same);
            if (beside.world->hash() != world->hash()) {
                fail(tick, "the restored world differs");
                beside.world.reset();
            } else if (--beside.left <= 0) {
                beside.world.reset();
            }
        } else if (!again && stores() % 500 == 0) {
            ++totals.restores;
            beside.world = std::make_unique<World>(data);
            beside.left = 1 + tick % 170;
            const auto state = world->save_state();
            if (!beside.world->load_state(state) || beside.world->save_state() != state) {
                fail(tick, "a stored state is not the same after loading");
                beside.world.reset();
            }
        }
        if (levels(*world).finished() != 0) {
            beside.world.reset();
            world = std::make_unique<World>(data);
            script_errors = 0;
            levels(*world).begin_level(some_level(hands));
            if (two) world->system<PlayerSystem>().create_player(1);
            ++games;
        }
        if (calm && tick % 6000 == 0 && !again) {
            print(("tick " + std::to_string(tick)).c_str(), count(*world));
            print_triggers(*world);
        }
    }
    out.hash = world->hash();
    if (!again)
        print(("seed " + std::to_string(seed) + ", games " + std::to_string(games) + ", ends in " + last_name).c_str(),
              count(*world));
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::fputs("bl_fuzz <gamedata> [seed] [ticks] [level] [calm]\n", stderr), 2;
    const unsigned seed = argc > 2 ? static_cast<unsigned>(std::strtoul(argv[2], nullptr, 10)) : 1;
    const int ticks = argc > 3 ? std::atoi(argv[3]) : 3000;
    const s32 level = argc > 4 ? std::atoi(argv[4]) : -1;
    const bool calm = argc > 5 && std::strcmp(argv[5], "calm") == 0;
    ShLog_Init();
    ShLog_SetTerminalStream(stderr);
    Totals totals;
    const DataSource data = test::folder(argv[1]);
    Outcome first = play(data, seed, ticks, level, calm, false, totals);
    Totals ignored;
    const Outcome second = play(data, seed, ticks, level, calm, true, ignored);
    if (first.hash != second.hash) {
        ++first.failures;
        std::printf("FAIL seed %u: two equal runs differ\n", seed);
    }
    std::printf(
        "seed %u: %d ticks (%ld not paused), %ld levels, %ld jumps, %ld restores, %ld wounds, %ld weapons, %ld "
        "requests: %d failures\n",
        seed, ticks, totals.moving, totals.changes, totals.jumps, totals.restores, totals.wounds, totals.gives,
        totals.requests, first.failures);
    return first.failures == 0 ? 0 : 1;
}
