// The debug menu: what a developer can look at and change while a level is played. In the look of the settings, with a
// line of help for each entry (docs/DEBUG.md). It only asks: the world is changed by DebugAids within its next tick.
#pragma once

#include "app/game/debug_aids.h"
#include "app/game/debug_view.h"
#include "app/screens/list_menu.h"
#include "game/debug/debug_tools.h"

#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::app {

class DebugMenu {
public:
    // What the program around it does.
    struct Doors {
        std::function<World*()> world;                  // that is played; null: none
        std::function<bool()> may_leave;                // the level: not while it is tried from the editor
        std::function<void(s32 level, s32 start)> go;   // a new game begins there
        std::function<void(const std::string&)> movie;  // over the game
    };

    DebugMenu(Shell& shell, DebugAids& aids, DebugPicture& picture, Doors doors)
        : shell_(shell), aids_(aids), picture_(picture), doors_(std::move(doors)) {}

    static std::span<const std::string_view> page_names();  // for the console: "player", "level", ...
    // `page`: one of page_names(), or "" for the list of them.
    void open(std::string_view page = {});
    void close();
    bool is_open() const { return menu_.is_open(); }

    // One step, 60 a second.
    void step(const MenuInput& input);
    void draw(view::Scene& scene);

    // The game stands still behind the menu, unless it is to go on or something was asked of it. Asked before each
    // tick.
    bool lets_tick();
    bool stands_still() const { return is_open() && !runs_ && ticks_ == 0; }

private:
    MenuPage main_page();
    MenuPage player_page();
    MenuPage weapons_page();
    MenuPage level_page();
    MenuPage levels_page();
    MenuPage starts_page(debug::LevelStart level);
    MenuPage flags_page();
    MenuPage world_page();
    MenuPage spawn_page();
    MenuPage things_page(debug::ThingKind kind);
    MenuPage picture_page();
    MenuPage sound_page();
    MenuPage music_page();
    MenuPage speech_page(u32 file);
    MenuPage banks_page();
    MenuPage bank_page(int slot);
    MenuPage movies_page();
    MenuPage actors_page();
    MenuPage actor_page(EntityRef actor);
    MenuPage scripts_page();
    MenuPage owner_page(EntityRef owner, std::string title);
    MenuPage complaints_page();

    // Texts of gamedata/text by their key; the help of an entry is "<key>.tip".
    std::string text(std::string_view key) const;
    MenuPage page(std::string_view title) const;
    MenuLine line(std::string_view key) const;
    MenuLine enter(std::string_view key, std::function<MenuPage()> make);
    MenuLine toggle(std::string_view key, std::function<bool()> get, std::function<void(bool)> set);
    MenuLine flag(std::string_view key, bool& value);  // one of DebugAids or DebugPicture
    MenuLine fact(std::string_view key, std::function<std::string()> value) const;
    // Does it in the world, lets some ticks go by for it to be seen, and says so.
    MenuLine deed(std::string_view key, std::function<void(World&)> what);
    void ask(std::string what, std::function<void(World&)> action);
    void let_run(int ticks);
    void go(s32 level, s32 start = 0);
    void add_scripts(MenuPage& page, EntityRef owner) const;
    std::string on_off(bool on) const;
    std::string level_label(s32 level) const;
    const std::vector<debug::Thing>& things();

    World* world() const { return doors_.world(); }

    Shell& shell_;
    DebugAids& aids_;
    DebugPicture& picture_;
    Doors doors_;
    ListMenu menu_{20, 2};
    bool runs_ = false;
    int ticks_ = 0;
    s32 distance_ = 1500, radius_ = 5000;
    std::vector<debug::Thing> things_;  // of the level below
    s32 things_level_ = -1;
};

}  // namespace blasto::app
