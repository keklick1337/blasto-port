#include "input/input.h"

#include "engine/config/config.h"
#include "engine/log/sh_log.h"
#include "input/stick_shape.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace sh::input {

namespace {

// An analog input wavering near one threshold must not chatter: it presses above the first, releases below the second.
constexpr float kPress = 0.5f, kRelease = 0.3f;
constexpr int kWheelUp = 6, kWheelDown = 7;
constexpr std::uint64_t kCaptureMs = 10'000;

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

bool same_nocase(std::string_view a, std::string_view b) {
    return a.size() == b.size() && SDL_strncasecmp(a.data(), b.data(), a.size()) == 0;
}

std::optional<Input> parse_input(std::string_view text) {
    text = trim(text);
    if (text.empty()) return std::nullopt;
    if (text.size() > 4 && same_nocase(text.substr(0, 4), "pad:")) {
        std::string name(text.substr(4));
        int side = 0;
        if (name.back() == '+' || name.back() == '-') {
            side = name.back() == '+' ? 1 : -1;
            name.pop_back();
        }
        if (side == 0) {
            const SDL_GamepadButton b = SDL_GetGamepadButtonFromString(name.c_str());
            if (b != SDL_GAMEPAD_BUTTON_INVALID) return Input{Input::Device::PadButton, b, 0};
        }
        const SDL_GamepadAxis a = SDL_GetGamepadAxisFromString(name.c_str());
        if (a == SDL_GAMEPAD_AXIS_INVALID) return std::nullopt;
        return Input{Input::Device::PadAxis, a, side};
    }
    if (same_nocase(text, "MouseWheelUp")) return Input{Input::Device::Mouse, kWheelUp, 0};
    if (same_nocase(text, "MouseWheelDown")) return Input{Input::Device::Mouse, kWheelDown, 0};
    if (text.size() == 6 && same_nocase(text.substr(0, 5), "Mouse") && text[5] >= '1' && text[5] <= '5')
        return Input{Input::Device::Mouse, text[5] - '0', 0};
    const SDL_Scancode key = SDL_GetScancodeFromName(std::string(text).c_str());
    if (key == SDL_SCANCODE_UNKNOWN) return std::nullopt;
    return Input{Input::Device::Key, key, 0};
}

std::string input_text(const Input& in) {
    switch (in.device) {
        case Input::Device::Key: return SDL_GetScancodeName(static_cast<SDL_Scancode>(in.code));
        case Input::Device::Mouse:
            return in.code == kWheelUp ? "MouseWheelUp" : in.code == kWheelDown ? "MouseWheelDown" : "Mouse" + std::to_string(in.code);
        case Input::Device::PadButton:
            return std::string("pad:") + SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(in.code));
        case Input::Device::PadAxis:
            return std::string("pad:") + SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(in.code)) +
                   (in.side > 0 ? "+" : in.side < 0 ? "-" : "");
        case Input::Device::None: break;
    }
    return {};
}

bool on_pad(const Binding& b) {
    return b.first.device == Input::Device::PadButton || b.first.device == Input::Device::PadAxis;
}

PadFamily family_of(SDL_Gamepad* pad) {
    switch (SDL_GetGamepadType(pad)) {
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE: return PadFamily::Xbox;
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5: return PadFamily::PlayStation;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return PadFamily::Nintendo;
        default: return PadFamily::Generic;
    }
}

}  // namespace

struct InputSystem::Pad {
    SDL_Gamepad* handle = nullptr;
    SDL_JoystickID id = 0;
};

