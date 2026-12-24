#include "debug_game.h"
#include "game/debug/debug_tools.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"

#include <vector>

using namespace blasto;
using namespace blasto::test;

namespace {

debug::Thing thing(World& world, std::string_view model) {
    for (const debug::Thing& t : debug::known_things(world))
        if (t.model == Name8(model)) return t;
    SH_CHECK(!"no such thing");
    return {};
}

}  // namespace

SH_TEST(unused_aids_change_nothing) {
    for (const char* level : {"SPORT1", "CITY1", "DESERT1"}) {
        DebugGame with(level);
        app::Session without(with.source, with.world().game().level_id);
        bool same = true;
        for (int i = 0; i < 400 && same; ++i) {
            const PlayerInput input = played(i);
            with.tick(input);
            without.tick({&input, 1});
            // Looking is no change either.
            (void)debug::actors_by_distance(with.world(), 0);
            (void)debug::level_flags(with.world());
            (void)debug::running_scripts(with.world());
            if (i == 100) (void)debug::known_things(with.world());
            same = with.world().hash() == without.world().hash();
        }
        SH_CHECK(same);
        SH_CHECK(!with.aids.used() && !with.aids.any());
        SH_CHECK(with.world().save_state() == without.world().save_state());
    }
}

SH_TEST(switches_leave_nothing_behind_between_ticks) {
    DebugGame game("SPORT1");
    game.ticks(200);
    game.ask([&](World& w) { debug::make_thing(w, 0, thing(w, "EYEBOT"), 1500); });
    game.ticks(20);
    const auto enemies = debug::enemies_near(game.world(), 0, 0);
    SH_CHECK(!enemies.empty());
    if (enemies.empty()) return;
    const Actor before = *game.world().actor(enemies[0]);
    std::vector<s32> pauses;
    for (s32 n = before.first_script; const ScriptInstance* s = game.world().scripts().scripts().find(n);
         n = s->next_sibling)
        pauses.push_back(s->pause_count);
    game.aids.show_hidden = game.aids.original_cheats = game.aids.freeze_enemies = game.aids.unseen = true;
    game.ticks(50);
    SH_CHECK(game.aids.used());
    const GameState& state = game.world().game();
    SH_CHECK(state.ignore_required_flags == 0 && state.cheats_enabled == 0);
    const Actor* after = game.world().actor(enemies[0]);
    SH_CHECK(after != nullptr);
    if (after == nullptr) return;
    SH_CHECK(after->sight_range_squared_bonus == before.sight_range_squared_bonus);
    SH_CHECK(after->near_range_squared_bonus == before.near_range_squared_bonus);
    SH_CHECK(after->sense_flags == before.sense_flags);
    SH_CHECK(after->vel == before.vel);
    std::vector<s32> now;
    for (s32 n = after->first_script; const ScriptInstance* s = game.world().scripts().scripts().find(n);
         n = s->next_sibling)
        now.push_back(s->pause_count);
    SH_CHECK(now == pauses);
}

SH_TEST(frozen_enemies_stand_and_go_on) {
    DebugGame game("SPORT1");
    game.ticks(200);
    game.ask([&](World& w) { debug::make_thing(w, 0, thing(w, "EYEBOT"), 1500); });
    game.ticks(30);
    const auto enemies = debug::enemies_near(game.world(), 0, 0);
    SH_CHECK(enemies.size() == 1);
    if (enemies.empty()) return;
    const auto place = [&] { return game.world().actor(enemies[0])->pos; };
    game.aids.freeze_enemies = true;
    const Vec3i frozen = place();
    game.ticks(60);
    SH_CHECK(place() == frozen);
    game.aids.freeze_enemies = false;
    game.ticks(60);
    SH_CHECK(!(place() == frozen));
}

SH_TEST(nothing_hurts_and_nothing_runs_out) {
    DebugGame game("SPORT1");
    game.ticks(400);  // past the scene of the ship
    game.aids.cheats.god = game.aids.endless = true;
    game.ask([](World& w) {
        w.system<Weapons>().give(0, kWeaponRapid, 0, 0);
        debug::make_thing(w, 0, thing(w, "COP"), 900);
    });
    const s16 health = game.player().health, ammo = game.world().system<Weapons>().player(0).ammo;
    SH_CHECK(ammo > 0);
    PlayerInput fires;
    int shots = 0;
    for (int i = 0; i < 200; ++i) {
        fires.buttons = i % 4 < 2 ? kButtonCircle : 0;
        game.aids.before_tick(game.world());
        const s16 full = game.world().system<Weapons>().player(0).ammo;
        game.session.tick({&fires, 1});
        if (game.world().system<Weapons>().player(0).ammo < full) ++shots;
        game.aids.after_tick(game.world(), fires);
    }
    SH_CHECK(shots > 10);
    SH_CHECK(game.player().health == health);
    SH_CHECK(game.world().system<Weapons>().player(0).special_weapon == kWeaponRapid);
    SH_CHECK(game.world().player(0).invulnerable == 1);
    game.aids.release(game.world());  // what a saved game sees
    SH_CHECK(game.world().player(0).invulnerable == 0);
}

SH_TEST(what_was_asked_for_belongs_to_its_world) {
    DebugGame game("SPORT1");
    int done = 0;
    game.aids.ask("test", [&](World&) { ++done; });
    game.aids.connect(game.world());  // another game begins before the next tick
    game.ticks(2);
    SH_CHECK(done == 0 && !game.aids.asked() && !game.aids.used());
    game.ask([&](World&) { ++done; });
    game.ticks(3);
    SH_CHECK(done == 1 && game.aids.used());
}

SH_TEST(who_is_unseen_is_let_alone) {
    for (const char* model : {"EYEBOT", "TANK", "ANT", "HOVER", "EBG"}) {
        const auto hurt = [&](bool unseen) {
            DebugGame game("SPORT1");
            game.ticks(400);
            game.aids.unseen = unseen;
            game.ask([&](World& w) { debug::make_thing(w, 0, thing(w, model), 3000); });
            const s32 before = game.player().health;
            game.ticks(500);
            return before - game.player().health;
        };
        SH_CHECK(hurt(false) > 0);
        SH_CHECK(hurt(true) == 0);
    }
}
