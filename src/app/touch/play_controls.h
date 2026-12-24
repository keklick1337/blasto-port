// The controls Blasto has on a touch screen, and which of them mean something at the moment.
#pragma once

#include "input/touch/touch_layout.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace blasto {
class World;
}

namespace blasto::app {

enum class TouchControl : std::uint8_t {
    Stick,
    Shoot,
    Jump,
    Special,
    Press,
    DodgeLeft,
    DodgeRight,
    Dive,
    Camera,
    Pause,
    Map,
    Count
};
inline constexpr std::size_t kTouchControls = static_cast<std::size_t>(TouchControl::Count);
constexpr std::uint32_t bit(TouchControl c) { return 1u << static_cast<int>(c); }

// Names in the setting touch_layout, places and sizes.
std::span<const sh::input::touch::ControlInfo> touch_control_table();

// What the player can do now.
struct PlaySituation {
    enum class Moves : std::uint8_t { Ground, Water, Jetpack, Hanging };
    bool controls = false;  // he has them: no scene, no death
    bool gallery = false;   // among the babes
    Moves moves = Moves::Ground;
    bool special = false;  // a weapon beside the pistol
    bool modern = false;   // the modern controls, with which he hovers by himself
    bool press = false;    // a switch before him, or something to put down
    int health = 0;
};
// Asks the world and leaves it as it was.
PlaySituation situation_of(World& world, int slot);
std::uint32_t controls_for(const PlaySituation& now);  // bits of TouchControl

// The pictures of the controls, as SVG (input/touch/touch_icons.h). What a button does differs with the moves.
std::string_view icon_of(TouchControl control, PlaySituation::Moves moves);
enum class TouchSign : std::uint8_t { Back, Skip, Done, Reset };
std::string_view icon_of(TouchSign sign);

}  // namespace blasto::app
