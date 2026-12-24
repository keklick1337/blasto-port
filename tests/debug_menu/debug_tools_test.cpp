#include "debug_game.h"
#include "game/debug/debug_tools.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"

#include <cstdio>
#include <set>
#include <string>

using namespace blasto;
using namespace blasto::test;

SH_TEST(levels_can_be_begun_at_each_start) {
    DebugGame any("SPORT1");
    const auto levels = debug::playable_levels(any.world());
    std::set<std::string> names;
    for (const debug::LevelStart& level : levels) {
        names.insert(level.name);
        SH_CHECK(level.starts == (level.name == "FORT1" ? 3 : 1));
        for (int start = 0; start < level.starts; ++start) {
            DebugGame game(level.name, start);
            game.ticks(3);
            SH_CHECK(game.world().game().level_id == level.level_id);
            SH_CHECK(game.world().actor(game.world().player(0).actor) != nullptr);
            if (level.starts == 1) continue;
            const Vec3i first = game.player().pos;
            DebugGame other(level.name, (start + 1) % level.starts);
            other.ticks(3);
            SH_CHECK(!(other.player().pos == first));
        }
    }
    for (const char* name : {"SPORT1", "SPORT2", "SPORT3", "DESERT1", "DESRTANT", "DESRTSWM", "CITY1", "CITY3",
                             "SPIRE1", "FORT1", "FORT5", "FORT7", "FORT8"})
        SH_CHECK(names.contains(name));
    SH_CHECK(!names.contains("BABES"));
}

SH_TEST(everything_known_can_be_made) {
    DebugGame first("SPORT1");
    const auto things = debug::known_things(first.world());
    int enemies = 0, pickups = 0, babes = 0, traps = 0;
    for (const debug::Thing& thing : things) {
        enemies += thing.kind == debug::ThingKind::Enemy;
        pickups += thing.kind == debug::ThingKind::Pickup;
        babes += thing.kind == debug::ThingKind::Babe;
        traps += thing.kind == debug::ThingKind::Trap;
        DebugGame game("SPORT1");
        game.ticks(400);
        game.aids.cheats.god = true;
        bool made = false;
        EntityRef self;
        game.ask([&](World& w) {
            if (const Actor* actor = debug::make_thing(w, 0, thing, 1500)) made = true, self = actor->self;
        });
        SH_CHECK(made && game.world().actor(self) != nullptr);
        game.ticks(90);
        const bool sound = game.world().scripts().errors() == 0 && game.world().scripts().missing_scripts().empty();
        SH_CHECK(sound);
        if (!made || !sound) std::fprintf(stderr, "  %s %s\n", thing.model.str().c_str(), thing.script.str().c_str());
    }
    SH_CHECK(enemies > 20 && pickups > 15 && babes > 5 && traps > 2);
}

SH_TEST(enemies_die_or_vanish) {
    DebugGame game("SPORT1");
    game.ticks(400);
    const auto things = debug::known_things(game.world());
    const auto cop = std::ranges::find(things, Name8("COP"), &debug::Thing::model);
    SH_CHECK(cop != things.end());
    const auto make = [&] {
        game.ask([&](World& w) { debug::make_thing(w, 0, *cop, 1500); });
        game.ticks(10);
        return debug::enemies_near(game.world(), 0, 5000);
    };
    auto near = make();
    SH_CHECK(near.size() == 1);
    if (near.empty()) return;
    const s32 killed = game.world().game().enemies_killed;
    game.ask([&](World& w) { debug::remove(w, *w.actor(near[0])); });
    game.ticks(5);
    SH_CHECK(game.world().actor(near[0]) == nullptr && game.world().game().enemies_killed == killed);
    near = make();
    SH_CHECK(near.size() == 1);
    if (near.empty()) return;
    game.ask([&](World& w) { debug::kill(w, 0, *w.actor(near[0])); });
    game.ticks(60);
    SH_CHECK(debug::enemies_near(game.world(), 0, 5000).empty());
    SH_CHECK(game.world().scripts().errors() == 0);
}

