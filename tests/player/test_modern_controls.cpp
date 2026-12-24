// The controls the original does not have: shots go under the crosshair, a jump asked for too early is kept.
#include "disc_world.h"
#include "game/actors/actors.h"
#include "game/level/water.h"
#include "game/player/player_controller.h"
#include "game/player/free_view.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

namespace {

using namespace blasto;
using weapons::kFlagShot;

constexpr u8 kModern = kViewFree | kViewExactAim;

struct Play {
    std::unique_ptr<World> world = std::make_unique<World>(test::disc_source());

    explicit Play(int level) {
        levels(*world).begin_level(level);
        for (int i = 0; i < 260; ++i) tick();
    }
    void tick(PlayerInput in = {}) {
        in.has_view = kModern;
        TickInput input;
        input.players[0] = in;
        world->tick(input);
    }
    Actor& body() { return *world->actor(world->player(0).actor); }
    Actor* shot() {
        for (Actor* a = world->actor(world->game().root_actors); a != nullptr; a = world->actor(a->next_sibling))
            if (a->shooter == body().self && (a->flags & kFlagShot) != 0) return a;
        return nullptr;
    }
};

// Of a point from the line a shot flies along.
double beside(const Vec3i& at, const Vec3i& way, const Vec3i& point) {
    const double x = point.x - at.x, y = point.y - at.y, z = point.z - at.z;
    const double length = std::sqrt(double(way.x) * way.x + double(way.y) * way.y + double(way.z) * way.z);
    const double along = (x * way.x + y * way.y + z * way.z) / length;
    return std::sqrt(std::max(0.0, x * x + y * y + z * z - along * along));
}

}  // namespace

SH_TEST(shots_go_under_the_crosshair) {
    Play play(1);
    int shots = 0;
    double worst = 0.0;
    for (int way = 0; way < 12; ++way) {
        for (int i = 0; i < 25; ++i)
            play.tick({.view_yaw = i < 10 ? s16{34} : s16{0}, .view_pitch = i < 10 ? s16(way % 3 * 20 - 20) : s16{0}});
        for (int i = 0; i < 8; ++i) {
            play.tick({.buttons = kButtonSquare});
            const Actor* shot = play.shot();
            const auto aim = aim_point(*play.world, 0);
            if (shot == nullptr || !aim) continue;
            const double off = beside(shot->pos, shot->vel, aim->point);
            worst = std::max(worst, off);
            ++shots;
            break;
        }
        for (int i = 0; i < 40; ++i) play.tick();
    }
    std::printf("%d shots, %.0f units off at most\n", shots, worst);
    SH_CHECK(shots >= 10);
    SH_CHECK(worst < 120.0);
}

SH_TEST(asking_for_the_aim_changes_nothing) {
    Play one(1), other(1);
    for (int i = 0; i < 300; ++i) {
        const PlayerInput in{.buttons = i % 40 < 3    ? kButtonSquare
                                        : i % 70 == 5 ? kButtonCross
                                                      : 0u,
                             .left_y = 127,
                             .view_yaw = 9};
        one.tick(in);
        other.tick(in);
        aim_point(other.world.operator*(), 0);
        free_way(*other.world, other.world->player(0).camera_pos, other.body().pos);
    }
    SH_CHECK(one.world->hash() == other.world->hash());
}

SH_TEST(a_jump_asked_for_before_landing_comes) {
    // The same jump with the button pressed again so many ticks before he lands.
    const auto jumps_after = [](int early) {
        Play play(1);
        const auto on_floor = [&] { return (play.body().contact_flags & kContactFloor) != 0; };
        play.tick({.buttons = kButtonCross});
        play.tick({.buttons = kButtonCross});
        int air = 2;
        while (!on_floor() || air < 6) play.tick(), ++air;
        Play again(1);
        again.tick({.buttons = kButtonCross});
        again.tick({.buttons = kButtonCross});
        for (int i = 2; i < air - early; ++i) again.tick();
        again.tick({.buttons = kButtonCross});
        const s32 floor = play.body().pos.y;
        s32 highest = floor;
        for (int i = 0; i < early + 14; ++i) {
            again.tick();
            if (i > early) highest = std::min(highest, again.body().pos.y);
        }
        return floor - highest > 60;
    };
    SH_CHECK(jumps_after(2));
    SH_CHECK(jumps_after(4));
    SH_CHECK(!jumps_after(9));
}

