#include "app/touch/play_controls.h"
#include "input/input.h"
#include "input/touch/touch_gestures.h"
#include "input/touch/touch_icons.h"
#include "input/touch/touch_layout.h"
#include "input/touch/touch_sprites.h"
#include "sh_test.h"

#include <SDL3/SDL.h>

#include <array>
#include <cmath>
#include <string>

using namespace sh::input::touch;
namespace input = sh::input;

namespace {

constexpr std::array<ControlInfo, 3> kTable = {{
    {"stick", {.15f, .7f, .4f}, true},
    {"fire", {.9f, .7f, .24f}},
    {"jump", {.8f, .85f, .2f}},
}};
constexpr Area kPhone{100.f, 0.f, 2200.f, 1080.f};

bool near(float a, float b, float slack = .0011f) { return std::fabs(a - b) <= slack; }

}  // namespace

SH_TEST(layout_text_has_only_what_was_moved) {
    Layout layout(kTable);
    SH_CHECK(layout.text().empty());
    layout.move(1, {.5f, .25f, .2f});
    SH_CHECK(layout.text() == "fire:.5,.25,.2");
    Layout again(kTable);
    SH_CHECK(again.read(layout.text()));
    SH_CHECK(near(again[1].x, .5f) && near(again[1].y, .25f) && near(again[1].size, .2f));
    SH_CHECK(again[0] == kTable[0].place && again[2] == kTable[2].place);
}

SH_TEST(layout_text_that_is_broken_changes_nothing) {
    Layout layout(kTable);
    for (const char* text :
         {"fire:1,2", "fire:.5,.5,.2,.1", "other:.5,.5,.2", "fire", "fire:a,.5,.2", "fire:nan,.5,.2", ":::;;,"}) {
        SH_CHECK(!layout.read(text));
        for (std::size_t i = 0; i < kTable.size(); ++i) SH_CHECK(layout[i] == kTable[i].place);
    }
    SH_CHECK(!layout.read("junk; jump:.5,.5,.2"));
    SH_CHECK(near(layout[2].x, .5f));
}

SH_TEST(layout_keeps_controls_on_the_screen) {
    Layout layout(kTable);
    layout.move(1, {1.7f, -.2f, 9.f});
    SH_CHECK(layout[1].x == 1.f && layout[1].y == 0.f && near(layout[1].size, .48f));
    layout.move(1, {.5f, .5f, 0.f});
    SH_CHECK(near(layout[1].size, .12f));
}

SH_TEST(layout_hits_the_nearest) {
    const Layout layout(kTable);
    const Circle fire = circle_of(layout[1], kPhone, 1.f), jump = circle_of(layout[2], kPhone, 1.f);
    SH_CHECK(near(fire.x, 100.f + .9f * 2200.f) && near(fire.r, .12f * 1080.f));
    SH_CHECK(layout.hit(kPhone, 1.f, 7u, {fire.x, fire.y}, 10.f) == 1u);
    SH_CHECK(layout.hit(kPhone, 1.f, 7u, {jump.x - jump.r - 5.f, jump.y}, 10.f) == 2u);
    SH_CHECK(!layout.hit(kPhone, 1.f, 7u, {jump.x - jump.r - 15.f, jump.y}, 10.f));
    SH_CHECK(!layout.hit(kPhone, 1.f, 4u, {fire.x, fire.y}, 10.f));  // it does not show
    const Circle stick = circle_of(layout[0], kPhone, 1.f);
    SH_CHECK(!layout.hit(kPhone, 1.f, 7u, {stick.x, stick.y}, 10.f));  // a zone, not a button
}

// None may lie on another one, on the widest phone and on an old tablet.
SH_TEST(the_games_controls_do_not_overlap) {
    const auto table = blasto::app::touch_control_table();
    const Layout layout(table);
    for (const Area area : {Area{0, 0, 2400, 1080}, Area{0, 0, 1920, 1080}, Area{0, 0, 2048, 1536}}) {
        for (std::size_t i = 0; i < table.size(); ++i) {
            const Circle a = circle_of(layout[i], area, 1.f);
            SH_CHECK(a.x - a.r >= area.x && a.x + a.r <= area.w && a.y - a.r >= 0.f && a.y + a.r <= area.h);
            for (std::size_t j = i + 1; j < table.size(); ++j) {
                const Circle b = circle_of(layout[j], area, 1.f);
                SH_CHECK(std::hypot(a.x - b.x, a.y - b.y) >= a.r + b.r);
            }
        }
    }
}

