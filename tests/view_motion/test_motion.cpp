#include "film.h"
#include "framework/sh_test.h"
#include "view/world/world_view.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace blasto;
using namespace blasto::test;

namespace {

// Runs about, turns, jumps, shoots, looks: another thing every second.
Hand wanderer(int second) {
    constexpr std::array<float, 7> kYaw{0.f, 900.f, -350.f, 0.f, -2000.f, 120.f, 500.f};
    constexpr std::array<float, 5> kPitch{0.f, -200.f, 260.f, 0.f, -90.f};
    Hand hand;
    hand.yaw = kYaw[static_cast<std::size_t>(second) % kYaw.size()];
    hand.pitch = kPitch[static_cast<std::size_t>(second) % kPitch.size()];
    if (second % 6 != 5) hand.input.left_y = 127;
    if (second % 4 == 1) hand.input.left_x = 90;
    if (second % 5 == 2) hand.input.buttons |= kButtonCross;
    if (second % 9 == 4) hand.input.buttons |= kButtonSquare;
    if (second % 11 == 7) hand.input.buttons |= kButtonL1;
    return hand;
}

float size_between(const view::ScreenPoint& a, const view::ScreenPoint& b) { return std::hypot(b.x - a.x, b.y - a.y); }
float turn_between(const Shot& a, const Shot& b) {
    return view::lerp_angle(0.f, b.camera.angles.y - a.camera.angles.y, 1.f);
}

struct Faults {
    int pictures = 0, cuts = 0, eye = 0, screen = 0, turn = 0;
};

// A step that is much larger than the one before and the one after it is a jump: every tick lasts two pictures at
// least, so what the simulation does fast is fast for more than one of them.
Faults watch(int level, double fps, int seconds, bool loud) {
    Film film(level);
    film.ticks(230, PlayerInput{.has_view = kViewFree});
    std::array<Shot, 4> last{film.picture(fps, {}), film.picture(fps, {}), film.picture(fps, {}),
                             film.picture(fps, {})};
    Faults faults;
    int since_cut = 0;
    for (int i = 0; i < seconds * static_cast<int>(fps); ++i) {
        const Hand hand = wanderer(static_cast<int>(i / fps));
        const Shot shot = film.picture(fps, hand);
        last = {last[1], last[2], last[3], shot};
        ++faults.pictures;
        since_cut = shot.cut ? 0 : since_cut + 1;
        if (shot.cut && last[2].tick != shot.tick) ++faults.cuts;
        const bool put_elsewhere = size_of(last[2].body - last[1].body) > 1000.f;  // he begins again after a death
        if (since_cut < 5 || put_elsewhere) continue;
        const float eye = size_of(last[2].camera.pos - last[1].camera.pos);
        const float eyes = std::max(size_of(last[1].camera.pos - last[0].camera.pos),
                                    size_of(last[3].camera.pos - last[2].camera.pos));
        const float screen = size_between(last[1].on_screen, last[2].on_screen);
        const float screens = std::max(size_between(last[0].on_screen, last[1].on_screen),
                                       size_between(last[2].on_screen, last[3].on_screen));
        const bool bad_eye = eye > 2.f * eyes + 6.f,
                   bad_screen = last[0].seen && last[3].seen && screen > 2.f * screens + 1.f;
        const float turn = turn_between(last[2], last[3]), wanted = hand.yaw / static_cast<float>(fps);
        const bool bad_turn = last[1].turns && last[3].turns && last[0].turns && i % static_cast<int>(fps) > 8 &&
                              std::abs(turn - turn_between(last[1], last[2])) > 0.05f &&
                              std::abs(turn - wanted) > 0.7f + 0.1f * std::abs(wanted);
        faults.eye += bad_eye;
        faults.screen += bad_screen;
        faults.turn += bad_turn;
        if (loud && (bad_eye || bad_screen || bad_turn))
            std::printf(
                "  %5.2fs t%d %s%s%s eye %.1f (%.1f) screen %.2f (%.2f) turn %.2f (%.2f) mode %d body %.0f %.0f %.0f "
                "health %d\n",
                i / fps, shot.tick, bad_eye ? "EYE " : "", bad_screen ? "SCREEN " : "", bad_turn ? "TURN " : "", eye,
                eyes, screen, screens, turn, wanted, film.world->player(0).movement_mode, shot.body.x, shot.body.y,
                shot.body.z, film.player().health);
    }
    return faults;
}

}  // namespace

// The main levels, on foot, in water, under water. What is left: the eye draws near when something stands in its way.
SH_TEST(pictures_move_evenly) {
    const bool loud = std::getenv("BL_LOUD") != nullptr;
    for (const int level : {0, 1, 2, 7, 8, 9, 12, 14, 15, 17, 21, 23, 24, 29, 34}) {
        for (const double fps : {60.0, 144.0, 240.0}) {
            const Faults f = watch(level, fps, 40, loud);
            std::printf("%2d %3.0f: %d pictures, %d cuts; steps out of line: eye %d, on the screen %d, turn %d\n",
                        level, fps, f.pictures, f.cuts, f.eye, f.screen, f.turn);
            SH_CHECK(f.eye <= 1);
            SH_CHECK(f.screen <= 2);
            if (level != 2) SH_CHECK(f.turn == 0);  // there the floor turns with him
        }
    }
}

// Exactly what the hand did, in every picture, whatever the ticks do.
SH_TEST(view_turns_with_the_hand) {
    for (const double fps : {60.0, 75.0, 144.0, 240.0}) {
        Film film(1);
        film.ticks(230, PlayerInput{.has_view = kViewFree});
        Hand hand;
        hand.yaw = 700.f;
        Shot last = film.picture(fps, {});
        float worst = 0.f;
        for (int i = 0; i < 4 * static_cast<int>(fps); ++i) {
            const Shot shot = film.picture(fps, hand);
            worst = std::max(worst, std::abs(turn_between(last, shot) - hand.yaw / static_cast<float>(fps)));
            last = shot;
        }
        std::printf("%3.0f: %.4f units off at most\n", fps, worst);
        SH_CHECK(worst < 0.01f);
    }
}

// The conveyors scroll by 1/64 of a texture in a tick, around its edge; the screens with Bosc show the eight pictures of
// one texture in turn, a quarter or a half further each time.
SH_TEST(textures_scroll_softly_and_pictures_change_at_once) {
    const std::array<float, 3> at{10.f, 40.f, 63.f}, on{11.f, 41.f, 64.f};
    const auto half = view::texture_between(at, on, 64.f, 0.5f);
    SH_CHECK(half[0] == 10.5f && half[1] == 40.5f && half[2] == 63.5f);
    const auto around = view::texture_between({63.f, 62.f, 61.f}, {0.f, 63.f, 62.f}, 64.f, 0.5f);
    SH_CHECK(around[0] == -0.5f && around[1] == 62.5f && around[2] == 61.5f);
    for (const float jump : {64.f, 128.f, -192.f, 32.f}) {
        const std::array<float, 3> before{0.f, 63.f, 63.f}, now{jump, 63.f + jump, 63.f + jump};
        for (const float alpha : {0.f, 0.3f, 1.f}) SH_CHECK(view::texture_between(before, now, 256.f, alpha) == now);
    }
}
