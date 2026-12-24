// The console on the screen: the key ~ slides it down over the picture; keyboard, text and mouse go to it while it is
// open. Commands typed there, given on the command line and run by scripts all go through run().
#pragma once

#include "engine/console/console.h"
#include "engine/console/console_view.h"
#include "engine/console/font_atlas.h"
#include "render/frame/renderer.h"

#include <filesystem>
#include <optional>
#include <string_view>

union SDL_Event;
struct SDL_Window;

namespace sh::devtools {

class ConsoleOverlay {
public:
    explicit ConsoleOverlay(console::Registry& registry);
    ~ConsoleOverlay();

    console::Console& console() { return console_; }
    const console::Console& console() const { return console_; }
    void attach(SDL_Window* window) { window_ = window; }

    // True when the event was the console's: it must not reach the game.
    bool handle(const SDL_Event& event);
    bool open() const { return open_; }
    void set_open(bool open);
    void set_scale(int scale) { scale_ = scale; }     // text height = scale * 8 pixels; 0 follows the window
    void set_enabled(bool enabled) { enabled_ = enabled; }  // whether ~ opens it

    // Runs a line as if typed. What it prints also goes to the log.
    bool run(std::string_view line);

    // Moves the log's lines into the console; every frame.
    void update(double seconds);
    void draw(frame::Renderer& renderer);

private:
    bool execute(const std::string& line);
    void mouse_down(float x, float y, int clicks);

    console::Console console_;
    console::ConsoleView view_;
    std::optional<console::FontAtlas> atlas_;
    gfx::TextureId texture_;
    SDL_Window* window_ = nullptr;
    int scale_ = 0;
    float slide_ = 0.f, pixels_per_point_ = 1.f;
    double time_ = 0.0;
    bool open_ = false, enabled_ = true, selecting_ = false, swallow_text_ = false, font_failed_ = false;
};

}  // namespace sh::devtools
