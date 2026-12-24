// The actions of the game, their default keys and what the pad buttons of the original they stand for are.
#pragma once

#include "game/input.h"
#include "input/input.h"

#include <array>

namespace blasto::app {

// The eight actions the original assigns to the pad's eight buttons, in the order of its screen for that.  // [D_80078C60]
enum class PadAction { Walk, DodgeRight, Camera, DodgeLeft, Press, Special, Jump, Shoot, Count };
// The button bit of the original behind each PadAction.  // [D_800C5218]
inline constexpr std::array<u32, 8> kPadActionButtons = {kButtonR1,       kButtonR2,     kButtonL1,    kButtonL2,
                                                         kButtonTriangle, kButtonCircle, kButtonCross, kButtonSquare};

// The simulation sees a press as a button that is down and was not in the tick before. One that was let go and pressed
// again between two ticks is given to it as let go now and pressed in the next tick.
struct PressKeeper {
    u32 sent = 0, owed = 0;
    u32 step(u32 down, u32 pressed) {
        const u32 again = pressed & sent & ~owed;
        sent = (down | owed) & ~again;
        owed = again;
        return sent;
    }
};

inline constexpr std::string_view kAfloatGroup = "Water and jet pack";  // ActionInfo::group

struct GameActions {
    void add(sh::input::InputSystem& input);
    // What the player does in this tick, with the pad of the original.
    PlayerInput read(const sh::input::Snapshot& snapshot) const;
    // Among the babes, where the pad's shoulder buttons and directions choose and turn.
    PlayerInput read_gallery(const sh::input::Snapshot& snapshot) const;
    // The modern controls: mouse, right stick and a finger turn the view.
    struct View {
        float mouse = 1.f, stick = 1.f, finger = 1.f;  // sensitivity
        bool invert = false, invert_stick = false;  // of mouse and finger; of the stick
        bool exact_aim = false;     // no help by the original's search for a target
        float yaw = 0.f, pitch = 0.f;  // turned since the last tick, 4096 = full turn: pictures show it already
    };
    // For each picture: what the hand did in the last `seconds`.
    void turn(const sh::input::Snapshot& snapshot, double seconds, View& view) const;
    // For a tick: takes the whole units of the turn, the rest waits for the next one. `afloat`: he is in water, flies or
    // hangs, where up and down have buttons.
    PlayerInput read_modern(const sh::input::Snapshot& snapshot, View& view, bool afloat) const;
    // Whether both can have one button, as they never mean something at the same time.
    static bool may_share(const sh::input::ActionInfo& one, const sh::input::ActionInfo& other);
    // The buttons that went down since the last tick.
    u32 pressed(const sh::input::Snapshot& snapshot) const;

    sh::input::ActionId move_x = -1, move_y = -1, look_x = -1, look_y = -1;
    std::array<sh::input::ActionId, 8> buttons{};  // by PadAction
    sh::input::ActionId rise = -1, dive = -1;  // of the modern controls; the original has the directions for it
    sh::input::ActionId somersault = -1, map = -1, pause = -1;
    std::array<sh::input::ActionId, 4> pad_directions{};  // up, right, down, left

private:
    bool one_button_for(sh::input::ActionId a, sh::input::ActionId b) const;

    const sh::input::InputSystem* input_ = nullptr;
};

}  // namespace blasto::app