// Whichever way he stands: forward is into the picture, right is to its right.
SH_TEST(keys_mean_the_picture) {
    struct Case {
        const char* name;
        PlayerInput in;
        double right, ahead;
    };
    const Case cases[] = {{"forward", {.left_y = 127}, 0, 1},
                          {"back", {.left_y = -127}, 0, -1},
                          {"left", {.left_x = -127}, -1, 0},
                          {"right", {.left_x = 127}, 1, 0},
                          {"dodge left", {.buttons = kButtonL2}, -1, 0},
                          {"dodge right", {.buttons = kButtonR2}, 1, 0},
                          {"back and shoot", {.buttons = kButtonSquare, .left_y = -127}, 0, -1},
                          {"right and shoot", {.buttons = kButtonSquare, .left_x = 127}, 1, 0}};
    for (const s16 turn : {0, 60, -90, 120}) {
        for (const Case& c : cases) {
            Play play(1);
            for (int i = 0; i < 10; ++i) play.tick({.view_yaw = turn});
            for (int i = 0; i < 10; ++i) play.tick();
            const Vec3i before = play.body().pos;
            for (int i = 0; i < 9; ++i) play.tick(c.in);
            const Vec3i after = play.body().pos;
            const double yaw = play.world->player(0).camera_rot.y * 6.283185307 / 4096.0;
            const double x = after.x - before.x, z = after.z - before.z, way = std::max(std::hypot(x, z), 1.0);
            const double ahead = (x * std::sin(yaw) + z * std::cos(yaw)) / way,
                         right = (x * std::cos(yaw) - z * std::sin(yaw)) / way;
            const bool good = way > 100.0 && ahead * c.ahead + right * c.right > 0.7;
            if (!good)
                std::printf("%s, view turned by %d: %.0f units, %.2f to the right, %.2f ahead\n", c.name, turn * 10,
                            way, right, ahead);
            SH_CHECK(good);
        }
    }
}

// The bird of DESERT1: he runs into it and sits, it carries him where the picture looks, and backwards with a jump gets
// him off.
SH_TEST(on_the_back_of_the_bird) {
    Play play(1);
    Actor& bird = actors(*play.world).create("KFC");
    const EntityRef self = bird.self;
    const Vec3i start = play.body().pos;
    bird.level = play.body().level;
    bird.width = 400;
    bird.height = 800;
    bird.collision_kind = weapons::kKindBabe;
    bird.collision_mask = weapons::kKindPlayer;
    for (int i = 0; i < 30 && !play.body().mount; ++i) {  // only at full speed he jumps on
        play.world->actor(self)->pos = play.body().pos;
        play.tick({.left_y = 127});
    }
    SH_CHECK(play.body().mount == self);
    play.body().pos = start;  // room to run
    for (int i = 0; i < 20; ++i) play.tick({.view_yaw = i < 10 ? s16{60} : s16{0}});
    const Vec3i before = play.body().pos;
    for (int i = 0; i < 6; ++i) play.tick({.left_y = 127});
    const Vec3i after = play.body().pos;
    const double yaw = play.world->player(0).camera_rot.y * 6.283185307 / 4096.0;
    const double x = after.x - before.x, z = after.z - before.z, way = std::hypot(x, z);
    std::printf("%.0f units\n", way);
    SH_CHECK(way > 100.0);
    SH_CHECK(x * std::sin(yaw) + z * std::cos(yaw) > 0.9 * way);
    SH_CHECK(play.body().active_anim_set == 1);
    for (int i = 0; i < 4; ++i) play.tick({.buttons = i == 1 ? kButtonCross : 0u, .left_y = -127});
    SH_CHECK(!play.body().mount);
}

