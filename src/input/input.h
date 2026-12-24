// Keyboard, mouse and controllers as actions the game names itself.
//
//   const auto jump = input.add({.id = "jump", .label = "Jump", .keys = "Space", .pad = "pad:a"});
//   const auto turn = input.add({.id = "turn", .label = "Turn", .axis = true, .keys = "-A, +D", .pad = "pad:leftx"});
//   input.load_bindings(config);                  bind_jump, bind_turn, ... in config.cfg
//   ...
//   Sampler ticks(input);                         one per consumer: the simulation, a menu
//   Snapshot s = ticks.sample(0);                 player 0, once per tick
//   if (s[jump].pressed) ...                      also when the key went down and up between two samples
//
// A binding is a list of inputs separated by commas:
//   keyboard   SDL's key names by position: W, Space, Left Shift, F5, Keypad 5
//   mouse      Mouse1 (left) Mouse2 (middle) Mouse3 (right) Mouse4 Mouse5 MouseWheelUp MouseWheelDown
//   controller pad:a b x y back guide start leftstick rightstick leftshoulder rightshoulder dpup dpdown dpleft dpright,
//              pad:lefttrigger righttrigger, pad:leftx lefty rightx righty (whole axis), pad:leftx+ leftx- (one side)
//   two together: pad:leftshoulder&pad:a
// For an axis, '-' or '+' in front says which way a button pushes.
#pragma once

#include "formats/common/status.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

union SDL_Event;
struct SDL_Window;

namespace sh::config {
class Config;
class StringVar;
}  // namespace sh::config

namespace sh::input {

inline constexpr int kPlayers = 4;

using ActionId = int;  // index in the order of add(); -1 none

struct ActionInfo {
    std::string id;     // config key bind_<id>
    std::string label;  // English, for the controls menu
    std::string group;  // heading there
    bool axis = false;  // -1..1 instead of a button
    std::string keys;   // default bindings of keyboard and mouse
    std::string pad;    // default bindings of the controller
};

struct ActionState {
    float value = 0.f;      // 0 or 1; triggers and sticks between; axes -1..1
    bool down = false;      // also for one sample when the press was shorter than that
    bool pressed = false;   // went down since the last sample
    bool released = false;  // went up since the last sample
};

struct Snapshot {
    std::vector<ActionState> actions;
    float mouse_dx = 0.f, mouse_dy = 0.f;  // motion since the last sample, window units; player 0
    float touch_dx = 0.f, touch_dy = 0.f;  // of a finger that turns the view, in heights of the screen; player 0
    const ActionState& operator[](ActionId id) const {
        static const ActionState none;
        return id >= 0 && static_cast<std::size_t>(id) < actions.size() ? actions[static_cast<std::size_t>(id)] : none;
    }
};

// One input of a binding.
struct Input {
    enum class Device : std::uint8_t { None, Key, Mouse, PadButton, PadAxis };
    Device device = Device::None;
    int code = 0;        // SDL scancode, mouse button (6, 7: wheel up, down), SDL gamepad button or axis
    int side = 0;        // PadAxis: -1, 1 half the axis, 0 all of it
    bool operator==(const Input&) const = default;
};
struct Binding {
    Input first, second;  // second: held together with the first
    int sign = 1;         // axis actions: the way it pushes
    bool operator==(const Binding&) const = default;
};
Result<std::vector<Binding>> parse_bindings(std::string_view text);
std::string to_string(const Binding& binding);
std::string to_string(const std::vector<Binding>& bindings);

enum class PadFamily : std::uint8_t { Generic, Xbox, PlayStation, Nintendo };

struct PadSettings {
    int dead_zone = 18;        // percent of the travel read as centred
    int outer_dead_zone = 4;   // percent at the rim read as full
    bool rumble = true;
    std::optional<PadFamily> names;  // how prompts and menus call the buttons; none: as on the controller
};

class InputSystem {
public:
    InputSystem();
    ~InputSystem();
    InputSystem(const InputSystem&) = delete;
    InputSystem& operator=(const InputSystem&) = delete;

    // Starts SDL's gamepads. `mappings`: gamecontrollerdb.txt, or empty. Works without (keyboard and mouse only).
    bool start(const std::string& mappings);
    void stop();

    ActionId add(const ActionInfo& info);
    ActionId find(std::string_view id) const;
    const std::vector<ActionInfo>& actions() const { return infos_; }

    // Bindings: the keyboard and mouse ones and the controller ones are kept apart, as a menu shows them.
    enum class Column : std::uint8_t { Keys, Pad };
    const std::vector<Binding>& bindings(ActionId id, Column column) const;
    Result<void> bind(ActionId id, Column column, std::string_view text);
    void reset_bindings();
    // Registers bind_<id> ("<keys> | <pad>") for every action and follows it from then on.
    void load_bindings(config::Config& config);
    // Actions a binding is on already, for a warning in the menu.
    std::vector<ActionId> users_of(const Binding& binding) const;

