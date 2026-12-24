#include "app/screens/controls.h"

#include <algorithm>
#include <cmath>

namespace blasto::app {

namespace {

constexpr const char* kMoving = "Moving";

}  // namespace

void GameActions::add(sh::input::InputSystem& input) {
    input_ = &input;
    const auto axis = [&](const char* id, const char* label, const char* group, const char* keys, const char* pad) {
        return input.add({.id = id, .label = label, .group = group, .axis = true, .keys = keys, .pad = pad});
    };
    const auto button = [&](const char* id, const char* label, const char* group, const char* keys, const char* pad) {
        return input.add({.id = id, .label = label, .group = group, .axis = false, .keys = keys, .pad = pad});
    };
    move_x = axis("move_x", "Move left, right", kMoving, "-A, +D, -Left, +Right", "pad:leftx");
    move_y = axis("move_y", "Move back, forward", kMoving, "-S, +W, -Down, +Up", "-pad:lefty");
    look_x = axis("look_x", "Look left, right", "Looking", "", "pad:rightx");
    look_y = axis("look_y", "Look down, up", "Looking", "", "-pad:righty");
    const auto set = [&](PadAction a, sh::input::ActionId id) { buttons[static_cast<std::size_t>(a)] = id; };
    set(PadAction::Jump, button("jump", "Jump", kMoving, "Space", "pad:a"));
    set(PadAction::DodgeLeft, button("dodge_left", "Dodge left", kMoving, "Q", "pad:lefttrigger"));
    set(PadAction::DodgeRight, button("dodge_right", "Dodge right", kMoving, "E", "pad:righttrigger"));
    set(PadAction::Walk, button("walk", "Walk, hover", kMoving, "Left Shift", "pad:rightshoulder"));
    set(PadAction::Shoot, button("shoot", "Shoot", "Fighting", "Mouse1", "pad:x"));
    set(PadAction::Special, button("special", "Special weapon", "Fighting", "R, Mouse3", "pad:b"));
    set(PadAction::Camera, button("camera", "Camera, sniper view", "Looking", "Mouse2, C", "pad:leftshoulder"));
    set(PadAction::Press, button("press", "Press a button", "Fighting", "F", "pad:y"));
    somersault = button("somersault", "Somersault back", kMoving, "X, Space&Left Ctrl", "pad:rightstick");
    // They share their buttons with what these do on the ground.
    rise = button("float_up", "Swim up, fly up", kAfloatGroup.data(), "Space", "pad:a");
    dive = button("float_down", "Dive, sink", kAfloatGroup.data(), "Left Ctrl", "pad:rightshoulder");
    map = button("map", "Map", "Game", "Tab, M", "pad:back");
    pause = button("pause", "Pause", "Game", "Escape, P", "pad:start");
    pad_directions = {button("pad_up", "Pad up", "Pad", "", "pad:dpup"), button("pad_right", "Pad right", "Pad", "", "pad:dpright"),
                      button("pad_down", "Pad down", "Pad", "", "pad:dpdown"), button("pad_left", "Pad left", "Pad", "", "pad:dpleft")};
}

PlayerInput GameActions::read(const sh::input::Snapshot& snapshot) const {
    const auto stick = [&](sh::input::ActionId id) {
        return static_cast<s8>(std::lround(std::clamp(snapshot[id].value, -1.f, 1.f) * 127.f));
    };
    PlayerInput in;
    in.left_x = stick(move_x);
    in.left_y = stick(move_y);
    in.right_x = stick(look_x);
    in.right_y = stick(look_y);
    const auto press = [&](sh::input::ActionId id, u32 bit) {
        if (snapshot[id].down) in.buttons |= bit;
    };
    for (std::size_t i = 0; i < buttons.size(); ++i) press(buttons[i], kPadActionButtons[i]);
    constexpr u32 kDirections[4] = {kButtonUp, kButtonRight, kButtonDown, kButtonLeft};
    for (std::size_t i = 0; i < 4; ++i) press(pad_directions[i], kDirections[i]);
    press(somersault, kButtonDown | kButtonCross);
    press(map, kButtonSelect);
    press(pause, kButtonStart);
    return in;
}

PlayerInput GameActions::read_gallery(const sh::input::Snapshot& snapshot) const {
    PlayerInput in = read(snapshot);
    if ((in.buttons & kButtonL2) != 0) in.buttons |= kButtonL1;
    if ((in.buttons & kButtonR2) != 0) in.buttons |= kButtonR1;
    if (snapshot[move_x].value < -0.5f) in.buttons |= kButtonLeft;
    if (snapshot[move_x].value > 0.5f) in.buttons |= kButtonRight;
    in.left_x = in.left_y = 0;
    return in;
}

u32 GameActions::pressed(const sh::input::Snapshot& snapshot) const {
    u32 bits = 0;
    const auto add = [&](sh::input::ActionId id, u32 bit) {
        if (snapshot[id].pressed) bits |= bit;
    };
    for (std::size_t i = 0; i < buttons.size(); ++i) add(buttons[i], kPadActionButtons[i]);
    add(somersault, kButtonCross);
    add(map, kButtonSelect);
    add(pause, kButtonStart);
    return bits;
}

void GameActions::turn(const sh::input::Snapshot& snapshot, double seconds, View& view) const {
    constexpr float kUnitsPerPixel = 0.0022f * 4096.f / 6.2831853f;
    constexpr float kStickSpeed = 2340.f;  // units a second: 205 degrees
    const auto stick = [&](sh::input::ActionId id) {
        const float v = std::clamp(snapshot[id].value, -1.f, 1.f);
        return v * std::abs(v) * kStickSpeed * view.stick * static_cast<float>(seconds);  // slow near the middle
    };
    // A finger over the whole height of the screen.
    constexpr float kFingerTurn = 200.f / 360.f * 4096.f, kFingerPitch = kFingerTurn * 0.7f;
    view.yaw += snapshot.mouse_dx * kUnitsPerPixel * view.mouse + stick(look_x) +
                snapshot.touch_dx * kFingerTurn * view.finger;
    view.pitch -= (snapshot.mouse_dy * kUnitsPerPixel * view.mouse + snapshot.touch_dy * kFingerPitch * view.finger) *
                  (view.invert ? -1.f : 1.f);
    view.pitch += stick(look_y) * 0.6f * (view.invert_stick ? -1.f : 1.f);
}

bool GameActions::may_share(const sh::input::ActionInfo& one, const sh::input::ActionInfo& other) {
    return !one.axis && !other.axis &&
           ((one.group == kMoving && other.group == kAfloatGroup) || (one.group == kAfloatGroup && other.group == kMoving));
}

bool GameActions::one_button_for(sh::input::ActionId a, sh::input::ActionId b) const {
    using Column = sh::input::InputSystem::Column;
    for (const Column column : {Column::Keys, Column::Pad})
        for (const auto& mine : input_->bindings(a, column))
            for (const auto& other : input_->bindings(b, column))
                if (mine.first == other.first && mine.second == other.second) return true;
    return false;
}

PlayerInput GameActions::read_modern(const sh::input::Snapshot& snapshot, View& view, bool afloat) const {
    PlayerInput in = read(snapshot);
    const auto whole = [](float& value) {
        const float units = std::clamp(std::trunc(value), -2000.f, 2000.f);
        value = std::abs(value) > 2000.f ? 0.f : value - units;
        return static_cast<s16>(units);
    };
    in.has_view = kViewFree | (view.exact_aim ? kViewExactAim : 0);
    in.view_yaw = whole(view.yaw);
    in.view_pitch = whole(view.pitch);
    in.right_x = in.right_y = 0;
    // The pad's cross walks like the stick.
    const auto down = [&](int i) { return snapshot[pad_directions[static_cast<std::size_t>(i)]].down; };
    if (down(0) || down(2)) in.left_y = down(0) ? 127 : -127;
    if (down(1) || down(3)) in.left_x = down(1) ? 127 : -127;
    in.buttons &= ~static_cast<u32>(kButtonUp | kButtonRight | kButtonDown | kButtonLeft);
    if (!afloat) {
        if (snapshot[somersault].down) in.buttons |= kButtonDown;
        return in;
    }
    // What the button does on the ground is not meant here.
    for (const sh::input::ActionId id : {rise, dive}) {
        if (!snapshot[id].down) continue;
        for (std::size_t i = 0; i < buttons.size(); ++i)
            if (one_button_for(id, buttons[i])) in.buttons &= ~kPadActionButtons[i];
    }
    if (snapshot[somersault].down && !snapshot[buttons[static_cast<std::size_t>(PadAction::Jump)]].down)
        in.buttons &= ~static_cast<u32>(kButtonCross);
    if (snapshot[rise].down) in.buttons |= kButtonUp;
    if (snapshot[dive].down) in.buttons |= kButtonDown;
    return in;
}

}  // namespace blasto::app
