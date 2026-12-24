// Several players in one world: each has a camera, weapons, health and lives of his own, and what one does is not laid
// to another.
#include "game/weapons/weapons.h"
#include "game/level/collision.h"
#include "game/script/script_system.h"
#include "party.h"

namespace {

using namespace blasto;
using test::apart;
using test::Party;
using test::pressed;

}  // namespace

SH_TEST(everybody_comes_in_beside_the_first) {
    for (const s32 level : {0, 1, 7, 9, 12, 14, 15, 17, 21, 23, 27}) {
        Party party(level, 4);
        party.run(40);
        for (int slot = 0; slot < 4; ++slot) {
            const PlayerState& player = party.player(slot);
            const Actor& body = party.body(slot);
            SH_CHECK(player.connected == 1);
            if (level != 17) SH_CHECK(body.health == 6000);  // FORT1 shoots at once
            SH_CHECK(player.lives == 5);
            SH_CHECK(apart(body.pos, party.body(0).pos) < 1500);
            if (player.controls_locked == 0) SH_CHECK(apart(player.camera_pos, body.pos) < 5000);
            for (int other = 0; other < slot; ++other) {
                SH_CHECK(party.player(other).actor != player.actor);
                SH_CHECK(party.player(other).camera != player.camera);
            }
        }
    }
}

SH_TEST(only_the_one_who_presses_moves) {
    for (int mover = 0; mover < 4; ++mover) {
        Party party(1, 4);
        party.run(30);
        std::array<Vec3i, 4> before{};
        for (int slot = 0; slot < 4; ++slot) before[static_cast<std::size_t>(slot)] = party.body(slot).pos;
        party.run(15, pressed(mover, kButtonUp));
        for (int slot = 0; slot < 4; ++slot) {
            const s32 way = apart(before[static_cast<std::size_t>(slot)], party.body(slot).pos);
            SH_CHECK(slot == mover ? way > 300 : way < 60);
        }
    }
}

SH_TEST(a_scene_is_about_one_player) {
    Party party(0, 4);  // the space ship brings the first one meanwhile
    bool locked = false, freed = false;
    for (s32 i = 0; i < 700 && !freed; ++i) {
        party.run(1);
        locked = locked || party.player(0).controls_locked != 0;
        freed = locked && party.player(0).controls_locked == 0;
        for (int slot = 1; slot < 4; ++slot) {
            SH_CHECK(party.player(slot).controls_locked == 0);
            SH_CHECK(party.world->actor(party.player(slot).camera)->script_short_a ==
                     static_cast<s16>(CameraMode::Follow));
        }
    }
    SH_CHECK(locked && freed);
}

SH_TEST(weapons_belong_to_their_owner) {
    Party party(1, 3);
    party.run(30);
    auto& weapons = party.world->system<Weapons>();
    weapons.give(2, 4, 50, 0);
    party.run(5);
    SH_CHECK(weapons.player(2).special_weapon == 4);
    SH_CHECK(weapons.player(0).special_weapon == 0 && weapons.player(1).special_weapon == 0);
    s32 shots = 0;
    for (s32 i = 0; i < 40; ++i) {
        party.run(1, pressed(1, i % 8 < 4 ? kButtonSquare : 0u));
        for (const Actor* a = party.world->actor(party.world->game().all_actors); a != nullptr;
             a = party.world->actor(a->next_actor)) {
            if (a->shot_code != 0 && party.world->nearest_player(a->pos) == 1) ++shots;
        }
        for (const int other : {0, 2}) SH_CHECK(party.body(other).health == 6000);
    }
    SH_CHECK(shots > 0);
}

SH_TEST(death_and_return_of_one) {
    for (const s32 level : {1, 12, 15, 23}) {
        Party party(level, 4);
        party.run(60);
        const Vec3i place = party.body(2).pos;
        damage_actor(*party.world, party.body(2), {}, 100);
        party.run(2);
        SH_CHECK(party.body(2).health == 5900);
        damage_actor(*party.world, party.body(2), {}, 9000);
        s32 back = 0;
        for (s32 i = 1; i < 300; ++i) {
            party.run(1);
            if (party.body(2).health == 6000 && party.player(2).controls_locked == 0 && back == 0) back = i;
            for (const int other : {0, 1, 3}) SH_CHECK(party.body(other).health == 6000);
        }
        SH_CHECK(back > 0);
        SH_CHECK(party.player(2).lives == 4);
        for (const int other : {0, 1, 3}) SH_CHECK(party.player(other).lives == 5);
        SH_CHECK(apart(party.body(2).pos, place) < 3000);
        SH_CHECK(party.world->game().level_id == level);
    }
}