SH_TEST(the_player_gets_what_he_is_given) {
    DebugGame game("SPORT1");
    game.ticks(400);
    game.ask([](World& w) { debug::give_jetpack(w, 0); });
    game.ticks(20);
    SH_CHECK(debug::has_jetpack(game.world(), 0));
    game.ask([](World& w) { debug::take_jetpack(w, 0); });
    game.ticks(20);
    SH_CHECK(!debug::has_jetpack(game.world(), 0));

    const PlayerWeapons& weapons = game.world().system<Weapons>().player(0);
    game.ask([](World& w) { w.system<Weapons>().give(0, kWeaponNuke, 0, 0); });
    SH_CHECK(weapons.special_weapon == kWeaponNuke && weapons.ammo > 0);
    game.ask([](World& w) { debug::drop_weapon(w, 0); });
    game.ticks(5);
    SH_CHECK(weapons.special_weapon == 0);

    const s16 full = game.player().health;
    game.ask([](World& w) { w.actor(w.player(0).actor)->health = 700; });
    game.ask([](World& w) { debug::refill(w, 0); });
    SH_CHECK(game.player().health == full);

    const Vec3i home = game.player().pos, away{home.x + 300, home.y - 1500, home.z};
    game.ask([&](World& w) { debug::place_player(w, 0, away); });
    SH_CHECK(std::abs(game.player().pos.x - away.x) < 50 && game.player().pos.y < home.y - 1000);
    game.ticks(120);
    SH_CHECK(game.player().health == full);  // the fall did not hurt
    game.ask([](World& w) { debug::to_checkpoint(w, 0); });
    game.ticks(10);
    SH_CHECK(game.player().health > 0);
    SH_CHECK(game.world().scripts().errors() == 0);
}

SH_TEST(level_flags_are_those_of_the_placements) {
    DebugGame game("SPORT1");
    game.ticks(10);
    const auto flags = debug::level_flags(game.world());
    SH_CHECK(flags.size() > 10);
    int off = -1;
    for (const debug::LevelFlag& flag : flags)
        if (!debug::flag_is_set(game.world(), flag.number) && off < 0) off = flag.number;
    SH_CHECK(off > 0);
    game.ask([&](World& w) { debug::set_flag(w, off, true); });
    SH_CHECK(debug::flag_is_set(game.world(), off));
    game.ask([&](World& w) { debug::set_flag(w, off, false); });
    SH_CHECK(!debug::flag_is_set(game.world(), off));
    SH_CHECK(!debug::flag_is_set(game.world(), -1) && !debug::flag_is_set(game.world(), 1 << 20));
}

SH_TEST(scripts_are_named_by_the_code_that_runs) {
    DebugGame game("SPORT1");
    game.ticks(400);
    const auto things = debug::known_things(game.world());
    const auto eyebot = std::ranges::find(things, Name8("EYEBOT"), &debug::Thing::model);
    EntityRef self;
    game.ask([&](World& w) { self = debug::make_thing(w, 0, *eyebot, 1500)->self; });
    game.ticks(10);
    bool finds_other_file = false;
    for (const debug::RunningScript& script : debug::scripts_of(game.world(), self))
        finds_other_file |= script.script == "shoott" && script.file == "scripts/paths/common/shoott.lua";
    SH_CHECK(finds_other_file);
    const auto saucer = std::ranges::find(things, Name8("SAUCER"), &debug::Thing::model);
    game.ask([&](World& w) { self = debug::make_thing(w, 0, *saucer, 1500)->self; });
    game.ticks(20);
    bool finds_part = false;
    for (const debug::RunningScript& script : debug::scripts_of(game.world(), self))
        finds_part |= script.name == "attack" && script.code() == "SAUCER.on_sees_player";
    SH_CHECK(finds_part);
}