Result<std::vector<Binding>> parse_bindings(std::string_view text) {
    using R = Result<std::vector<Binding>>;
    std::vector<Binding> out;
    text = trim(text);
    if (text.empty() || same_nocase(text, "none")) return R::ok({});
    for (std::size_t from = 0; from <= text.size();) {
        // A comma key is written "," between two commas; it is the one name that holds the separator.
        std::size_t end = text.find(',', from);
        if (end == from) end = text.find(',', from + 1);
        end = std::min(end, text.size());
        std::string_view item = trim(text.substr(from, end - from));
        from = end + 1;
        if (item.empty()) continue;
        Binding b;
        if (item.size() > 1 && (item.front() == '-' || item.front() == '+')) {
            b.sign = item.front() == '-' ? -1 : 1;
            item = trim(item.substr(1));
        }
        const std::size_t both = item.size() > 1 ? item.find('&', 1) : std::string_view::npos;
        const auto first = parse_input(item.substr(0, both));
        if (!first) return R::fail("unknown input '" + std::string(item) + "'");
        b.first = *first;
        if (both != std::string_view::npos) {
            const auto second = parse_input(item.substr(both + 1));
            if (!second) return R::fail("unknown input '" + std::string(item) + "'");
            b.second = *second;
        }
        out.push_back(b);
    }
    return R::ok(std::move(out));
}

std::string to_string(const Binding& b) {
    std::string out = b.sign < 0 ? "-" : "";
    out += input_text(b.first);
    if (b.second.device != Input::Device::None) out += "&" + input_text(b.second);
    return out;
}

std::string to_string(const std::vector<Binding>& bindings) {
    std::string out;
    for (const Binding& b : bindings) out += (out.empty() ? "" : ", ") + to_string(b);
    return out.empty() ? "none" : out;
}

InputSystem::InputSystem() = default;
InputSystem::~InputSystem() { stop(); }

bool InputSystem::start(const std::string& mappings) {
    if (started_) return true;
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) {
        SH_WARN("[INPUT] no controllers: %s", SDL_GetError());
        return false;
    }
    started_ = true;
    if (!mappings.empty()) {
        const int added = SDL_AddGamepadMappingsFromFile(mappings.c_str());
        if (added < 0) SH_WARN("[INPUT] %s: %s", mappings.c_str(), SDL_GetError());
        else SH_LOG("[INPUT] %d controller mappings", added);
    }
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i) open_pad(ids[i]);
        SDL_free(ids);
    }
    return true;
}

void InputSystem::stop() {
    for (const Pad& p : pads_) SDL_CloseGamepad(p.handle);
    pads_.clear();
    if (started_) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    started_ = false;
}

void InputSystem::open_pad(std::uint32_t id) {
    if (std::any_of(pads_.begin(), pads_.end(), [id](const Pad& p) { return p.id == id; })) return;
    SDL_Gamepad* handle = SDL_OpenGamepad(id);
    if (!handle) {
        SH_WARN("[INPUT] controller: %s", SDL_GetError());
        return;
    }
    pads_.push_back({handle, id});
    const char* name = SDL_GetGamepadName(handle);
    SH_LOG("[INPUT] controller %zu: %s", pads_.size(), name ? name : "unnamed");
}

void InputSystem::close_pad(std::uint32_t id) {
    const auto it = std::find_if(pads_.begin(), pads_.end(), [id](const Pad& p) { return p.id == id; });
    if (it == pads_.end()) return;
    SDL_CloseGamepad(it->handle);
    pads_.erase(it);
    SH_LOG("[INPUT] controller removed, %zu left", pads_.size());
    update_edges();
}

ActionId InputSystem::add(const ActionInfo& info) {
    if (const ActionId old = find(info.id); old >= 0) return old;
    infos_.push_back(info);
    bindings_.emplace_back();
    edges_.emplace_back();
    const auto id = static_cast<ActionId>(infos_.size()) - 1;
    for (const auto& [column, text] : {std::pair{Column::Keys, &info.keys}, std::pair{Column::Pad, &info.pad}})
        if (const auto r = bind(id, column, *text); !r) SH_WARN("[INPUT] %s: %s", info.id.c_str(), r.error().c_str());
    return id;
}

ActionId InputSystem::find(std::string_view id) const {
    for (std::size_t i = 0; i < infos_.size(); ++i)
        if (infos_[i].id == id) return static_cast<ActionId>(i);
    return -1;
}

const std::vector<Binding>& InputSystem::bindings(ActionId id, Column column) const {
    static const std::vector<Binding> none;
    if (id < 0 || static_cast<std::size_t>(id) >= bindings_.size()) return none;
    return bindings_[static_cast<std::size_t>(id)][static_cast<std::size_t>(column)];
}