    // Rebinding: the next input pressed (after everything was let go) as binding text; "" until then, nullopt when the
    // player pressed Escape or ten seconds passed.
    void begin_capture(Column column);
    bool capturing() const { return capture_active_; }
    std::optional<std::string> poll_capture();

    // Every SDL event of the window goes here; true when it was input.
    bool handle(const SDL_Event& event);
    // The keyboard and the mouse belong to something else (the console, a text field): actions see them released.
    void set_keyboard_captured(bool on);
    void set_mouse_captured(bool on);
    // Everything up, as after a lost focus. handle() does it for that event itself.
    void release_all();

    // Mouse look: the pointer is hidden and its motion is endless.
    void set_mouse_look(SDL_Window* window, bool on);
    bool mouse_look() const { return mouse_look_; }
    float mouse_x() const { return mouse_x_; }  // window units
    float mouse_y() const { return mouse_y_; }
    bool pointer_down(int button = 1) const;    // the raw mouse, for menus

    // Players and controllers: with one player every controller is his; with more, the keyboard is player 0's and
    // controller n is player n's. When there are fewer controllers than players, player 0 is the one without.
    void set_players(int count);
    int players() const { return players_; }
    int pad_count() const;
    std::string pad_name(int index) const;
    void set_pad_settings(const PadSettings& settings) { pad_settings_ = settings; }

    // Strength 0..1 of the strong (low) and the weak (high) motor.
    void rumble(int player, float low, float high, int milliseconds);

    // What the player used last, and how a prompt names an action on it: "Space", "Cross", "LB". "" when unbound.
    bool uses_pad(int player) const { return last_pad_[static_cast<std::size_t>(player)]; }
    PadFamily pad_family(int player) const;
    std::string prompt(ActionId id, int player) const;
    static std::string label(const Input& input, PadFamily family);

    // The state now, for Sampler.
    float value(ActionId id, int player) const;
    // Input injected by a script or a test, as if held on player 0's keyboard. Overrides nothing.
    void inject(const Input& input, bool down);
    void inject_motion(float dx, float dy);  // of the mouse

    // The controls on a touch screen, player 0's like the keyboard (src/app/touch). They hold actions, not inputs: no
    // binding stands between them. A finger in a menu is the mouse with its first button.
    void touch_action(ActionId id, float value);
    void touch_motion(float dx, float dy);
    void touch_pointer(float x, float y, bool down);  // window units
    void release_touch();
    // The mouse is a finger (SDL_HINT_MOUSE_TOUCH_EVENTS): its own events are not heard.
    void set_mouse_is_finger(bool on) { mouse_is_finger_ = on; }
    bool uses_touch() const { return last_touch_; }  // the last thing used was the screen

private:
    friend class Sampler;
    struct Pad;
    struct ActionEdges {  // counted, so that each sampler sees every press
        std::uint32_t presses = 0, releases = 0;
        bool down = false;
    };
    float input_value(const Input& input, int player) const;
    float binding_value(const Binding& b, int player) const;
    const Pad* pad_of(int player, int nth) const;
    int player_of_pad(std::size_t index) const;  // -1 = nobody's
    void open_pad(std::uint32_t id);
    void close_pad(std::uint32_t id);
    void update_edges();
    void note_capture(const Input& input);

    std::vector<ActionInfo> infos_;
    std::vector<std::array<std::vector<Binding>, 2>> bindings_;
    std::vector<std::array<ActionEdges, kPlayers>> edges_;
    std::vector<config::StringVar*> variables_;
    std::vector<Pad> pads_;
    std::array<bool, 512> keys_{};
    std::array<bool, 8> mouse_{};
    std::array<bool, 512> injected_keys_{};
    std::array<bool, 8> injected_mouse_{};
    std::vector<float> touched_;  // by action
    float wheel_ = 0.f;
    float mouse_x_ = 0.f, mouse_y_ = 0.f;
    double motion_x_ = 0.0, motion_y_ = 0.0;  // running totals
    double touch_x_ = 0.0, touch_y_ = 0.0;
    bool last_touch_ = false, mouse_is_finger_ = false, touch_pointer_down_ = false;
    bool keyboard_captured_ = false, mouse_captured_ = false, mouse_look_ = false;
    bool started_ = false;
    int players_ = 1;
    std::array<bool, kPlayers> last_pad_{};
    PadSettings pad_settings_;
    bool capture_active_ = false;
    Column capture_column_ = Column::Keys;
    std::uint64_t capture_start_ = 0;
    std::string captured_;
    bool capture_cancelled_ = false;
};

// Reads the actions for one consumer; presses between two samples are not lost, however short.
class Sampler {
public:
    explicit Sampler(InputSystem& input) : input_(input) {}
    Snapshot sample(int player);
    // Forgets presses made so far (a menu opened: the key that opened it is not its first press).
    void skip(int player);

private:
    struct Seen {
        std::uint32_t presses = 0, releases = 0;
    };
    InputSystem& input_;
    std::array<std::vector<Seen>, kPlayers> seen_;
    std::array<double, 4> motion_{};  // mouse, finger
    bool motion_started_ = false;
};

}  // namespace sh::input