SH_TEST(a_somersault_has_a_key) {
    constexpr s32 kBackflip = 0x20;
    const auto flips = [](PlayerInput in) {
        Play play(1);
        for (int i = 0; i < 5; ++i) play.tick({.buttons = in.buttons & ~kButtonCross, .left_y = in.left_y});
        const Vec3i before = play.body().pos;
        bool flipped = false;
        for (int i = 0; i < 6; ++i) play.tick(in), flipped |= play.body().anim_id == kBackflip;
        return flipped && play.body().pos != before;
    };
    SH_CHECK(flips({.buttons = kButtonDown | kButtonCross}));
    SH_CHECK(!flips({.buttons = kButtonCross}));
    SH_CHECK(!flips({.buttons = kButtonCross, .left_y = -127}));  // a jump towards the camera
}

namespace {

// How far he comes in so many ticks: up, and to where the picture looks.
struct Way {
    double up, ahead, aside;
};
Way way_of(Play& play, const PlayerInput& in, int ticks) {
    const Vec3i before = play.body().pos;
    for (int i = 0; i < ticks; ++i) play.tick(in);
    const Vec3i after = play.body().pos;
    const double yaw = play.world->player(0).camera_rot.y * 6.283185307 / 4096.0;
    const double x = after.x - before.x, z = after.z - before.z;
    return {double(before.y - after.y), x * std::sin(yaw) + z * std::cos(yaw), x * std::cos(yaw) - z * std::sin(yaw)};
}

MovementMode mode_of(Play& play) { return static_cast<MovementMode>(play.world->player(0).movement_mode); }

}  // namespace

SH_TEST(the_jet_pack_goes_where_the_keys_say) {
    Play play(1);
    play.world->scripts().start(play.body().self, "jetpac", "OBJ");
    for (int i = 0; i < 20; ++i) play.tick();
    SH_CHECK(static_cast<bool>(play.body().jetpack));
    for (int i = 0; i < 8; ++i) play.tick({.buttons = kButtonCross});
    for (int i = 0; i < 2; ++i) play.tick();
    for (int i = 0; i < 40; ++i) play.tick({.buttons = kButtonUp | (i < 3 ? kButtonCross : 0u)});
    SH_CHECK(mode_of(play) == MovementMode::Jetpack);
    const auto show = [](const char* name, const Way& w) {
        std::printf("%-14s %5.0f up, %5.0f ahead, %5.0f aside\n", name, w.up, w.ahead, w.aside);
        return w;
    };
    const auto fly = [&](const char* name, const PlayerInput& in) {
        for (int i = 0; i < 25; ++i) play.tick();  // until the last way has ended
        return show(name, way_of(play, in, 20));
    };
    const Way still = fly("nothing", {});
    SH_CHECK(std::abs(still.up) < 30.0 && std::abs(still.ahead) < 30.0 && std::abs(still.aside) < 30.0);
    const Way up = fly("up", {.buttons = kButtonUp});
    SH_CHECK(up.up > 400.0 && std::abs(up.ahead) < 60.0);
    const Way jump = fly("jump", {.buttons = kButtonCross});  // the key of the ground does it as well
    SH_CHECK(jump.up > 400.0 && std::abs(jump.ahead) < 60.0);
    const Way ahead = fly("ahead", {.left_y = 127});
    SH_CHECK(ahead.ahead > 400.0 && std::abs(ahead.up) < 60.0);
    const Way back = fly("back", {.left_y = -127});
    SH_CHECK(back.ahead < -400.0 && std::abs(back.up) < 60.0);
    const Way both = fly("up and ahead", {.buttons = kButtonUp, .left_y = 127});
    SH_CHECK(both.up > 200.0 && both.ahead > 200.0);
    const Way right = fly("right", {.left_x = 127});
    SH_CHECK(right.aside > 400.0 && std::abs(right.up) < 60.0);
    const Way after = fly("up again", {.buttons = kButtonUp});  // not where he flew last
    SH_CHECK(after.up > 400.0 && std::abs(after.ahead) < 60.0);
    const Way down = fly("down", {.buttons = kButtonDown});
    SH_CHECK(down.up < -400.0 && std::abs(down.ahead) < 60.0);
    SH_CHECK(mode_of(play) == MovementMode::Jetpack);
}