Result<void> InputSystem::bind(ActionId id, Column column, std::string_view text) {
    if (id < 0 || static_cast<std::size_t>(id) >= bindings_.size()) return Result<void>::fail("no such action");
    auto parsed = parse_bindings(text);
    if (!parsed) return Result<void>::fail(parsed.error());
    for (const Binding& b : parsed.value())
        if (on_pad(b) != (column == Column::Pad))
            return Result<void>::fail("'" + to_string(b) + "' is not for the " + (column == Column::Pad ? "controller" : "keyboard and mouse"));
    const auto i = static_cast<std::size_t>(id);
    bindings_[i][static_cast<std::size_t>(column)] = std::move(parsed.value());
    if (i < variables_.size() && variables_[i])
        variables_[i]->set(to_string(bindings_[i][0]) + " | " + to_string(bindings_[i][1]));
    return Result<void>::ok();
}

void InputSystem::reset_bindings() {
    for (std::size_t i = 0; i < infos_.size(); ++i) {
        (void)bind(static_cast<ActionId>(i), Column::Keys, infos_[i].keys);
        (void)bind(static_cast<ActionId>(i), Column::Pad, infos_[i].pad);
    }
}

void InputSystem::load_bindings(config::Config& config) {
    variables_.resize(infos_.size(), nullptr);
    for (std::size_t i = 0; i < infos_.size(); ++i) {
        if (variables_[i]) continue;
        config::StringVar& v = config.add_string(
            "bind_" + infos_[i].id, to_string(bindings_[i][0]) + " | " + to_string(bindings_[i][1]),
            infos_[i].label + ": keyboard and mouse | controller");
        variables_[i] = &v;
        const auto follow = [this, i, &v] {
            const std::string text = v.get();
            const std::size_t bar = text.find('|');
            for (const Column column : {Column::Keys, Column::Pad}) {
                const std::string_view part = column == Column::Keys ? std::string_view(text).substr(0, bar)
                                              : bar == std::string::npos ? std::string_view("none")
                                                                         : std::string_view(text).substr(bar + 1);
                const auto parsed = parse_bindings(part);
                if (!parsed) {
                    SH_WARN("[INPUT] %s: %s", v.name().c_str(), parsed.error().c_str());
                    continue;
                }
                std::vector<Binding> fit;
                for (const Binding& b : parsed.value())
                    if (on_pad(b) == (column == Column::Pad)) fit.push_back(b);
                bindings_[i][static_cast<std::size_t>(column)] = std::move(fit);
            }
        };
        follow();
        config.on_change(v, follow);
    }
}

std::vector<ActionId> InputSystem::users_of(const Binding& binding) const {
    std::vector<ActionId> out;
    for (std::size_t i = 0; i < bindings_.size(); ++i)
        for (const auto& column : bindings_[i])
            if (std::any_of(column.begin(), column.end(), [&](const Binding& b) { return b.first == binding.first && b.second == binding.second; }))
                out.push_back(static_cast<ActionId>(i));
    return out;
}

int InputSystem::player_of_pad(std::size_t index) const {
    if (players_ == 1) return 0;
    const int player = static_cast<int>(index) + (pads_.size() < static_cast<std::size_t>(players_) ? 1 : 0);
    return player < players_ ? player : -1;
}

const InputSystem::Pad* InputSystem::pad_of(int player, int nth) const {
    for (std::size_t i = 0; i < pads_.size(); ++i)
        if (player_of_pad(i) == player && nth-- == 0) return &pads_[i];
    return nullptr;
}