SH_TEST(who_leaves_is_gone_and_may_return) {
    Party party(1, 4);
    party.run(30);
    const EntityRef actor = party.player(1).actor, camera = party.player(1).camera;
    TickInput input;
    input.leave = 1 << 1;
    party.world->tick(input);
    party.run(20);
    SH_CHECK(party.world->actor(actor) == nullptr && party.world->actor(camera) == nullptr);
    SH_CHECK(party.player(1).connected == 0 && party.player(2).connected == 1);
    input = {};
    input.leave = 1;  // the first one goes too
    party.world->tick(input);
    party.run(60, pressed(2, kButtonUp));
    SH_CHECK(party.player(0).connected == 0);
    input = {};
    input.join = 1 | 1 << 1;
    party.world->tick(input);
    party.run(60);
    for (int slot = 0; slot < 4; ++slot) SH_CHECK(party.player(slot).connected == 1 && party.body(slot).health > 0);
    SH_CHECK(apart(party.body(0).pos, party.body(2).pos) < 1500);
}

SH_TEST(four_play_the_same_twice_also_from_a_saved_state) {
    for (const s32 level : {1, 9, 12, 17, 21}) {
        Party one(level, 4), other(level, 4);
        test::RandomPlayers a(7), b(7);
        for (s32 i = 0; i < 400; ++i) {
            one.world->tick(a.next(4));
            other.world->tick(b.next(4));
            if (i % 50 == 0) SH_CHECK(one.world->hash() == other.world->hash());
        }
        const std::vector<u8> state = one.world->save_state();
        World third(test::disc_source());
        SH_CHECK(third.load_state(state));
        SH_CHECK(third.hash() == one.world->hash());
        for (s32 i = 0; i < 300; ++i) {
            const TickInput input = a.next(4);
            one.world->tick(input);
            third.tick(input);
        }
        SH_CHECK(third.hash() == one.world->hash());
    }
}

namespace {

// Puts a player where another level begins and waits until both levels are there; the entity of the new one.
LevelInstance* open_neighbour(Party& party, int slot) {
    World& world = *party.world;
    LevelInstance& first = *world.level(world.first_level());
    const auto points = levels(world).data(first.self)->link_points;
    for (std::size_t i = 4; i < points.size(); ++i) {
        if (points[i].x == 0 && points[i].z == 0) continue;
        party.body(slot).pos = party.body(slot).prev_pos = points[i];
        reset_safe_positions(party.player(slot), party.body(slot));
        for (s32 wait = 0; wait < 200; ++wait) {
            party.run(1);
            LevelInstance* second = world.level(first.next);
            if (second != nullptr && second->state == static_cast<s32>(LevelLoadState::Active)) return second;
        }
    }
    return nullptr;
}

// On the first floor of a level that a look from above meets, beginning in the middle.
bool put_into(Party& party, int slot, EntityRef level) {
    World& world = *party.world;
    const LevelData& data = *levels(world).data(level);
    const fmt::Level& file = data.geometry->file;
    for (s32 n = 0; n < file.columns * file.rows; ++n) {
        const s32 cell = (n + file.columns * file.rows / 2) % (file.columns * file.rows);
        const Vec3i& offset = world.level(level)->offset;
        Vec3i above{file.origin.x - offset.x + file.cell_width * (cell % file.columns) + file.cell_width / 2,
                    file.origin.y - offset.y,
                    file.origin.z - offset.z + file.cell_depth * (cell / file.columns) + file.cell_depth / 2};
        party.body(slot).pos = party.body(slot).prev_pos = above;
        party.run(2);
        above.y -= 20000;
        Vec3i down{0, 60000, 0};
        const CastHit hit = collision(world).sight(above, down, &party.body(slot));
        if (!hit || hit.level != level || collision(world).triangle(hit).triangle->normal.y < 3500) continue;
        party.body(slot).vel = {};
        party.body(slot).pos = party.body(slot).prev_pos = {above.x, above.y + down.y - 500, above.z};
        reset_safe_positions(party.player(slot), party.body(slot));
        party.run(60);
        if (party.player(slot).level == level && party.body(slot).health > 0) return true;
    }
    return false;
}

}  // namespace

