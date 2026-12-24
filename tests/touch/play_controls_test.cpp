#include "app/game/session.h"
#include "app/touch/play_controls.h"
#include "framework/sh_test.h"
#include "game/math/angles.h"
#include "game/player/player_system.h"
#include "level/disc_world.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

using namespace blasto;
using namespace blasto::app;
using C = TouchControl;
using Moves = PlaySituation::Moves;

namespace {

bool shows(const PlaySituation& now, C control) { return (controls_for(now) & bit(control)) != 0; }

}  // namespace

SH_TEST(buttons_show_while_they_mean_something) {
    PlaySituation now;
    SH_CHECK(controls_for(now) == bit(C::Pause));  // a scene
    now.controls = true;
    for (const C c : {C::Stick, C::Shoot, C::Jump, C::DodgeLeft, C::DodgeRight, C::Dive, C::Camera, C::Pause, C::Map})
        SH_CHECK(shows(now, c));
    SH_CHECK(!shows(now, C::Special) && !shows(now, C::Press));
    now.special = now.press = true;
    SH_CHECK(shows(now, C::Special) && shows(now, C::Press));
    now.moves = Moves::Jetpack;
    SH_CHECK(!shows(now, C::DodgeLeft) && !shows(now, C::Camera) && shows(now, C::DodgeRight) && shows(now, C::Shoot));
    now.modern = true;  // he hovers by himself
    SH_CHECK(!shows(now, C::DodgeRight) && shows(now, C::Dive) && shows(now, C::Jump));
    now.moves = Moves::Hanging;
    SH_CHECK(!shows(now, C::Shoot) && !shows(now, C::Special) && shows(now, C::Jump) && shows(now, C::Stick));
    now = {.controls = true, .gallery = true};
    SH_CHECK(!shows(now, C::Shoot) && !shows(now, C::Map) && shows(now, C::DodgeLeft) && shows(now, C::Special));
}

// Before the switches of some levels: the button shows, not from afar, and asking for it changes nothing in the world.
SH_TEST(the_switch_button_shows_before_a_switch) {
    int tried = 0, shown = 0, away = 0;
    for (const char* name : {"SPORT1", "SPORT2", "CITY1", "DESERT1"}) {
        World world(test::disc_source());
        levels(world).begin_level(*find_level(world.level_table(), name));
        for (int i = 0; i < 60; ++i) world.tick({});
        const LevelInstance* level = levels(world).find_level(name);
        SH_CHECK(level != nullptr);
        if (level == nullptr) continue;
        const fmt::Level& file = levels(world).data(level->self)->geometry->file;
        PlayerBody& body = world.system<PlayerSystem>().body(0);
        std::set<int> seen;
        for (const fmt::LevelCell& cell : file.cells) {
            for (const fmt::StaticPolygon& polygon : cell.polygons) {
                if (polygon.effect() <= 0) continue;
                const std::string& tag = file.effect_names[static_cast<std::size_t>(polygon.effect() - 1)];
                const Vec3s into_wall = polygon.collision_normal();
                if ((tag != "BUTTON" && tag != "NOPRESS") || std::abs(into_wall.y) > 1000 || !polygon.collides())
                    continue;
                if (!seen.insert(polygon.instance).second) continue;
                Vec3i sum{};
                for (const Vec3s& v : polygon.vertices) sum = {sum.x + v.x, sum.y + v.y, sum.z + v.z};
                const Vec3i middle{cell.origin_x - level->offset.x + sum.x / 3, sum.y / 3 - level->offset.y,
                                   cell.origin_z - level->offset.z + sum.z / 3};
                Actor* self = world.actor(world.player(0).actor);
                const s32 yaw = (heading_of(into_wall.x, into_wall.z) + 0x800) & 0xFFF;
                // The cells round him are loaded within some ticks.
                const auto stand = [&](s32 distance) {
                    for (int i = 0; i < 40; ++i) {
                        if (i > 0) world.tick({});
                        self->pos = {middle.x - into_wall.x * distance / 4096, middle.y + 0x1CC,
                                     middle.z - into_wall.z * distance / 4096};
                        self->vel = {};
                        self->rot = {0, static_cast<s16>(yaw), 0};
                    }
                    body.aim_yaw = yaw;
                    world.player(0).controls_locked = 0;
                    world.player(0).movement_mode = static_cast<s32>(MovementMode::Ground);
                    world.game().paused = 0;
                };
                ++tried;
                stand(200);
                const u64 before = world.hash();
                shown += situation_of(world, 0).press;
                SH_CHECK(world.hash() == before);
                stand(1000);
                away += !situation_of(world, 0).press;
            }
        }
    }
    std::printf("  %d switches: the button shows before %d of them, and not before %d from afar\n", tried, shown, away);
    SH_CHECK(tried > 0 && shown == tried && away == tried);
}