float InputSystem::input_value(const Input& in, int player) const {
    switch (in.device) {
        case Input::Device::Key: {
            const auto k = static_cast<std::size_t>(in.code);
            if (player != 0 || k >= keys_.size()) return 0.f;
            return (keys_[k] && !keyboard_captured_) || injected_keys_[k] ? 1.f : 0.f;
        }
        case Input::Device::Mouse:
            return player == 0 && in.code < 8 &&
                           ((!mouse_captured_ && mouse_[static_cast<std::size_t>(in.code)]) ||
                            injected_mouse_[static_cast<std::size_t>(in.code)])
                       ? 1.f
                       : 0.f;
        case Input::Device::PadButton: {
            float v = 0.f;
            for (int n = 0; const Pad* p = pad_of(player, n); ++n)
                if (SDL_GetGamepadButton(p->handle, static_cast<SDL_GamepadButton>(in.code))) v = 1.f;
            return v;
        }
        case Input::Device::PadAxis: {
            float best = 0.f;
            for (int n = 0; const Pad* p = pad_of(player, n); ++n) {
                const auto axis = static_cast<SDL_GamepadAxis>(in.code);
                float v = 0.f;
                if (axis >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
                    v = static_cast<float>(SDL_GetGamepadAxis(p->handle, axis)) / 32767.f;
                    v = v < 0.05f ? 0.f : v;
                } else {
                    // The dead zone is round: both axes of the stick count.
                    const bool left = axis <= SDL_GAMEPAD_AXIS_LEFTY;
                    const StickAxes s = shape_stick(
                        SDL_GetGamepadAxis(p->handle, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX),
                        SDL_GetGamepadAxis(p->handle, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY),
                        {pad_settings_.dead_zone, pad_settings_.outer_dead_zone, false});
                    const bool horizontal = axis == SDL_GAMEPAD_AXIS_LEFTX || axis == SDL_GAMEPAD_AXIS_RIGHTX;
                    v = std::clamp(static_cast<float>(horizontal ? s.x : s.y) / 32767.f, -1.f, 1.f);
                }
                if (in.side != 0) v = std::max(0.f, v * static_cast<float>(in.side));
                if (std::fabs(v) > std::fabs(best)) best = v;
            }
            return best;
        }
        case Input::Device::None: break;
    }
    return 0.f;
}

float InputSystem::binding_value(const Binding& b, int player) const {
    const float v = input_value(b.first, player);
    if (b.second.device != Input::Device::None && std::fabs(input_value(b.second, player)) < kPress) return 0.f;
    return v * static_cast<float>(b.sign);
}

float InputSystem::value(ActionId id, int player) const {
    if (id < 0 || static_cast<std::size_t>(id) >= bindings_.size()) return 0.f;
    const auto i = static_cast<std::size_t>(id);
    float most = 0.f, least = 0.f;
    for (const auto& column : bindings_[i]) {
        for (const Binding& b : column) {
            const float v = binding_value(b, player);
            most = std::max(most, v);
            least = std::min(least, v);
        }
    }
    if (player == 0 && i < touched_.size()) {
        most = std::max(most, touched_[i]);
        least = std::min(least, touched_[i]);
    }
    // Opposite keys held together cancel out.
    return infos_[i].axis ? std::clamp(most + least, -1.f, 1.f) : std::max(most, -least);
}

void InputSystem::update_edges() {
    for (std::size_t i = 0; i < edges_.size(); ++i) {
        for (int player = 0; player < players_; ++player) {
            ActionEdges& e = edges_[i][static_cast<std::size_t>(player)];
            const float v = std::fabs(value(static_cast<ActionId>(i), player));
            const bool down = v > (e.down ? kRelease : kPress);
            if (down == e.down) continue;
            e.down = down;
            ++(down ? e.presses : e.releases);
        }
    }
}

