// The screens of the front end. A screen runs 60 steps a second, as the original's loop did, and says what follows it.
#pragma once

#include "app/screens/shell.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace blasto {
class World;
}

namespace blasto::app {

// Where the front end hands over to the rest of the program.
struct Outcome {
    enum class Kind { None, NewGame, LoadGame, Demo, Babes, Quit };
    Kind kind = Kind::None;
    std::filesystem::path save;  // LoadGame
};

class Screen {
public:
    virtual ~Screen() = default;
    virtual void step(Shell& shell, const MenuInput& input) = 0;
    virtual void draw(Shell& shell, view::Scene& scene) = 0;
    // Draws over the scene, straight on the canvas (movies).
    virtual void draw_over(Shell&) {}

    virtual bool has_back() const { return false; }
    virtual bool plays_movie() const { return false; }

    // Set by step() when this screen is finished.
    std::unique_ptr<Screen> next;
    Outcome outcome;
    bool finished = false;

protected:
    void go(std::unique_ptr<Screen> screen) {
        next = std::move(screen);
        finished = true;
    }
    void leave(Outcome::Kind kind, std::filesystem::path save = {}) {
        outcome = {kind, std::move(save)};
        finished = true;
    }
};

// What the front end remembers between its screens and between two games.
struct FrontEndState {
    bool game_finished = false;  // the game was won once: babes gallery and cheat codes (boot parameters AC, B4)
    std::uint32_t cheats = 0;    // Cheat bits entered on the title screen (boot parameter B8)
};

struct Cheat {
    char letter;
    std::uint32_t flag;
    unsigned short code[16];  // directions, 0 ends
};
const std::array<Cheat, 10>& cheats();  // [D_80079214]

// Warning and logos of the start, each two seconds, then the intro movie and the title.  // [80036FD4]
std::unique_ptr<Screen> make_boot_screen(FrontEndState& state);
std::unique_ptr<Screen> make_title_screen(FrontEndState& state, bool options_page = false);  // [80038578]
std::unique_ptr<Screen> make_sound_screen(FrontEndState& state, bool speech_page = false);   // [80039864]
std::unique_ptr<Screen> make_credits_screen(FrontEndState& state);                           // [8003BF38]
// Goes back to the title, or to its page of options.  // [8003BE34]
std::unique_ptr<Screen> make_load_screen(FrontEndState& state, std::string message = {}, bool from_options = false);
std::unique_ptr<Screen> make_load_screen_in_game();  // over the game; ends without a next screen
// A text that stays until a key is pressed; then the title.
std::unique_ptr<Screen> make_message_screen(FrontEndState& state, std::string text);
// Over the game; ends without a next screen. `picture`: a PNG to keep beside the saved game.
std::unique_ptr<Screen> make_save_screen(const World& world, std::vector<std::uint8_t> picture = {});
// While a level is loaded; at least for a moment. `ready` empty: it is there already.
std::unique_ptr<Screen> make_loading_screen(int picture, std::function<bool()> ready = {});
// The port's own pages; `controls`: opened at that one.
std::unique_ptr<Screen> make_options_screen(FrontEndState& state, bool controls);

}  // namespace blasto::app
