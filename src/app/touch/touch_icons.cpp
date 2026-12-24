// The pictures of the touch controls: one colour, a square of 64, strokes with round ends.
#include "app/touch/play_controls.h"

namespace blasto::app {

namespace {

constexpr std::string_view kStick = R"(<svg viewBox="0 0 64 64"><circle cx="32" cy="32" r="12" fill="#fff"/></svg>)";
// A ray gun.
constexpr std::string_view kShoot = R"(<svg viewBox="0 0 64 64">
  <path d="M8 27 L14 20 H40 V34 H14 Z" fill="#fff"/>
  <path d="M46 19 V35" stroke="#fff" stroke-width="4" fill="none"/>
  <path d="M46 27 H57" stroke="#fff" stroke-width="5" fill="none"/>
  <path d="M15 34 H28 L24 50 H11 Z" fill="#fff"/>
  <path d="M27 42 H34 V34" stroke="#fff" stroke-width="3" fill="none"/>
</svg>)";
constexpr std::string_view kUp = R"(<svg viewBox="0 0 64 64">
  <path d="M15 34 L32 17 L49 34" stroke="#fff" stroke-width="6.5" fill="none"/>
  <path d="M15 49 L32 32 L49 49" stroke="#fff" stroke-width="6.5" fill="none"/>
</svg>)";
// A shot with a burst.
constexpr std::string_view kSpecial = R"(<svg viewBox="0 0 64 64">
  <polygon points="32,7 37,22 50,13 43,27 58,31 43,37 51,51 37,42 32,57 27,42 13,51 21,37 6,31 21,27 14,13 27,22" fill="#fff"/>
</svg>)";
// A finger's push on a plate.
constexpr std::string_view kPress = R"(<svg viewBox="0 0 64 64">
  <rect x="10" y="44" width="44" height="8" fill="#fff"/>
  <rect x="20" y="36" width="24" height="8" fill="#fff"/>
  <path d="M32 9 V25" stroke="#fff" stroke-width="6" fill="none"/>
  <path d="M23 18 L32 27 L41 18" stroke="#fff" stroke-width="6" fill="none"/>
</svg>)";
constexpr std::string_view kLeft = R"(<svg viewBox="0 0 64 64">
  <path d="M34 15 L17 32 L34 49" stroke="#fff" stroke-width="6.5" fill="none"/>
  <path d="M50 15 L33 32 L50 49" stroke="#fff" stroke-width="6.5" fill="none"/>
</svg>)";
constexpr std::string_view kRight = R"(<svg viewBox="0 0 64 64">
  <path d="M30 15 L47 32 L30 49" stroke="#fff" stroke-width="6.5" fill="none"/>
  <path d="M14 15 L31 32 L14 49" stroke="#fff" stroke-width="6.5" fill="none"/>
</svg>)";
// Hovering: he stays over the ground.
constexpr std::string_view kHover = R"(<svg viewBox="0 0 64 64">
  <path d="M14 50 H50" stroke="#fff" stroke-width="5" fill="none"/>
  <path d="M32 13 V39" stroke="#fff" stroke-width="5" fill="none"/>
  <path d="M24 20 L32 12 L40 20" stroke="#fff" stroke-width="5" fill="none"/>
  <path d="M24 32 L32 40 L40 32" stroke="#fff" stroke-width="5" fill="none"/>
</svg>)";
constexpr std::string_view kDown = R"(<svg viewBox="0 0 64 64">
  <path d="M15 15 L32 32 L49 15" stroke="#fff" stroke-width="6.5" fill="none"/>
  <path d="M15 30 L32 47 L49 30" stroke="#fff" stroke-width="6.5" fill="none"/>