bool InputSystem::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            const auto k = static_cast<std::size_t>(event.key.scancode);
            if (k >= keys_.size() || event.key.repeat) return true;
            keys_[k] = event.key.down;
            if (event.key.down) {
                // A phone's back key is no keyboard.
                if (event.key.scancode != SDL_SCANCODE_ESCAPE) last_touch_ = false;
                last_pad_[0] = false;
                if (capture_active_ && event.key.scancode == SDL_SCANCODE_ESCAPE) capture_cancelled_ = true;
                else note_capture({Input::Device::Key, static_cast<int>(event.key.scancode), 0});
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button > 5 || mouse_is_finger_ || event.button.which == SDL_TOUCH_MOUSEID) return true;
            mouse_[event.button.button] = event.button.down;
            if (event.button.down) {
                last_pad_[0] = last_touch_ = false;
                note_capture({Input::Device::Mouse, event.button.button, 0});
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL: {
            // A notch is a press and a release at once: both edges are counted, a sample sees the press.
            wheel_ += event.wheel.y;
            for (; std::fabs(wheel_) >= 1.f; wheel_ -= std::copysign(1.f, wheel_)) {
                const auto code = static_cast<std::size_t>(wheel_ > 0.f ? kWheelUp : kWheelDown);
                note_capture({Input::Device::Mouse, static_cast<int>(code), 0});
                mouse_[code] = true;
                update_edges();
                mouse_[code] = false;
                update_edges();
            }
            return true;
        }
        case SDL_EVENT_MOUSE_MOTION:
            if (mouse_is_finger_ || event.motion.which == SDL_TOUCH_MOUSEID) return true;
            mouse_x_ = event.motion.x;
            mouse_y_ = event.motion.y;
            if (!mouse_captured_) {
                motion_x_ += event.motion.xrel;
                motion_y_ += event.motion.yrel;
            }
            return true;
        case SDL_EVENT_GAMEPAD_ADDED: open_pad(event.gdevice.which); return true;
        case SDL_EVENT_GAMEPAD_REMOVED: close_pad(event.gdevice.which); return true;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            if (event.gbutton.down) note_capture({Input::Device::PadButton, event.gbutton.button, 0});
            [[fallthrough]];
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            const bool axis = event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION;
            if (axis && std::abs(static_cast<int>(event.gaxis.value)) < 16000) break;
            if (axis) note_capture({Input::Device::PadAxis, event.gaxis.axis, event.gaxis.value > 0 ? 1 : -1});
            const SDL_JoystickID id = axis ? event.gaxis.which : event.gbutton.which;
            for (std::size_t i = 0; i < pads_.size(); ++i)
                if (const int player = player_of_pad(i); pads_[i].id == id && player >= 0)
                    last_pad_[static_cast<std::size_t>(player)] = true, last_touch_ = last_touch_ && player != 0;
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST: release_all(); return false;
        default: return false;
    }
    update_edges();
    return true;
}

void InputSystem::release_all() {
    keys_.fill(false);
    mouse_.fill(false);
    injected_keys_.fill(false);
    injected_mouse_.fill(false);
    std::fill(touched_.begin(), touched_.end(), 0.f);
    touch_pointer_down_ = false;
    update_edges();
}

void InputSystem::set_keyboard_captured(bool on) {
    if (keyboard_captured_ == on) return;
    keyboard_captured_ = on;
    update_edges();
}
void InputSystem::set_mouse_captured(bool on) {
    if (mouse_captured_ == on) return;
    mouse_captured_ = on;
    update_edges();
}

void InputSystem::set_mouse_look(SDL_Window* window, bool on) {
    if (mouse_look_ == on || !window) return;
    mouse_look_ = SDL_SetWindowRelativeMouseMode(window, on) ? on : false;
}

bool InputSystem::pointer_down(int button) const {
    return button >= 1 && button <= 5 && mouse_[static_cast<std::size_t>(button)];
}

void InputSystem::set_players(int count) {
    players_ = std::clamp(count, 1, kPlayers);
    update_edges();
}

int InputSystem::pad_count() const { return static_cast<int>(pads_.size()); }
std::string InputSystem::pad_name(int index) const {
    if (index < 0 || index >= pad_count()) return {};
    const char* name = SDL_GetGamepadName(pads_[static_cast<std::size_t>(index)].handle);
    return name ? name : "";
}

void InputSystem::rumble(int player, float low, float high, int milliseconds) {
    if (!pad_settings_.rumble) return;
    const auto level = [](float v) { return static_cast<Uint16>(std::clamp(v, 0.f, 1.f) * 65535.f); };
    for (int n = 0; const Pad* p = pad_of(player, n); ++n) {
        // One player with several controllers: only the one in his hands.
        if (players_ == 1 && pads_.size() > 1 && !last_pad_[0]) return;
        SDL_RumbleGamepad(p->handle, level(low), level(high), static_cast<Uint32>(std::max(0, milliseconds)));
    }
}

