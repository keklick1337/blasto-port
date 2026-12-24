// Plays a level with a player who turns his view and records what each picture shows, at any frame rate.
#pragma once

#include "disc_world.h"
#include "engine/loop/tick_clock.h"
#include "game/actors/draw_state.h"
#include "game/player/free_view.h"
#include "game/player/player_system.h"
#include "view/scene.h"
#include "view/world/eye_track.h"

#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace blasto::test {

struct Hand {
    PlayerInput input;             // buttons and left stick
    float yaw = 0.f, pitch = 0.f;  // turn of the view, units a second
};

struct Shot {
    double time = 0.0;
    s32 tick = 0;
    view::Camera camera;
    view::Vec3 body;  // the player's middle, in the world
    view::ScreenPoint on_screen;
    bool seen = false;
    bool turns = false, cut = false;  // the eye follows the hand
    float simulated_yaw = 0.f;        // of the last tick
};

struct Film {
    std::unique_ptr<World> world;
    view::EyeTrack eye;
    ActorDrawList actors;
    view::Look waiting;
    view::Vec3 body_before, body_now;
    int body_ticks = 0;  // since it is to be seen: he blinks after a hit
    sh::loop::TickClock clock{30.0};
    double time = 0.0;
    int slot = 0;

    explicit Film(int level, int view_slot = 0) : world(std::make_unique<World>(disc_source())), slot(view_slot) {
        levels(*world).begin_level(level);
        world->on_phase(Phase::Picture, [this](World& w) {
            eye.tick(w, slot);
            actors.capture(w, slot);
            const DrawnActor* body = actors.find(w.player(slot).actor);
            body_ticks = body != nullptr ? body_ticks + 1 : 0;
            if (body == nullptr) return;
            const auto place = [](const Transform& t) {
                return view::Vec3{t.translation[0], t.translation[1], t.translation[2]};
            };
            body_before = place(body->before);
            body_now = place(body->now);
        });
    }

    Actor& player() { return *world->actor(world->player(slot).actor); }

    void ticks(int count, const PlayerInput& in = {}) {
        TickInput input;
        input.players[static_cast<std::size_t>(slot)] = in;
        for (int i = 0; i < count; ++i) world->tick(input);
    }

    Shot picture(double fps, const Hand& hand) {
        const double seconds = 1.0 / fps;
        time += seconds;
        const bool turns = world->player(slot).controls_locked == 0 && world->game().paused == 0;
        waiting.yaw = turns ? waiting.yaw + hand.yaw * static_cast<float>(seconds) : 0.f;
        waiting.pitch = turns ? waiting.pitch + hand.pitch * static_cast<float>(seconds) : 0.f;
        for (int n = clock.advance(seconds); n > 0; --n) {
            PlayerInput in = hand.input;
            const auto whole = [](float& v) {
                const float units = std::trunc(v);
                v -= units;
                return static_cast<s16>(units);
            };
            in.has_view = kViewFree | kViewExactAim;
            in.view_yaw = whole(waiting.yaw);
            in.view_pitch = whole(waiting.pitch);
            ticks(1, in);
        }
        Shot shot;
        shot.time = time;
        shot.tick = world->game().frame;
        const auto walls = [this](const view::Vec3& from, const view::Vec3& to) {
            const auto point = [](const view::Vec3& v) {
                return Vec3i{static_cast<s32>(v.x), static_cast<s32>(v.y), static_cast<s32>(v.z)};
            };
            return static_cast<float>(free_way(*world, point(from), point(to))) / 4096.f;
        };
        shot.camera = eye.at({.alpha = clock.alpha(), .seconds = seconds, .since_tick = waiting}, walls);
        shot.seen = body_ticks > 2;
        shot.body = view::lerp(body_before, body_now, clock.alpha());
        view::Scene scene;
        scene.begin({}, shot.camera, 16.f / 9.f);
        const view::Vec3 seen = scene.to_eye(shot.body);
        shot.on_screen = {256.f + seen.x * shot.camera.projection / seen.z,
                          120.f + seen.y * shot.camera.projection / seen.z, seen.z};
        shot.turns = turns && eye.turns();
        shot.cut = eye.cut();
        shot.simulated_yaw = eye.simulated().angles.y;
        return shot;
    }
};

inline float size_of(const view::Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

}  // namespace blasto::test
