#include "app/screens/menu_input.h"

#include "render/draw2d/canvas.h"

namespace blasto::app {

u32 KeyRepeat::update(u32 held, u32 pressed) {
    if (held != last_ || held == 0) {
        last_ = held;
        age_ = 0;
        return pressed;
    }
    ++age_;
    return age_ >= delay_ && (age_ - delay_) % period_ == 0 ? held : pressed;
}

void MenuActions::add(sh::input::InputSystem& input) {
    const auto add = [&](const char* id, const char* label, const char* keys, const char* pad) {
        return input.add({.id = id, .label = label, .group = "Menus", .axis = false, .keys = keys, .pad = pad});
    };
    entries_ = {{
        {add("menu_up", "Up", "Up, W", "pad:dpup, pad:lefty-"), kButtonUp},
        {add("menu_down", "Down", "Down, S", "pad:dpdown, pad:lefty+"), kButtonDown},
        {add("menu_left", "Left", "Left, A", "pad:dpleft, pad:leftx-"), kButtonLeft},
        {add("menu_right", "Right", "Right, D", "pad:dpright, pad:leftx+"), kButtonRight},
        {add("menu_confirm", "Confirm", "Return, Space, Keypad Enter", "pad:a"), kButtonCross},
        {add("menu_back", "Back", "Escape, Backspace, Mouse3", "pad:y, pad:b"), kButtonTriangle},
        {add("menu_start", "Start", "", "pad:start"), kButtonStart},
        {add("menu_delete", "Remove", "Delete", "pad:x"), kButtonSquare},
        {add("menu_page", "Next page", "Tab", "pad:rightshoulder"), kButtonR1},
    }};
    click_ = add("menu_click", "Click", "Mouse1", "");
    wheel_up_ = add("menu_scroll_up", "Scroll up", "MouseWheelUp", "");
    wheel_down_ = add("menu_scroll_down", "Scroll down", "MouseWheelDown", "");
}

MenuInput MenuActions::read(const sh::input::Snapshot& snapshot, const sh::input::InputSystem& input,
                            const sh::draw2d::Canvas& canvas, float pixels_per_unit) {
    MenuInput in;
    for (const Entry& e : entries_) {
        const auto& state = snapshot[e.id];
        // A stick counts from half its way.
        if (state.down && state.value > 0.5f) in.held |= e.button;
        if (state.pressed) in.pressed |= e.button;
    }
    in.clicked = snapshot[click_].pressed;
    in.touch = input.uses_touch();
    in.down = snapshot[click_].down;
    in.wheel = (snapshot[wheel_up_].pressed ? 1 : 0) - (snapshot[wheel_down_].pressed ? 1 : 0);
    const float mx = input.mouse_x(), my = input.mouse_y();
    in.pointer_moved = mx != last_x_ || my != last_y_;
    last_x_ = mx;
    last_y_ = my;
    const auto at = canvas.to_units(mx * pixels_per_unit, my * pixels_per_unit);
    in.x = (at[0] - 160.f) * 1.6f + 256.f;
    in.y = at[1];
    return in;
}

}  // namespace blasto::app