PadFamily InputSystem::pad_family(int player) const {
    if (pad_settings_.names) return *pad_settings_.names;
    const Pad* p = pad_of(player, 0);
    return p ? family_of(p->handle) : PadFamily::Generic;
}

std::string InputSystem::label(const Input& in, PadFamily family) {
    if (in.device == Input::Device::Key) {
        // The letter of the player's own layout at that place.
        const char* name = SDL_GetKeyName(SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(in.code), SDL_KMOD_NONE, false));
        return name && *name ? name : SDL_GetScancodeName(static_cast<SDL_Scancode>(in.code));
    }
    if (in.device == Input::Device::Mouse) {
        constexpr const char* kNames[8] = {"", "Left Mouse", "Middle Mouse", "Right Mouse", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down"};
        return kNames[in.code & 7];
    }
    const bool ps = family == PadFamily::PlayStation;
    if (in.device == Input::Device::PadAxis) {
        switch (in.code) {
            case SDL_GAMEPAD_AXIS_LEFT_TRIGGER: return ps ? "L2" : family == PadFamily::Nintendo ? "ZL" : "LT";
            case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: return ps ? "R2" : family == PadFamily::Nintendo ? "ZR" : "RT";
            case SDL_GAMEPAD_AXIS_LEFTX:
            case SDL_GAMEPAD_AXIS_LEFTY: return "Left Stick";
            default: return "Right Stick";
        }
    }
    if (in.device != Input::Device::PadButton) return {};
    const bool nintendo = family == PadFamily::Nintendo;
    switch (in.code) {
        case SDL_GAMEPAD_BUTTON_SOUTH: return ps ? "Cross" : nintendo ? "B" : "A";
        case SDL_GAMEPAD_BUTTON_EAST: return ps ? "Circle" : nintendo ? "A" : "B";
        case SDL_GAMEPAD_BUTTON_WEST: return ps ? "Square" : nintendo ? "Y" : "X";
        case SDL_GAMEPAD_BUTTON_NORTH: return ps ? "Triangle" : nintendo ? "X" : "Y";
        case SDL_GAMEPAD_BUTTON_BACK: return ps ? "Select" : nintendo ? "-" : "Back";
        case SDL_GAMEPAD_BUTTON_START: return nintendo ? "+" : "Start";
        case SDL_GAMEPAD_BUTTON_GUIDE: return "Guide";
        case SDL_GAMEPAD_BUTTON_LEFT_STICK: return ps ? "L3" : "Left Stick Click";
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return ps ? "R3" : "Right Stick Click";
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return ps ? "L1" : nintendo ? "L" : "LB";
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return ps ? "R1" : nintendo ? "R" : "RB";
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-Pad Up";
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-Pad Down";
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-Pad Left";
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-Pad Right";
        default: return "Button " + std::to_string(in.code);
    }
}

std::string InputSystem::prompt(ActionId id, int player) const {
    if (player < 0 || player >= kPlayers) return {};
    const bool pad = uses_pad(player) || player > 0;
    const auto& list = bindings(id, pad ? Column::Pad : Column::Keys);
    if (list.empty()) return {};
    const PadFamily family = pad_family(player);
    const auto name = [family](const Binding& b) {
        std::string out = label(b.first, family);
        if (b.second.device != Input::Device::None) out += " + " + label(b.second, family);
        return out;
    };
    // An axis on two buttons is named by both: "A / D".
    if (infos_[static_cast<std::size_t>(id)].axis && list.size() > 1 && list[0].sign != list[1].sign)
        return name(list[0]) + " / " + name(list[1]);
    return name(list.front());
}

void InputSystem::inject(const Input& in, bool down) {
    const auto code = static_cast<std::size_t>(in.code);
    if (in.device == Input::Device::Key && code < injected_keys_.size()) injected_keys_[code] = down;
    else if (in.device == Input::Device::Mouse && code < injected_mouse_.size()) injected_mouse_[code] = down;
    else return;
    if (down) note_capture(in);
    update_edges();
}

