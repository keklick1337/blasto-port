#include "game/player/player_controller.h"

#include <algorithm>

namespace blasto {
namespace {

constexpr s32 kDeadZone = 40;
constexpr s32 kFullStick = 127;
constexpr s32 kStickAsButton = 100;
constexpr s32 kNextLevelTitle = 999;

// Outside of the dead zone the range is spread to 0 .. 127 again.  // [80061448]
s32 without_dead_zone(s32 value) {
    if (value >= -kDeadZone && value <= kDeadZone) return 0;
    const s32 rest = value > 0 ? value - kDeadZone : value + kDeadZone;
    return std::clamp(rest * kFullStick / (kFullStick - kDeadZone), -kFullStick, kFullStick);
}

// The four directions change places with the four symbols, L1 with L2.
u32 mirrored(u32 buttons) {
    buttons = (buttons & 0xF0F) | (buttons & 0xF000) >> 8 | (buttons & 0xF0) << 8;
    return (buttons & ~(kButtonL1 | kButtonL2)) | (buttons & kButtonL2) << 2 | (buttons & kButtonL1) >> 2;
}

constexpr s32 kAnyPressed = 0x10002;
constexpr s32 kDirectionPressed = 0x10003;
constexpr s32 kAnyReleased = 0x10014;
constexpr s32 kDirectionReleased = 0x10015;
constexpr s32 kReleased = 0x12;  // added to the event of a button

struct ButtonEvent {
    u32 button;
    s32 event;
};
constexpr ButtonEvent kButtonEvents[] = {
    {kButtonLeft, 0x10006},     {kButtonUp, 0x10008},    {kButtonDown, 0x10009},   {kButtonRight, 0x10007},
    {kButtonTriangle, 0x1000B}, {kButtonCross, 0x1000D}, {kButtonSquare, 0x1000A}, {kButtonCircle, 0x1000C},
    {kButtonSelect, 0x1000E},   {kButtonStart, 0x1000F}, {kButtonL1, 0x10010},     {kButtonR1, 0x10012},
    {kButtonL2, 0x10011},       {kButtonR2, 0x10013},
};

}  // namespace

// In the menus the stick works like the directions of the pad.
void PlayerController::add_stick_directions() {
    if (state.left_stick_x < -kStickAsButton) body.held |= kButtonLeft;
    if (state.left_stick_x > kStickAsButton) body.held |= kButtonRight;
    if (state.left_stick_y > kStickAsButton) body.held |= kButtonUp;
    if (state.left_stick_y < -kStickAsButton) body.held |= kButtonDown;
}

void PlayerController::mirror_controls() {
    body.held = static_cast<s32>(mirrored(static_cast<u32>(body.held)));
    std::swap(state.left_stick_x, state.right_stick_x);
    std::swap(state.left_stick_y, state.right_stick_y);
}

void PlayerController::invert_pitch() {
    const bool swims = mode() == MovementMode::UnderWater && self.anim_id != swim::kSurface;
    if (!swims && mode() != MovementMode::Jetpack) return;
    state.left_stick_y = -state.left_stick_y;
    const u32 buttons = static_cast<u32>(body.held);
    u32 swapped = buttons & ~(kButtonUp | kButtonDown);
    if ((buttons & kButtonUp) != 0) swapped |= kButtonDown;
    if ((buttons & kButtonDown) != 0) swapped |= kButtonUp;
    body.held = static_cast<s32>(swapped);
}

void PlayerController::read_buttons(const PlayerInput& input) {
    body.held_before = body.held;
    body.held = static_cast<s32>(input.buttons & 0xFFFF);
    state.left_stick_x = without_dead_zone(input.left_x);
    state.left_stick_y = without_dead_zone(input.left_y);
    state.right_stick_x = without_dead_zone(input.right_x);
    state.right_stick_y = without_dead_zone(input.right_y);
    // What was held when the menu opened does not count as pressed when it closes.
    if ((game.paused != 0) != (body.was_paused != 0)) {
        if (game.paused != 0) {
            body.buttons_at_pause = body.held;
        } else {
            body.held |= body.buttons_at_pause;
            body.held_before |= body.held;
        }
    }
    body.was_paused = game.paused;
    if (game.paused != 0 || game.next_level == kNextLevelTitle) add_stick_directions();
    if (game.paused == 0 && game.frame != 0) {
        if (state.controls_mirrored != 0) mirror_controls();
        // With a free view the stick says where to go, not up and down.
        if (body.invert_pitch != 0 && input.has_view == 0) invert_pitch();
    }
    apply_view(input);
    state.prev_buttons = state.buttons;
    state.buttons = body.held;
}

void PlayerController::raise_button_events() {
    const u32 now = static_cast<u32>(body.held);
    const u32 before = static_cast<u32>(body.held_before);
    const u32 pressed_now = now & ~before;
    const u32 released = before & ~now;
    const auto raise_all = [&](s32 event, u32 buttons) {
        world.scripts().raise_event({}, event, static_cast<s32>(buttons));
    };
    if (pressed_now != 0) raise_all(kAnyPressed, pressed_now);
    if (released != 0) raise_all(kAnyReleased, pressed_now);  // sic
    if ((pressed_now & 0xF000) != 0) raise_all(kDirectionPressed, pressed_now);
    if ((released & 0xF000) != 0) raise_all(kDirectionReleased, released);
    for (const ButtonEvent& entry : kButtonEvents) {
        if ((pressed_now & entry.button) != 0) raise_all(entry.event, pressed_now);
        if ((released & entry.button) != 0) raise_all(entry.event + kReleased, released);
    }
}

}  // namespace blasto
