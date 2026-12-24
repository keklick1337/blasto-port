// The menus over the running game: pause, options, continue, map. They only draw and ask; what the game does with an
// answer is in src/game/hud/menus.cpp.
#pragma once

#include "app/screens/list_menu.h"
#include "app/screens/options_pages.h"
#include "game/hud/menus.h"

#include <deque>
#include <optional>

namespace blasto::app {

class GameMenus {
public:
    explicit GameMenus(Shell& shell) : shell_(shell), pages_(shell, menu_) {}

    void reset();  // another world
    // One step, 60 a second.
    void step(const World& world, const MenuInput& input);
    void draw(World& world, view::Scene& scene);
    // A menu has the keys; the game is not to see them.
    bool active() const { return page_ != Menus::Page::None && page_ != Menus::Page::Title; }
    // Whether the game can go on now: it is not paused, or only by the pause menu, which is left then.
    bool resume() {
        if (page_ == Menus::Page::Pause) ask(MenuRequest::Resume);
        return !active() || page_ == Menus::Page::Pause;
    }

    // For a touch screen: a list that Escape would leave. Forms have a button for it.
    bool has_back() const {
        return (page_ == Menus::Page::Pause && menu_.is_open() && !menu_.is_form()) ||
               (page_ == Menus::Page::Continue && menu_.depth() > 1);
    }

    // The next answer for the game.
    std::optional<std::pair<MenuRequest, s32>> take_request();
    bool take_save_request() { return std::exchange(save_, false); }
    bool take_load_request() { return std::exchange(load_, false); }
    // A line at the bottom for two seconds: "GAME SAVED".
    void notify(std::string text) { notice_ = std::move(text), notice_steps_ = 120; }

private:
    MenuPage pause_page();
    MenuPage quit_page();
    MenuPage continue_page();
    void ask(MenuRequest request, s32 value = 0) { requests_.push_back({request, value}); }
    void draw_counts(view::Scene& scene) const;
    void draw_map(World& world, view::Scene& scene);
    std::string prompt(std::string_view action) const;

    Shell& shell_;
    ListMenu menu_{20, 2};
    OptionsPages pages_;
    Menus::Page page_ = Menus::Page::None;
    bool can_return_ = false;
    int time_ = 0, map_steps_ = 0;
    struct Counts {
        int babes_saved = 0, babes_left = 0, enemies_killed = 0, enemies_left = 0, lives = 0, continues = 0;
    } counts_;
    std::deque<std::pair<MenuRequest, s32>> requests_;
    bool save_ = false, load_ = false;
    std::string notice_;
    int notice_steps_ = 0;
};

}  // namespace blasto::app
