// Bindings and actions, driven by made-up SDL events (no window, no devices).
#include "framework/sh_test.h"

#include "engine/config/config.h"
#include "input/input.h"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>

#include <array>

using namespace sh::input;

namespace {

void key(InputSystem& in, SDL_Scancode code, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = code;
    e.key.down = down;
    in.handle(e);
}

}  // namespace

SH_TEST(bindings_read_back) {
    for (const char* text : {"W, Space", "Left Shift", "Mouse1, MouseWheelUp", "pad:a, pad:leftshoulder&pad:b",
                             "-A, +D, pad:leftx", "pad:righttrigger, pad:lefty-", "Keypad 5"}) {
        const auto parsed = parse_bindings(text);
        SH_CHECK(static_cast<bool>(parsed));
        if (parsed)
            SH_CHECK(to_string(parsed.value()) == text ||
                     parse_bindings(to_string(parsed.value())).value() == parsed.value());
    }
    SH_CHECK(!parse_bindings("NoSuchKey"));
    SH_CHECK(!parse_bindings("pad:nothing"));
}

SH_TEST(short_presses_reach_every_sampler_once) {
    InputSystem in;
    const ActionId jump = in.add({.id = "jump", .label = "Jump", .keys = "Space", .pad = "pad:a"});
    Sampler game(in), menu(in);
    (void)game.sample(0);
    (void)menu.sample(0);
    key(in, SDL_SCANCODE_SPACE, true);
    key(in, SDL_SCANCODE_SPACE, false);
    const Snapshot s = game.sample(0);
    SH_CHECK(s[jump].pressed && s[jump].released && s[jump].down && s[jump].value == 1.f);  // down for one sample
    SH_CHECK(!game.sample(0)[jump].pressed);
    SH_CHECK(menu.sample(0)[jump].pressed);
    SH_CHECK(!s[99].pressed);
}

SH_TEST(axes_capture_and_rebinding) {
    InputSystem in;
    const ActionId turn = in.add({.id = "turn", .label = "Turn", .axis = true, .keys = "-A, +D", .pad = "pad:leftx"});
    Sampler s(in);
    key(in, SDL_SCANCODE_A, true);
    SH_CHECK(s.sample(0)[turn].value == -1.f);
    key(in, SDL_SCANCODE_D, true);
    SH_CHECK(s.sample(0)[turn].value == 0.f);
    key(in, SDL_SCANCODE_A, false);
    SH_CHECK(s.sample(0)[turn].value == 1.f);
    in.set_keyboard_captured(true);
    SH_CHECK(s.sample(0)[turn].value == 0.f);
    in.set_keyboard_captured(false);
    SH_CHECK(static_cast<bool>(in.bind(turn, InputSystem::Column::Keys, "-Left, +Right")));
    SH_CHECK(s.sample(0)[turn].value == 0.f);
    SH_CHECK(in.prompt(turn, 0) == "Left / Right");
}

SH_TEST(bindings_live_in_the_config) {
    InputSystem in;
    const ActionId fire = in.add({.id = "fire", .label = "Fire", .keys = "Mouse1", .pad = "pad:x"});
    sh::config::Config config;
    config.load_text("bind_fire = Left Ctrl | pad:y\n");
    in.load_bindings(config);
    SH_CHECK(in.prompt(fire, 0) == "Left Ctrl");
    SH_CHECK(static_cast<bool>(config.set("bind_fire", "F | pad:y")));
    SH_CHECK(in.prompt(fire, 0) == "F");
    SH_CHECK(static_cast<bool>(in.bind(fire, InputSystem::Column::Keys, "G")));
    SH_CHECK(config.find("bind_fire")->text().starts_with("G"));
}

// Controllers made by SDL itself, so the test needs no device.
SH_TEST(controllers_go_to_their_players) {
    InputSystem in;
    const ActionId jump = in.add({.id = "jump", .label = "Jump", .keys = "Space", .pad = "pad:a"});
    if (!in.start({})) return;
    const int real = in.pad_count();
    if (real > 0) return;  // somebody plays on this machine: the numbers below would be others
    std::array<SDL_JoystickID, 2> ids{};
    std::array<SDL_Joystick*, 2> sticks{};
    const auto attach = [&](std::size_t n) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        ids[n] = SDL_AttachVirtualJoystick(&desc);
        sticks[n] = SDL_OpenJoystick(ids[n]);
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_ADDED;
        e.gdevice.which = ids[n];
        in.handle(e);
    };
    const auto press = [&](std::size_t n, bool down) {
        SDL_SetJoystickVirtualButton(sticks[n], SDL_GAMEPAD_BUTTON_SOUTH, down);
        SDL_UpdateJoysticks();
        SDL_UpdateGamepads();
        SDL_Event e{};
        e.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.which = ids[n];
        e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
        e.gbutton.down = down;
        in.handle(e);
    };
    const auto who = [&] {
        int players = 0;
        for (int p = 0; p < in.players(); ++p) {
            Sampler s(in);
            players |= s.sample(p)[jump].down ? 1 << p : 0;
        }
        return players;
    };
    attach(0);
    SH_CHECK(in.pad_count() == 1);
    press(0, true);
    SH_CHECK(who() == 1);  // alone: every controller is his
    in.set_players(2);
    SH_CHECK(who() == 2);  // the first has the keyboard, so the only controller is the second player's
    key(in, SDL_SCANCODE_SPACE, true);
    SH_CHECK(who() == 3);
    key(in, SDL_SCANCODE_SPACE, false);
    press(0, false);
    attach(1);
    press(0, true);
    SH_CHECK(who() == 1);  // enough for both: in order
    press(0, false);
    press(1, true);
    SH_CHECK(who() == 2);
    for (std::size_t n = 0; n < 2; ++n) {
        SDL_CloseJoystick(sticks[n]);
        SDL_DetachVirtualJoystick(ids[n]);
    }
}