SH_TEST(players_in_two_levels) {
    int pairs = 0;
    for (const s32 number : {0, 1, 7, 12, 15, 21, 23, 25, 32, 34, 37}) {
        Party party(number, 2);
        party.run(30);
        World& world = *party.world;
        LevelInstance* second = open_neighbour(party, 1);
        if (second == nullptr) continue;
        const EntityRef first = world.first_level(), other = second->self;
        if (!put_into(party, 1, other)) continue;
        ++pairs;
        party.run(300);
        SH_CHECK(world.level(first) != nullptr && world.level(other) != nullptr);
        SH_CHECK(party.player(0).level != other);
        SH_CHECK(party.player(1).level == other);
        SH_CHECK(party.body(0).health > 0);
        // A script closes the way behind the one who went on: the other one is fetched.
        world.game().level_to_unload = world.level(first)->level_id;
        party.run(5);
        SH_CHECK(apart(party.body(1).pos, party.body(0).pos) < 1500);
        party.run(60);
        SH_CHECK(world.level(first) == nullptr);
        SH_CHECK(party.player(0).level == other && party.player(1).level == other);
    }
    SH_CHECK(pairs >= 4);
}

SH_TEST(four_random_players_everywhere) {
    for (s32 level = 0; level < static_cast<s32>(fmt::kLevelNames.size()); ++level) {
        const std::string name(level_name(level));
        if (name.empty() || name == "BABES" || name.starts_with("TEST")) continue;
        Party party(level, 4);
        test::RandomPlayers players(static_cast<u32>(level) + 1);
        for (s32 i = 0; i < 900; ++i) party.world->tick(players.next(4));
        for (int slot = 0; slot < 4; ++slot) SH_CHECK(party.world->actor(party.player(slot).actor) != nullptr);
        // A script that fails is stopped and named in the log; none may.
        SH_CHECK(party.world->scripts().errors() == 0);
    }
}

SH_TEST(everybody_goes_on_to_the_next_level) {
    Party party(1, 3);
    party.run(30);
    World& world = *party.world;
    world.game().next_level = 12;
    party.run(400);
    SH_CHECK(world.game().level_id == 12);
    for (int slot = 0; slot < 3; ++slot) {
        SH_CHECK(party.player(slot).controls_locked == 0 && party.body(slot).health == 6000 &&
                 party.player(slot).lives == 5);
        SH_CHECK(apart(party.body(slot).pos, party.body(0).pos) < 1500);
        for (int other = 0; other < slot; ++other) SH_CHECK(apart(party.body(slot).pos, party.body(other).pos) > 200);
    }
}

SH_TEST(a_pickup_is_for_who_takes_it) {
    Party party(1, 4);
    party.run(30);
    auto& weapons = party.world->system<Weapons>();
    Actor& powerup = weapons.spawn_powerup(3, 3, 20, 0);
    powerup.pos = powerup.prev_pos = party.body(3).pos;
    party.run(60);
    SH_CHECK(weapons.player(3).special_weapon != 0);
    for (int slot = 0; slot < 3; ++slot) SH_CHECK(weapons.player(slot).special_weapon == 0);
}

SH_TEST(the_game_is_lost_when_all_have_lost) {
    Party party(1, 2);
    party.run(30);
    World& world = *party.world;
    party.player(0).lives = party.player(1).lives = 0;
    damage_actor(world, party.body(0), {}, 9000);
    party.run(300);
    SH_CHECK(party.player(0).lives < 0);
    SH_CHECK(world.game().paused == 0);  // the other one plays on
    damage_actor(world, party.body(1), {}, 9000);
    party.run(300);
    SH_CHECK(world.game().paused != 0);
    const s32 continues = world.game().continues;
    TickInput input;
    input.players[1].request = MenuRequest::Continue;
    world.tick(input);
    party.run(300);
    SH_CHECK(world.game().paused == 0 && world.game().continues == continues - 1);
    for (int slot = 0; slot < 2; ++slot) SH_CHECK(party.player(slot).lives > 0 && party.body(slot).health > 0);
}
