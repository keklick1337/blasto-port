#include "engine/devtools/console_overlay.h"

#include "engine/console/instance.h"
#include "engine/desktop/clipboard.h"
#include "engine/log/sh_log.h"
#include "render/text/font.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sh::devtools {

namespace con = console;

namespace {

con::Console* drain_target = nullptr;

con::Level level_of(int level) {
    switch (level) {
        case SH_LOGLV_ERROR: return con::Level::Error;
        case SH_LOGLV_WARN: return con::Level::Warn;
        case SH_LOGLV_INFO: return con::Level::Info;
        case SH_LOGLV_DEBUG:
        case SH_LOGLV_TRACE: return con::Level::Debug;
        default: return con::Level::Plain;
    }
}

void drain_line(const char* text, int level, int) {
    if (drain_target) drain_target->print(level_of(level), text);
}

// The journal keeps lines of the console's category out of the scrollback, so nothing shows twice.
class LoggedOutput final : public con::Output {
public:
    explicit LoggedOutput(con::Console& console) : console_(console) {}
    void print(con::Level level, std::string_view line) override {
        console_.print(level, line);
        SH_LOG_INFO(CONSOLE, "%.*s", static_cast<int>(line.size()), line.data());
    }

private:
    con::Console& console_;
};

std::optional<con::Key> key_of(SDL_Scancode code) {
    switch (code) {
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER: return con::Key::Enter;
        case SDL_SCANCODE_TAB: return con::Key::Tab;
        case SDL_SCANCODE_UP: return con::Key::Up;
        case SDL_SCANCODE_DOWN: return con::Key::Down;
        case SDL_SCANCODE_LEFT: return con::Key::Left;
        case SDL_SCANCODE_RIGHT: return con::Key::Right;
        case SDL_SCANCODE_HOME: return con::Key::Home;
        case SDL_SCANCODE_END: return con::Key::End;
        case SDL_SCANCODE_PAGEUP: return con::Key::PageUp;
        case SDL_SCANCODE_PAGEDOWN: return con::Key::PageDown;
        case SDL_SCANCODE_BACKSPACE: return con::Key::Backspace;
        case SDL_SCANCODE_DELETE: return con::Key::Delete;
        case SDL_SCANCODE_ESCAPE: return con::Key::Escape;
        default: return std::nullopt;
    }
}

}  // namespace

ConsoleOverlay::ConsoleOverlay(con::Registry& registry) : console_(registry) {
    con::register_builtin_commands(registry);
    console_.register_console_commands();
    con::set_active_output(&console_);
    console_.clipboard_get = [] { return desktop::clipboard_get(); };
    console_.clipboard_set = [](const std::string& text) { return desktop::clipboard_put(text); };
    console_.run_line = [this](std::string_view line) { return execute(std::string(line)); };
}

ConsoleOverlay::~ConsoleOverlay() {
    if (con::active_output() == &console_) con::set_active_output(nullptr);
}

void ConsoleOverlay::set_open(bool open) {
    if (open == open_) return;
    open_ = open;
    selecting_ = false;
    if (open) {
        console_.editor_mut().clear();
        console_.refresh();
        console_.close_popup();
        console_.set_scroll(0);
    }
    // Text input only while it is wanted: an input method must not swallow the game's keys.
    if (window_) (void)(open ? SDL_StartTextInput(window_) : SDL_StopTextInput(window_));
}

bool ConsoleOverlay::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN: {
            swallow_text_ = false;
            if (event.key.scancode == SDL_SCANCODE_GRAVE && enabled_) {
                if (!event.key.repeat) set_open(!open_);
                swallow_text_ = true;  // the character of the key itself
                return true;
            }
            if (!open_) return false;
            con::Mods mods;
            // AltGr comes as Left Ctrl + Right Alt on Windows and types symbols: not a Ctrl chord.
            mods.ctrl = (event.key.mod & SDL_KMOD_CTRL) != 0 && (event.key.mod & SDL_KMOD_RALT) == 0;
            mods.shift = (event.key.mod & SDL_KMOD_SHIFT) != 0;
            mods.alt = (event.key.mod & SDL_KMOD_LALT) != 0;
            if (mods.ctrl && event.key.scancode >= SDL_SCANCODE_A && event.key.scancode <= SDL_SCANCODE_Z) {
                console_.on_ctrl_char(static_cast<char>('a' + (event.key.scancode - SDL_SCANCODE_A)));
                return true;
            }
            if (const auto key = key_of(event.key.scancode)) {
                if (*key == con::Key::Escape && !console_.popup_open() && console_.editor().empty()) set_open(false);
                else console_.on_key(*key, mods);
            }
            // Function keys go on to the program (screenshots, fullscreen).
            return event.key.scancode < SDL_SCANCODE_F1 || event.key.scancode > SDL_SCANCODE_F12;
        }
        case SDL_EVENT_KEY_UP: return false;  // the game must see keys go up
        case SDL_EVENT_TEXT_INPUT:
            if (!open_) return false;
            if (!swallow_text_) console_.on_text(event.text.text);
            swallow_text_ = false;
            return true;
        case SDL_EVENT_MOUSE_WHEEL:
            if (!open_) return false;
            console_.on_wheel(static_cast<int>(std::lround(event.wheel.y * 3.f)));
            return true;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (!open_) return false;
            if (event.button.button == SDL_BUTTON_LEFT) mouse_down(event.button.x, event.button.y, event.button.clicks);
            else if (event.button.button == SDL_BUTTON_RIGHT) (void)console_.copy_selection();
            return true;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT) selecting_ = false;
            return false;
        case SDL_EVENT_MOUSE_MOTION:
            if (!open_) return false;
            if (selecting_)
                if (const auto at = view_.drag_test(event.motion.x * pixels_per_point_, event.motion.y * pixels_per_point_))
                    console_.select_update(*at);
            return true;
        default: return false;
    }
}