SH_TEST(stick_grows_from_its_dead_middle) {
    SH_CHECK(stick_push(10.f, 5.f, 100.f, .16f).x == 0.f);
    const Push a = stick_push(17.f, 0.f, 100.f, .16f), b = stick_push(0.f, -100.f, 100.f, .16f),
               c = stick_push(300.f, 300.f, 100.f, .16f);
    SH_CHECK(a.x > 0.f && a.x < .03f && a.y == 0.f);
    SH_CHECK(near(b.y, -1.f) && b.x == 0.f);
    SH_CHECK(near(std::hypot(c.x, c.y), 1.f) && near(c.x, c.y));
}

SH_TEST(stick_follows_a_finger_that_goes_far) {
    const Point there = follow_finger({100.f, 100.f}, {200.f, 100.f}, 150.f);
    SH_CHECK(there.x == 100.f);
    const Point moved = follow_finger({100.f, 100.f}, {400.f, 100.f}, 150.f);
    SH_CHECK(near(moved.x, 250.f, .01f) && near(moved.y, 100.f));
}

SH_TEST(controls_do_not_flicker) {
    Visibility v(2);
    v.update(1u, 1u, .02f);
    SH_CHECK(v.visible() == 0u);
    for (int i = 0; i < 20; ++i) v.update(3u, 1u, .02f);
    SH_CHECK(v.visible() == 3u && v.opacity(0) == 1.f);
    v.update(0u, 1u, .02f);
    SH_CHECK(v.visible() == 1u);  // the first one lingers
    for (int i = 0; i < 30; ++i) v.update(0u, 1u, .02f);
    SH_CHECK(v.visible() == 0u && v.opacity(0) == 0.f && v.opacity(1) == 0.f);
}

SH_TEST(every_icon_can_be_drawn) {
    using namespace blasto::app;
    const auto check = [](std::string_view svg) {
        const auto icon = parse_svg_icon(svg);
        SH_CHECK(static_cast<bool>(icon));
        if (!icon) return;
        const Mask mask = icon_mask(icon.value(), 60.f);
        std::size_t covered = 0;
        for (const auto a : mask.alpha) covered += a > 128;
        SH_CHECK(covered > 200 && covered < 2600);
    };
    for (std::size_t i = 0; i < kTouchControls; ++i)
        for (const auto moves :
             {PlaySituation::Moves::Ground, PlaySituation::Moves::Water, PlaySituation::Moves::Jetpack})
            check(icon_of(static_cast<TouchControl>(i), moves));
    for (const auto sign : {TouchSign::Back, TouchSign::Skip, TouchSign::Done, TouchSign::Reset}) check(icon_of(sign));
}

SH_TEST(a_touch_is_an_action) {
    input::InputSystem in;
    const auto jump = in.add({.id = "jump", .label = "Jump", .keys = "Space"});
    const auto turn = in.add({.id = "turn", .label = "Turn", .axis = true, .keys = "-A, +D"});
    input::Sampler ticks(in);
    (void)ticks.sample(0);
    SH_CHECK(!in.uses_touch());
    // Down and up between two ticks: seen all the same.
    in.touch_action(jump, 1.f);
    in.touch_action(jump, 0.f);
    in.touch_action(turn, -.7f);
    in.touch_motion(.1f, -.2f);
    auto s = ticks.sample(0);
    SH_CHECK(s[jump].pressed && s[jump].down && near(s[turn].value, -.7f) && in.uses_touch());
    SH_CHECK(near(s.touch_dx, .1f) && near(s.touch_dy, -.2f) && s.mouse_dx == 0.f);
    in.release_touch();
    s = ticks.sample(0);
    SH_CHECK(!s[jump].down && s[turn].value == 0.f && s.touch_dx == 0.f);
}

SH_TEST(keys_take_over_from_the_screen_but_the_back_key_does_not) {
    input::InputSystem in;
    in.touch_motion(0.f, 0.f);
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.down = true;
    e.key.scancode = SDL_SCANCODE_ESCAPE;
    in.handle(e);
    SH_CHECK(in.uses_touch());
    e.key.scancode = SDL_SCANCODE_W;
    in.handle(e);
    SH_CHECK(!in.uses_touch());
}

SH_TEST(a_finger_in_a_menu_is_the_pointer) {
    input::InputSystem in;
    const auto click = in.add({.id = "click", .label = "Click", .keys = "Mouse1"});
    input::Sampler ticks(in);
    (void)ticks.sample(0);
    in.touch_pointer(30.f, 40.f, true);
    auto s = ticks.sample(0);
    SH_CHECK(s[click].pressed && s[click].down && in.mouse_x() == 30.f && in.mouse_y() == 40.f);
    in.release_touch();
    SH_CHECK(!ticks.sample(0)[click].down);
    // While the mouse stands for a finger its own events are nothing.
    in.set_mouse_is_finger(true);
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.button = 1;
    e.button.down = true;
    in.handle(e);
    SH_CHECK(!ticks.sample(0)[click].down);
}
