#pragma once

#include "game/state/types.h"

#include <array>

namespace blasto {

constexpr int kMaxPlayers = 4;

// Buttons as the original's routines and scripts test them (PlayerState::buttons). The names say what they do with the
// default controls; the program's input module maps keys, mouse and pads to them.
enum Button : u32 {
    kButtonL2 = 0x0001,
    kButtonR2 = 0x0002,
    kButtonL1 = 0x0004,
    kButtonR1 = 0x0008,
    kButtonTriangle = 0x0010,
    kButtonCircle = 0x0020,
    kButtonCross = 0x0040,
    kButtonSquare = 0x0080,
    kButtonSelect = 0x0100,
    kButtonL3 = 0x0200,
    kButtonR3 = 0x0400,
    kButtonStart = 0x0800,
    kButtonUp = 0x1000,
    kButtonRight = 0x2000,
    kButtonDown = 0x4000,
    kButtonLeft = 0x8000,
};

// What a player chose in a menu that his program shows (src/game/hud/menus.h).
enum class MenuRequest : u8 {
    None,
    Resume,
    Continue,     // one of the continues
    GiveUp,       // the game ends
    ReturnToHub,  // back to Bosc's fortress
    CloseMap,
    HealthDisplay,  // options that change the game; value: 1 = the bar stays
    Talkativeness,  // 0..10
    InvertSwim,     // 1 = up and down are swapped while swimming and flying
};

enum ViewBit : u8 {
    kViewFree = 1,
    kViewExactAim = 2,  // shots go where the crosshair is; without it the original looks for a target near by
};

// What one player does in one tick. This and nothing else comes from outside: a recording of it replays the game.
struct PlayerInput {
    u32 buttons = 0;  // Button bits held
    s8 left_x = 0;    // -127 .. 127, right is positive
    s8 left_y = 0;    // up is positive
    s8 right_x = 0;
    s8 right_y = 0;
    // Modern controls (src/game/player/modern_controls.cpp), used when `has_view` is not 0: how far the view turned since
    // the last tick, 4096 = full turn, to the right and up; the left stick says where to go as seen from it.
    u8 has_view = 0;  // ViewBit
    s16 view_yaw = 0;
    s16 view_pitch = 0;
    MenuRequest request = MenuRequest::None;
    s16 request_value = 0;

    template <class Io>
    void sync(Io& io) {
        io.sync(buttons);
        io.sync(left_x);
        io.sync(left_y);
        io.sync(right_x);
        io.sync(right_y);
        io.sync(has_view);
        io.sync(view_yaw);
        io.sync(view_pitch);
        io.sync(request);
        io.sync(request_value);
    }
};

struct TickInput {
    std::array<PlayerInput, kMaxPlayers> players{};
    // Bits of slots whose players come into the running game or leave it, before anything else of the tick. They are
    // part of the input so that every machine that repeats the ticks lets them in at the same moment.
    u8 join = 0;
    u8 leave = 0;
};

}  // namespace blasto