void ConsoleOverlay::mouse_down(float x, float y, int clicks) {
    const auto hit = view_.hit_test(x * pixels_per_point_, y * pixels_per_point_);
    if (!hit) {
        console_.select_clear();
        return;
    }
    const int kind = (clicks - 1) % 3;
    if (kind == 1) console_.select_word(*hit);
    else if (kind == 2) console_.select_line(*hit);
    else console_.select_begin(*hit);
    selecting_ = kind == 0;
}

bool ConsoleOverlay::run(std::string_view line) {
    const std::string text(line);
    if (text.find_first_not_of(" \t\r\n") == std::string::npos) return true;
    drain_target = &console_;
    ShLog_ConsoleDrain(drain_line);  // lines logged before the command belong above its output
    console_.print(con::Level::Command, "> " + text);
    return execute(text);
}

bool ConsoleOverlay::execute(const std::string& text) {
    SH_LOG_INFO(CONSOLE, "> %s", text.c_str());
    LoggedOutput out(console_);
    con::Output* const outer = con::active_output();
    con::set_active_output(&out);
    const bool ok = console_.registry().execute(text, out);
    con::set_active_output(outer);
    return ok;
}

void ConsoleOverlay::update(double seconds) {
    drain_target = &console_;
    ShLog_ConsoleDrain(drain_line);
    time_ += seconds;
    const float step = static_cast<float>(seconds) * 9.f;
    slide_ = open_ ? std::min(1.f, slide_ + step) : std::max(0.f, slide_ - step);
}

void ConsoleOverlay::draw(frame::Renderer& renderer) {
    if (slide_ <= 0.f || font_failed_) return;
    const auto w = static_cast<float>(renderer.window_width());
    const auto h = static_cast<float>(renderer.window_height());
    int points = 0;
    if (window_) SDL_GetWindowSize(window_, &points, nullptr);
    pixels_per_point_ = points > 0 ? w / static_cast<float>(points) : 1.f;

    const float em = scale_ > 0 ? static_cast<float>(scale_ * 8) : std::clamp(std::round(h / 45.f), 12.f, 32.f);
    if (!atlas_ || atlas_->pixel_height() != em) {
        auto built = con::FontAtlas::build(text::builtin_mono_font(), em);
        if (!built) {
            SH_WARN("[CONSOLE] no font: %s", built.error().c_str());
            font_failed_ = true;
            return;
        }
        atlas_.emplace(std::move(built.value()));
        std::vector<std::uint8_t> rgba(atlas_->pixels().size() * 4, 255);
        for (std::size_t i = 0; i < atlas_->pixels().size(); ++i) rgba[i * 4 + 3] = atlas_->pixels()[i];
        if (texture_) renderer.textures().destroy(texture_);
        gfx::TextureOptions options;
        options.mips = false;
        options.wrap_u = options.wrap_v = gfx::Wrap::Clamp;
        options.filtering = gfx::Filtering::Nearest;
        options.name = "console font";
        texture_ = renderer.textures().create(static_cast<int>(atlas_->width()), static_cast<int>(atlas_->height()), rgba,
                                              options);
    }
    con::ViewParams params;
    params.width = w;
    params.height = h;
    params.slide = slide_;
    params.time_seconds = time_;
    params.show_caret = open_;
    const con::DrawList list = view_.build(console_, *atlas_, params);
    for (const con::Quad& q : list.quads) {
        const draw2d::Color color = draw2d::Color::rgb(q.rgba >> 8, static_cast<float>(q.rgba & 255) / 255.f);
        renderer.overlay().quad(texture_, {{{q.x, q.y, q.u0, q.v0, color},
                                            {q.x + q.w, q.y, q.u1, q.v0, color},
                                            {q.x, q.y + q.h, q.u0, q.v1, color},
                                            {q.x + q.w, q.y + q.h, q.u1, q.v1, color}}});
    }
}

}  // namespace sh::devtools