</svg>)";
// A somersault: the way over and back to the ground.
constexpr std::string_view kSomersault = R"(<svg viewBox="0 0 64 64">
  <path d="M51 48 L51.4 41 L50.6 35 L48.5 29.5 L45 25 L40.5 21.6 L35.5 19.6 L30 19 L24.6 20 L20 22.4 L16.4 26 L14 30.6 L13 36" stroke="#fff" stroke-width="5.5" fill="none"/>
  <polygon points="3,34 23,34 13,50" fill="#fff"/>
</svg>)";
// The sight of a sniper.
constexpr std::string_view kCamera = R"(<svg viewBox="0 0 64 64">
  <circle cx="32" cy="32" r="14" stroke="#fff" stroke-width="4" fill="none"/>
  <path d="M32 9 V22 M32 42 V55 M9 32 H22 M42 32 H55" stroke="#fff" stroke-width="4" fill="none"/>
  <circle cx="32" cy="32" r="2.5" fill="#fff"/>
</svg>)";
constexpr std::string_view kPause = R"(<svg viewBox="0 0 64 64">
  <rect x="20" y="18" width="8" height="28" fill="#fff"/><rect x="36" y="18" width="8" height="28" fill="#fff"/>
</svg>)";
constexpr std::string_view kMap = R"(<svg viewBox="0 0 64 64">
  <path d="M11 18 L24 13 L40 19 L53 14 V46 L40 51 L24 45 L11 50 Z" stroke="#fff" stroke-width="3.5" fill="none"/>
  <path d="M24 13 V45 M40 19 V51" stroke="#fff" stroke-width="3" fill="none"/>
</svg>)";
constexpr std::string_view kBack = R"(<svg viewBox="0 0 64 64">
  <path d="M46 32 H19 M31 19 L18 32 L31 45" stroke="#fff" stroke-width="5" fill="none"/>
</svg>)";
constexpr std::string_view kSkip = R"(<svg viewBox="0 0 64 64">
  <path d="M14 19 L27 32 L14 45 M31 19 L44 32 L31 45 M50 19 V45" stroke="#fff" stroke-width="5" fill="none"/>
</svg>)";
constexpr std::string_view kDone = R"(<svg viewBox="0 0 64 64">
  <path d="M14 33 L27 46 L50 19" stroke="#fff" stroke-width="6" fill="none"/>
</svg>)";
// Back to how it was: round, against the clock.
constexpr std::string_view kReset = R"(<svg viewBox="0 0 64 64">
  <path d="M20 22 L25 18.6 L31 17 L37 17.8 L42.5 20.6 L46.3 25 L48 30.5 L47.8 36 L45.4 41 L41.4 45 L36 47 L30.5 47 L25.3 45.2 L21 41.6 L18.6 37" stroke="#fff" stroke-width="5" fill="none"/>
  <polygon points="12,14 28,24 13,32" fill="#fff"/>
</svg>)";

}  // namespace

std::string_view icon_of(TouchControl control, PlaySituation::Moves moves) {
    using Moves = PlaySituation::Moves;
    switch (control) {
        case TouchControl::Stick:
            return kStick;
        case TouchControl::Shoot:
            return kShoot;
        case TouchControl::Jump:
            return kUp;
        case TouchControl::Special:
            return kSpecial;
        case TouchControl::Press:
            return kPress;
        case TouchControl::DodgeLeft:
            return kLeft;
        case TouchControl::DodgeRight:
            return moves == Moves::Jetpack ? kHover : kRight;
        case TouchControl::Dive:
            return moves == Moves::Ground ? kSomersault : kDown;
        case TouchControl::Camera:
            return kCamera;
        case TouchControl::Pause:
            return kPause;
        case TouchControl::Map:
            return kMap;
        case TouchControl::Count:
            break;
    }
    return {};
}

std::string_view icon_of(TouchSign sign) {
    switch (sign) {
        case TouchSign::Back:
            return kBack;
        case TouchSign::Skip:
            return kSkip;
        case TouchSign::Done:
            return kDone;
        case TouchSign::Reset:
            return kReset;
    }
    return {};
}

}  // namespace blasto::app
