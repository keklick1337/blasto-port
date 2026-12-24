// Keyboard, mouse and controller as the buttons the menus of the original ask for.
#pragma once

#include "game/input.h"
#include "input/input.h"

#include <array>

namespace sh::draw2d {
class Canvas;
}

namespace blasto::app {

struct MenuInput {
    u32 held = 0;     // Button bits: Cross confirms, Triangle goes back, Start, Square removes
    u32 pressed = 0;  // went down since the last step
    // The pointer on the 512 x 240 canvas of the original.
    float x = -1.f, y = -1.f;
    bool pointer_moved = false;
    bool clicked = false;
    bool down = false;   // the button is still held
    bool touch = false;  // a finger: what it hits is known when it leaves, until then it may move the list
    int wheel = 0;  // steps up

    bool hit(u32 buttons) const { return (pressed & buttons) != 0; }
    bool over(float left, float top, float width, float height) const {
        return x >= left && y >= top && x < left + width && y < top + height;
    }
    // The next step of the same picture sees nothing new.
    void clear_edges() {
        pressed = 0;
        pointer_moved = clicked = false;
        wheel = 0;
    }
};

// A direction held for a while counts as pressed again and again.
class KeyRepeat {
public:
    // `delay` and `period` in steps.
    KeyRepeat(int delay, int period) : delay_(delay), period_(period) {}
    u32 update(u32 held, u32 pressed);

private:
    int delay_, period_, age_ = 0;
    u32 last_ = 0;
};

class MenuActions {
public:
    void add(sh::input::InputSystem& input);
    MenuInput read(const sh::input::Snapshot& snapshot, const sh::input::InputSystem& input,
                   const sh::draw2d::Canvas& canvas, float pixels_per_unit);

private:
    struct Entry {
        sh::input::ActionId id;
        u32 button;
    };
    std::array<Entry, 9> entries_{};
    sh::input::ActionId click_ = -1, wheel_up_ = -1, wheel_down_ = -1;
    float last_x_ = 0.f, last_y_ = 0.f;
};

}  // namespace blasto::app
