// The port's own options: picture, sound, controls, game, mods. Opened from the title and from the pause menu.
#pragma once

#include "app/screens/list_menu.h"
#include "input/input.h"

#include <utility>

namespace blasto::app {

// Of the setting field_of_view: from left to right at 16:9.
inline constexpr int kOriginalFieldOfView = 94;

// Registers the settings of the game that src/app/settings.h does not have.
void add_game_settings(sh::config::Config& config);

class OptionsPages {
public:
    OptionsPages(Shell& shell, ListMenu& menu) : shell_(shell), menu_(menu) {}

    ListMenu::MakePage first();  // the list of pages
    ListMenu::MakePage sound();
    ListMenu::MakePage controls();
    // True while a new key is asked for: the menu must not see the input then.
    bool step_capture();

private:
    using Column = sh::input::InputSystem::Column;
    using Values = std::vector<std::pair<std::string, std::string>>;  // of the setting; as it is shown

    MenuPage main_page();
    MenuPage video_page();
    MenuPage picture_page();
    MenuPage sound_page();
    MenuPage controls_page();
    MenuPage touch_page();
    MenuPage keyboard_page();
    MenuPage gamepad_page();
    void add_keys(MenuPage& page, Column column);
    MenuLine default_keys(std::string_view label, Column column);
    MenuPage game_page();
    MenuPage language_page();
    MenuPage mods_page();

    MenuLine enter(std::string_view label, MenuPage (OptionsPages::*page)());
    MenuLine toggle(std::string_view label, std::string setting);
    MenuLine percent(std::string_view label, std::string setting, double step, double scale = 1.0);
    MenuLine number(std::string_view label, std::string setting, double step);
    MenuLine choice(std::string_view label, std::string setting, Values values);
    void add_key_line(MenuPage& page, sh::input::ActionId action, Column column, int sign, std::string_view label);
    void bind(const std::string& text);

    Shell& shell_;
    ListMenu& menu_;
    sh::input::ActionId capture_action_ = -1;  // the action that waits for its key
    Column capture_column_ = Column::Keys;
    int capture_sign_ = 0;  // which way of an axis, 0 = a button
    std::size_t capture_cell_ = 0;  // its first or its second one
};

}  // namespace blasto::app
