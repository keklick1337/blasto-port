// Runs the screens: steps them 60 times a second, hands over from one to the next and draws the one that is there.
#pragma once

#include "app/screens/screen.h"
#include "input/input.h"

#include <memory>
#include <optional>
#include <string_view>

namespace blasto::app {

class ScreenRunner {
public:
    ScreenRunner(Services& services, view::TextureStore& textures, MenuSound& sound);

    Shell& shell() { return shell_; }
    FrontEndState& state() { return state_; }
    // For the menus over the game, which read the same keys.
    MenuInput read_input();
    void forget_presses() { sampler_.skip(0); }  // the key that opened a menu is not its first press

    void show(std::unique_ptr<Screen> screen);
    bool active() const { return screen_ != nullptr; }
    // For a touch screen, which has no key for it: the way back is not on the screen itself.
    bool has_back() const { return screen_ && screen_->has_back(); }
    bool plays_movie() const { return screen_ && screen_->plays_movie(); }
    void close() { screen_.reset(); }
    // A screen by name, for the console and pictures of tests; null when there is none.
    std::unique_ptr<Screen> make(std::string_view name);

    // The steps of one picture. An answer once the last screen of a row is finished.
    std::optional<Outcome> update(double seconds);
    void draw(const FrameInfo& frame);

private:
    Services& services_;
    view::ViewOptions view_options_;
    view::GameFonts fonts_;
    Shell shell_;
    FrontEndState state_;
    MenuActions actions_;
    sh::input::Sampler sampler_;
    view::Scene scene_;
    std::unique_ptr<Screen> screen_;
    double waiting_ = 0.0;  // seconds not stepped yet
};

}  // namespace blasto::app