SH_TEST(up_is_up_in_the_water) {
    constexpr int kDesert1 = 7;
    Play play(kDesert1);
    constexpr s32 kDeep = 1600;
    // Holds him at a place until the cells round it have come and he lies level.
    const auto put = [&](s32 x, s32 water, s32 z) {
        for (int i = 0; i < 30; ++i) {
            play.body().pos = {x, water + kDeep, z};
            play.body().vel = {};
            play.tick({.left_y = i > 5 ? s8{127} : s8{0}});
        }
        return mode_of(play) == MovementMode::UnderWater;
    };
    // Some deep and open place of the level.
    Vec3i place{};
    const Vec3i start = play.body().pos;
    for (s32 i = 0; i < 40 * 16 && place.x == 0; ++i) {
        const double angle = i % 16 * 6.283185307 / 16.0;
        const s32 x = start.x + static_cast<s32>(std::sin(angle) * (i / 16) * 1500),
                  z = start.z + static_cast<s32>(std::cos(angle) * (i / 16) * 1500);
        const s32 water = water_height(*play.world, x, z);
        if (water >= 0xFFFFFF || !put(x, water, z) || play.body().floor_y - water < kDeep + 1200) continue;
        if (way_of(play, {.left_y = 127}, 40).ahead > 500.0) place = {x, water, z};
    }
    if (place.x == 0) SH_SKIP("no deep water found");
    const auto dive_in = [&] { return put(place.x, place.y, place.z); };
    const auto swim = [&](const char* name, const PlayerInput& in, int ticks = 25) {
        for (int i = 0; i < 12; ++i) play.tick(in);  // he turns
        const Way w = way_of(play, in, ticks);
        std::printf("%-14s %5.0f up, %5.0f ahead, %5.0f aside\n", name, w.up, w.ahead, w.aside);
        return w;
    };
    SH_CHECK(dive_in() && swim("up", {.buttons = kButtonUp}).up > 300.0);
    SH_CHECK(dive_in() && swim("jump", {.buttons = kButtonCross}).up > 300.0);
    SH_CHECK(dive_in() && swim("down", {.buttons = kButtonDown}).up < -300.0);
    SH_CHECK(dive_in());
    const Way ahead = swim("ahead", {.left_y = 127});
    SH_CHECK(ahead.ahead > 200.0 && std::abs(ahead.up) < ahead.ahead * 0.35);
    SH_CHECK(dive_in());
    const Way rises = swim("up and ahead", {.buttons = kButtonUp, .left_y = 127});
    SH_CHECK(rises.up > 100.0 && rises.ahead > 100.0);
    SH_CHECK(dive_in());
    const Way sinks = swim("down and ahead", {.buttons = kButtonDown, .left_y = 127});
    SH_CHECK(sinks.up < -100.0 && sinks.ahead > 100.0);
    // Held at the surface he stays there; the key for down takes him below.
    SH_CHECK(dive_in());
    for (int i = 0; i < 200; ++i) play.tick({.buttons = kButtonUp});
    s32 highest = play.body().pos.y, lowest = highest;
    for (int i = 0; i < 90; ++i) {
        play.tick({.buttons = kButtonUp | (i % 2 == 0 ? kButtonCross : 0u)});
        highest = std::min(highest, play.body().pos.y);
        lowest = std::max(lowest, play.body().pos.y);
    }
    std::printf("at the surface between %d and %d below it\n", highest - play.body().water_y, lowest - play.body().water_y);
    SH_CHECK(lowest - highest < 150 && lowest - play.body().water_y < 700);
    SH_CHECK(swim("down from there", {.buttons = kButtonDown}, 40).up < -300.0);
}