void InputSystem::inject_motion(float dx, float dy) {
    motion_x_ += dx;
    motion_y_ += dy;
}

void InputSystem::touch_action(ActionId id, float value) {
    if (id < 0 || static_cast<std::size_t>(id) >= infos_.size()) return;
    touched_.resize(infos_.size(), 0.f);
    float& now = touched_[static_cast<std::size_t>(id)];
    if (now == value) return;
    now = value;
    if (value != 0.f) last_touch_ = true, last_pad_[0] = false;
    update_edges();
}

void InputSystem::touch_motion(float dx, float dy) {
    touch_x_ += dx;
    touch_y_ += dy;
    last_touch_ = true;
    last_pad_[0] = false;
}

void InputSystem::touch_pointer(float x, float y, bool down) {
    mouse_x_ = x;
    mouse_y_ = y;
    last_touch_ = true;
    last_pad_[0] = false;
    touch_pointer_down_ = down;
    mouse_[1] = down;
    update_edges();
}

void InputSystem::release_touch() {
    std::fill(touched_.begin(), touched_.end(), 0.f);
    if (std::exchange(touch_pointer_down_, false)) mouse_[1] = false;
    update_edges();
}

void InputSystem::begin_capture(Column column) {
    capture_active_ = true;
    capture_cancelled_ = false;
    capture_column_ = column;
    capture_start_ = SDL_GetTicks();
    captured_.clear();
}

void InputSystem::note_capture(const Input& in) {
    if (!capture_active_ || !captured_.empty()) return;
    // The press that opened the capture is still going on.
    if (SDL_GetTicks() - capture_start_ < 150) return;
    const bool pad = in.device == Input::Device::PadButton || in.device == Input::Device::PadAxis;
    if (pad != (capture_column_ == Column::Pad)) return;
    Binding b;
    b.first = in;
    if (in.device == Input::Device::PadAxis && in.code >= SDL_GAMEPAD_AXIS_LEFT_TRIGGER) b.first.side = 0;
    captured_ = to_string(b);
}

std::optional<std::string> InputSystem::poll_capture() {
    if (!capture_active_) return std::nullopt;
    if (capture_cancelled_ || SDL_GetTicks() - capture_start_ > kCaptureMs) {
        capture_active_ = false;
        return std::nullopt;
    }
    if (!captured_.empty()) capture_active_ = false;
    return captured_;
}

Snapshot Sampler::sample(int player) {
    Snapshot out;
    if (player < 0 || player >= kPlayers) return out;
    const auto p = static_cast<std::size_t>(player);
    auto& seen = seen_[p];
    const std::size_t known = seen.size();
    seen.resize(input_.edges_.size());
    for (std::size_t i = known; i < seen.size(); ++i) seen[i] = {input_.edges_[i][p].presses, input_.edges_[i][p].releases};
    out.actions.resize(seen.size());
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const InputSystem::ActionEdges& e = input_.edges_[i][p];
        ActionState& s = out.actions[i];
        s.value = input_.value(static_cast<ActionId>(i), player);
        s.pressed = e.presses != seen[i].presses;
        s.released = e.releases != seen[i].releases;
        s.down = e.down || s.pressed;  // a tap shorter than a tick still is down for one
        if (s.pressed && s.value == 0.f && !input_.infos_[i].axis) s.value = 1.f;
        seen[i] = {e.presses, e.releases};
    }
    if (player == 0) {
        if (motion_started_) {
            out.mouse_dx = static_cast<float>(input_.motion_x_ - motion_[0]);
            out.mouse_dy = static_cast<float>(input_.motion_y_ - motion_[1]);
            out.touch_dx = static_cast<float>(input_.touch_x_ - motion_[2]);
            out.touch_dy = static_cast<float>(input_.touch_y_ - motion_[3]);
        }
        motion_ = {input_.motion_x_, input_.motion_y_, input_.touch_x_, input_.touch_y_};
        motion_started_ = true;
    }
    return out;
}

void Sampler::skip(int player) { (void)sample(player); }

}  // namespace sh::input
