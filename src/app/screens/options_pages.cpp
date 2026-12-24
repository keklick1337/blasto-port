#include "app/screens/options_pages.h"

#include "app/screens/controls.h"
#include "app/screens/screen.h"
#include "engine/mods/mods_admin.h"
#include "engine/platform/phone.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace blasto::app {

namespace {

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

// The name of a key in the wide forms of the signs that the game's font has other pictures for.
std::string shown_key(const std::string& name) {
    std::string text;
    for (const char c : name) {
        if (std::string_view("+#$&\\").find(c) == std::string_view::npos) text += c;
        else text += {'\xEF', '\xBC', static_cast<char>(0x80 + c - 0x20)};
    }
    return text;
}

}  // namespace

void add_game_settings(sh::config::Config& c) {
    c.add_int("verbosity", 10, 0, 10, "How much Blasto talks.");
    c.add_bool("health_display", false, "The health bar stays on the screen.");
    c.add_bool("autosave", true, "Save by itself when a level begins and at save points.");
    c.add_bool("debug_menu", false, "Developer aids: F10 opens the debug menu while playing (docs/DEBUG.md).");
    c.add_bool("invert_swim", false, "With the original controls: up dives and down rises in water and with the jet pack.");
    c.add_bool("invert_look", false, "The mouse and a finger look the other way up.");
    c.add_bool("invert_stick", false, "The stick looks the other way up.");
    c.add_string("control_style", "modern",
                 "modern: the mouse or the right stick turns the view and Blasto runs where it looks; original: Blasto turns "
                 "with left and right.",
                 {"modern", "original"});
    c.add_float("stick_sensitivity", 1.f, 0.2f, 4.f, "How fast the right stick turns the view.");
    c.add_bool("crosshair", true, "With the modern controls: a mark where the shots go.");
    c.add_string("aim_help", "auto",
                 "Shots find a target near the crosshair, as the original's do. auto: with a controller or a finger, not with the mouse.",
                 {"auto", "on", "off"});
    c.add_int("field_of_view", kOriginalFieldOfView, 70, 120,
              "Angle of the picture from left to right at 16:9, in degrees; 94 is the original's.");
}

ListMenu::MakePage OptionsPages::first() {
    return [this] { return main_page(); };
}

ListMenu::MakePage OptionsPages::sound() {
    return [this] { return sound_page(); };
}

ListMenu::MakePage OptionsPages::controls() {
    return [this] { return controls_page(); };
}

MenuLine OptionsPages::enter(std::string_view label, MenuPage (OptionsPages::*page)()) {
    return {.label = shell_.tr(label), .choose = [this, page] { menu_.enter([this, page] { return (this->*page)(); }); }};
}

MenuLine OptionsPages::toggle(std::string_view label, std::string setting) {
    return {.label = shell_.tr(label),
            .value = [this, setting] { return shell_.tr(shell_.on(setting) ? "ON" : "OFF"); },
            .change = [this, setting](int) { shell_.set(setting, shell_.on(setting) ? 0 : 1); }};
}

MenuLine OptionsPages::percent(std::string_view label, std::string setting, double step, double scale) {
    const auto now = [this, setting] { return std::atof(shell_.text(setting).c_str()); };
    const auto put = [this, setting, step](double steps) {
        char text[32];
        std::snprintf(text, sizeof text, "%.4g", steps * step);
        shell_.set(setting, text);
    };
    double least = 0.0, most = 100.0;
    const sh::config::Variable* variable = shell_.services.config.find(setting);
    if (const auto* v = dynamic_cast<const sh::config::IntVar*>(variable)) least = v->minimum(), most = v->maximum();
    if (const auto* v = dynamic_cast<const sh::config::FloatVar*>(variable)) least = v->minimum(), most = v->maximum();
    // Nobody wants the last two thirds of the way: the console sets them.
    if (setting == "mouse_sensitivity" || setting == "touch_sensitivity") most = 3.0;
    return {.label = shell_.tr(label),
            .value = [now, scale] { return std::to_string(std::lround(now() * scale)) + "%"; },
            .change = [now, put, step](int way) { put(std::round(now() / step) + way); },
            .slider = MenuLine::Slider{
                .get = [now, least, most] { return static_cast<float>((now() - least) / (most - least)); },
                .set =
                    [now, put, step, least, most](float at) {
                        const double steps = std::round((least + at * (most - least)) / step);
                        if (steps != std::round(now() / step)) put(steps);
                    }}};
}

MenuLine OptionsPages::number(std::string_view label, std::string setting, double step) {
    MenuLine line = percent(label, setting, step);
    line.value = [this, setting] { return shell_.text(setting); };
    return line;
}

MenuLine OptionsPages::choice(std::string_view label, std::string setting, Values values) {
    const auto find = [this, setting, values] {
        const auto it = std::find_if(values.begin(), values.end(),
                                     [now = shell_.text(setting)](const auto& v) { return v.first == now; });
        return it == values.end() ? -1 : static_cast<int>(it - values.begin());
    };
    return {.label = shell_.tr(label),
            .value =
                [this, setting, values, find] {
                    const int i = find();
                    return i < 0 ? upper(shell_.text(setting)) : shell_.tr(values[static_cast<std::size_t>(i)].second);
                },
            .change =
                [this, setting, values, find](int way) {
                    const int count = static_cast<int>(values.size()), i = find();
                    shell_.set(setting, values[static_cast<std::size_t>(i < 0 ? 0 : (i + way + count) % count)].first);
                }};
}

MenuPage OptionsPages::main_page() {
    MenuPage page{.title = shell_.tr("SETTINGS"),
                  .lines = {enter("VIDEO", &OptionsPages::video_page), enter("PICTURE", &OptionsPages::picture_page),
                            enter("SOUND", &OptionsPages::sound_page), enter("CONTROLS", &OptionsPages::controls_page),
                            enter("GAME", &OptionsPages::game_page), enter("MODS", &OptionsPages::mods_page)},
                  .form = true};
    if (shell_.open_editor) page.lines.push_back({.label = shell_.tr("LEVEL EDITOR"), .choose = shell_.open_editor});
    if (shell_.open_debug_menu && shell_.on("debug_menu"))
        page.lines.push_back({.label = shell_.tr("DEBUG MENU"), .choose = shell_.open_debug_menu});
    return page;
}

MenuPage OptionsPages::video_page() {
    MenuPage page{.title = shell_.tr("VIDEO"),
            .lines = {
                choice("SCREEN", "fullscreen", {{"off", "WINDOW"}, {"desktop", "FULL SCREEN"}, {"exclusive", "EXCLUSIVE"}}),
                choice("ASPECT", "aspect",
                       {{"auto", "WINDOW"}, {"4:3", "4:3"}, {"16:9", "16:9"}, {"16:10", "16:10"}, {"21:9", "21:9"}}),
                choice("RESOLUTION", "render_height",
                       {{"0", "WINDOW"}, {"240", "240"}, {"480", "480"}, {"720", "720"}, {"1080", "1080"}, {"1440", "1440"},
                        {"2160", "2160"}}),
                percent("RENDER SCALE", "render_scale", 0.25, 100.0),
                choice("VSYNC", "vsync", {{"on", "ON"}, {"off", "OFF"}, {"adaptive", "ADAPTIVE"}}),
                choice("FRAME LIMIT", "fps_cap",
                       {{"0", "OFF"}, {"30", "30"}, {"60", "60"}, {"90", "90"}, {"120", "120"}, {"144", "144"}, {"165", "165"},
                        {"240", "240"}}),
                choice("SMOOTH EDGES", "msaa", {{"0", "OFF"}, {"2", "2X"}, {"4", "4X"}, {"8", "8X"}}),
                choice("TEXTURES", "texture_filtering",
                       {{"nearest", "SHARP"}, {"bilinear", "BILINEAR"}, {"trilinear", "TRILINEAR"},
                        {"anisotropic", "ANISOTROPIC"}}),
                number("FIELD OF VIEW", "field_of_view", 2),
                percent("DRAW DISTANCE", "draw_distance", 0.25, 100.0), toggle("SOFT DISTANCE", "distance_fade"),
                choice("SHOW FPS", "show_fps", {{"0", "OFF"}, {"1", "ON"}, {"2", "TIMES"}, {"3", "PROFILER"}})}, .form = true};
    if (!sh::phone::kPhone) return page;
    // The whole screen is the only window, and it has its own rates.
    Values rates{{"30", "30"}};
    for (const int rate : sh::phone::refresh_rates())
        if (rate > 30) rates.push_back({std::to_string(rate), std::to_string(rate)});
    page.lines[5] = choice("FRAME LIMIT", "fps_cap", rates);
    page.lines.erase(page.lines.begin() + 4);  // the system always waits for the display
    page.lines.erase(page.lines.begin());
    return page;
}

MenuPage OptionsPages::picture_page() {
    // A choice of settings at once: the console's picture, or what the hardware of today can do with it.
    const auto style = [this](std::string_view label, const char* preset, const char* aspect) {
        return MenuLine{.label = shell_.tr(label), .choose = [this, preset, aspect] {
                            if (shell_.services.apply_preset) shell_.services.apply_preset(preset);
                            shell_.set("aspect", aspect);
                        }};
    };
    return {.title = shell_.tr("PICTURE"),
            .lines = {style("LIKE THE ORIGINAL", "original", "4:3"),
                      style("ENHANCED", "enhanced", "auto"),
                      choice("FILTER", "look",
                             {{"none", "OFF"}, {"crt", "CRT"}, {"scanlines", "SCANLINES"}, {"vignette", "VIGNETTE"},
                              {"grain", "GRAIN"}, {"sharpen", "SHARPEN"}, {"retro", "RETRO"}, {"cinematic", "CINEMATIC"}}),
                      percent("GLOW", "bloom", 0.1, 100.0), percent("BRIGHTNESS", "brightness", 0.05, 100.0),
                      percent("CONTRAST", "contrast", 0.05, 100.0), percent("COLOUR", "saturation", 0.05, 100.0),
                      percent("GAMMA", "gamma", 0.05, 100.0), toggle("SMOOTH SCALING", "smooth_scaling"),
                      toggle("SMOOTH LETTERS", "smooth_text"), toggle("CLEAR GLASS", "clear_glass")}, .form = true};
}

MenuPage OptionsPages::sound_page() {
    return {.title = shell_.tr("SOUND"),
            .lines = {percent("EVERYTHING", "volume_master", 5), percent("SOUND VOLUME", "volume_effects", 5),
                      percent("MUSIC VOLUME", "volume_music", 5), percent("DIALOG VOLUME", "volume_speech", 5),
                      percent("MOVIE VOLUME", "volume_movies", 5), number("VERBOSITY", "verbosity", 1),
                      {.label = shell_.tr("MODE"),
                       .value = [this] { return shell_.tr(shell_.on("mono") ? "MONO" : "STEREO"); },
                       .change = [this](int) { shell_.set("mono", shell_.on("mono") ? 0 : 1); }}}, .form = true};
}

MenuPage OptionsPages::controls_page() {
    const bool modern = shell_.text("control_style") == "modern";
    MenuLine style = choice("STYLE", "control_style", {{"modern", "MODERN"}, {"original", "ORIGINAL"}});
    style.change = [this, change = style.change](int way) {
        change(way);
        menu_.refresh();  // each has lines of its own
    };
    MenuPage page{.title = shell_.tr("CONTROLS"), .lines = {std::move(style)}, .form = true};
    int screens = 0;
    SDL_free(SDL_GetTouchDevices(&screens));
    if (sh::phone::kPhone || screens > 0 || shell_.text("touch_controls") == "on")
        page.lines.push_back(enter("TOUCH SCREEN", &OptionsPages::touch_page));
    page.lines.push_back(enter("KEYBOARD AND MOUSE", &OptionsPages::keyboard_page));
    page.lines.push_back(enter("GAMEPAD", &OptionsPages::gamepad_page));
    if (modern) {
        page.lines.push_back(toggle("CROSSHAIR", "crosshair"));
        page.lines.push_back(choice("AIM HELP", "aim_help",
                                    {{"auto", sh::phone::kPhone ? "AUTOMATIC" : "GAMEPAD"}, {"on", "ON"}, {"off", "OFF"}}));
    } else {
        page.lines.push_back(toggle("INVERT SWIMMING", "invert_swim"));
    }
    page.lines.push_back({.label = shell_.tr("DEFAULT CONTROLS"), .choose = [this] {
                              shell_.services.input.reset_bindings();
                              menu_.say(shell_.tr("DONE"));
                          }});
    return page;
}

MenuPage OptionsPages::keyboard_page() {
    MenuPage page{.title = shell_.tr("KEYBOARD AND MOUSE"),
                  .lines = {percent("MOUSE SPEED", "mouse_sensitivity", 0.05, 100.0), toggle("INVERT LOOK", "invert_look")},
                  .note = shell_.tr(capture_action_ >= 0 ? "PRESS THE NEW KEY" : "DELETE REMOVES A KEY"),
                  .form = true};
    add_keys(page, Column::Keys);
    page.lines.push_back(default_keys("DEFAULT KEYS", Column::Keys));
    return page;
}

MenuPage OptionsPages::gamepad_page() {
    auto& input = shell_.services.input;
    MenuPage page{.title = shell_.tr("GAMEPAD"),
                  .lines = {{.label = shell_.tr("CONNECTED"),
                             .value =
                                 [this] {
                                     const auto& pads = shell_.services.input;
                                     return pads.pad_count() == 0 ? shell_.tr("NO") : upper(shown_key(pads.pad_name(0)));
                                 }},
                            percent("STICK SPEED", "stick_sensitivity", 0.1, 100.0), toggle("INVERT LOOK", "invert_stick"),
                            percent("DEAD ZONE", "pad_dead_zone", 2)},
                  .form = true};
    // Which stick walks is in the bindings of the four axes.
    const auto swapped = [&input] {
        const auto& walks = input.bindings(input.find("move_x"), Column::Pad);
        return !walks.empty() && walks[0].first.code == SDL_GAMEPAD_AXIS_RIGHTX;
    };
    page.lines.push_back({.label = shell_.tr("SWAP STICKS"),
                          .value = [this, swapped] { return shell_.tr(swapped() ? "ON" : "OFF"); },
                          .change =
                              [&input, swapped](int) {
                                  const char *left[2] = {"pad:leftx", "-pad:lefty"}, *right[2] = {"pad:rightx", "-pad:righty"};
                                  const bool now = !swapped();
                                  (void)input.bind(input.find("move_x"), Column::Pad, (now ? right : left)[0]);
                                  (void)input.bind(input.find("move_y"), Column::Pad, (now ? right : left)[1]);
                                  (void)input.bind(input.find("look_x"), Column::Pad, (now ? left : right)[0]);
                                  (void)input.bind(input.find("look_y"), Column::Pad, (now ? left : right)[1]);
                              }});
    page.lines.push_back(toggle("VIBRATION", "rumble"));
    page.lines.push_back(choice("BUTTON NAMES", "pad_names",
                                {{"auto", "AUTOMATIC"}, {"xbox", "XBOX"}, {"playstation", "PLAYSTATION"}, {"nintendo", "NINTENDO"}}));
    const sh::input::Input remove{sh::input::Input::Device::PadButton, SDL_GAMEPAD_BUTTON_WEST, 0};
    page.note = capture_action_ >= 0
                    ? shell_.tr("PRESS THE NEW BUTTON")
                    : "DELETE, " + shell_.tr(upper(sh::input::InputSystem::label(remove, input.pad_family(0)))) + ": " + shell_.tr("REMOVE");
    add_keys(page, Column::Pad);
    page.lines.push_back(default_keys("DEFAULT BUTTONS", Column::Pad));
    return page;
}

MenuPage OptionsPages::touch_page() {
    return {.title = shell_.tr("TOUCH SCREEN"),
            .lines = {choice("BUTTONS", "touch_controls", {{"auto", "AUTOMATIC"}, {"on", "ALWAYS ON"}, {"off", "OFF"}}),
                      {.label = shell_.tr("ARRANGE THE BUTTONS"),
                       .choose = [this] { if (shell_.arrange_touch) shell_.arrange_touch(); }},
                      percent("SIZE", "touch_scale", 0.05, 100.0), percent("OPACITY", "touch_opacity", 0.05, 100.0),
                      percent("LOOK SPEED", "touch_sensitivity", 0.05, 100.0), toggle("INVERT LOOK", "invert_look"),
                      toggle("HAPTICS", "touch_haptics")}, .form = true};
}

// Of the keyboard and the mouse, or of the controller; the other column stays.
MenuLine OptionsPages::default_keys(std::string_view label, Column column) {
    return {.label = shell_.tr(label), .choose = [this, column] {
                auto& input = shell_.services.input;
                for (std::size_t i = 0; i < input.actions().size(); ++i) {
                    const auto& action = input.actions()[i];
                    (void)input.bind(static_cast<sh::input::ActionId>(i), column, column == Column::Keys ? action.keys : action.pad);
                }
                menu_.say(shell_.tr("DONE"));
            }};
}

void OptionsPages::add_keys(MenuPage& page, Column column) {
    const auto& actions = shell_.services.input.actions();
    const bool modern = shell_.text("control_style") == "modern";
    std::vector<std::string_view> groups;  // in the order of their first actions
    for (const auto& action : actions) {
        if (action.group == "Menus" || action.group == "Pad" || action.group == "Engine") continue;
        if (action.group == kAfloatGroup && !modern) continue;  // the directions do it there
        if (std::find(groups.begin(), groups.end(), action.group) == groups.end()) groups.push_back(action.group);
    }
    for (const std::string_view group : groups) {
        page.lines.push_back({.label = shell_.tr(upper(std::string(group))), .heading = true});
        for (std::size_t i = 0; i < actions.size(); ++i) {
            const auto id = static_cast<sh::input::ActionId>(i);
            const auto& action = actions[i];
            if (action.group != group) continue;
            if (!action.axis) {
                add_key_line(page, id, column, 0, action.label);
            } else if (column == Column::Keys && action.id == "move_x") {  // the sticks of a controller stay with the axes
                add_key_line(page, id, column, -1, "Move left");
                add_key_line(page, id, column, 1, "Move right");
            } else if (column == Column::Keys && action.id == "move_y") {
                add_key_line(page, id, column, 1, "Move forward");
                add_key_line(page, id, column, -1, "Move back");
            }
        }
    }
}

void OptionsPages::add_key_line(MenuPage& page, sh::input::ActionId action, Column column, int sign, std::string_view label) {
    using sh::input::Binding;
    constexpr std::size_t kCells = 2;
    // The bindings of this way of the action, as they stand in the list of all.
    const auto places = [this, action, column, sign] {
        std::vector<std::size_t> at;
        const auto& list = shell_.services.input.bindings(action, column);
        for (std::size_t i = 0; i < list.size(); ++i)
            if (sign == 0 || list[i].sign == sign) at.push_back(i);
        return at;
    };
    MenuLine line{.label = upper(shell_.tr(label))};
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        const auto name = [this, places, action, column, sign, cell]() -> std::string {
            if (capture_action_ == action && capture_sign_ == sign && capture_cell_ == cell) return "...";
            const auto at = places();
            if (cell >= at.size()) return "-";
            const auto& input = shell_.services.input;
            const auto family = input.pad_family(0);
            const Binding& b = input.bindings(action, column)[at[cell]];
            const auto one = [&](const sh::input::Input& in) {
                const std::string text = upper(shown_key(sh::input::InputSystem::label(in, family)));
                // They stand on the controller like this; the menus have other words in the same letters.
                const bool printed = in.device == sh::input::Input::Device::PadButton &&
                                     (in.code == SDL_GAMEPAD_BUTTON_BACK || in.code == SDL_GAMEPAD_BUTTON_START);
                return printed ? text : shell_.tr(text);
            };
            std::string text = one(b.first);
            if (b.second.device != sh::input::Input::Device::None) text = one(b.second) + " \uFF0B " + text;
            // The console may have given it more than fit here.
            return cell + 1 == kCells && at.size() > kCells ? text + "..." : text;
        };
        const auto start = [this, action, column, sign, cell] {
            capture_action_ = action;
            capture_column_ = column;
            capture_sign_ = sign;
            capture_cell_ = cell;
            shell_.services.input.begin_capture(column);
            menu_.refresh();
        };
        const auto clear = [this, places, action, column, cell] {
            const auto at = places();
            if (cell >= at.size()) return;
            std::vector<Binding> list = shell_.services.input.bindings(action, column);
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(at[cell]));
            (void)shell_.services.input.bind(action, column, sh::input::to_string(list));
        };
        line.cells.push_back({name, start, clear});
    }
    page.lines.push_back(std::move(line));
}

// The new key takes the place of the old one, and is taken from another action of the game that has it.
void OptionsPages::bind(const std::string& text) {
    using sh::input::Binding;
    auto& input = shell_.services.input;
    const auto parsed = sh::input::parse_bindings(text);
    if (!parsed || parsed.value().empty()) return;
    Binding fresh = parsed.value().front();
    const auto same = [&fresh](const Binding& b) { return b.first == fresh.first && b.second == fresh.second; };
    const auto& mine = input.actions()[static_cast<std::size_t>(capture_action_)];
    for (const sh::input::ActionId user : input.users_of(fresh)) {
        const auto& other = input.actions()[static_cast<std::size_t>(user)];
        if (user == capture_action_ || other.group == "Menus" || other.group == "Pad" || GameActions::may_share(mine, other)) continue;
        std::vector<Binding> keep = input.bindings(user, capture_column_);
        std::erase_if(keep, same);
        (void)input.bind(user, capture_column_, sh::input::to_string(keep));
        menu_.say(shell_.tr("TAKEN FROM") + ": " + upper(shell_.tr(other.label)));
    }
    fresh.sign = capture_sign_ != 0 ? capture_sign_ : 1;
    std::vector<Binding> list;
    std::size_t cell = 0;
    bool placed = false;
    for (const Binding& b : input.bindings(capture_action_, capture_column_)) {
        const bool here = (capture_sign_ == 0 || b.sign == capture_sign_) && cell++ == capture_cell_;
        if (here) list.push_back(fresh), placed = true;
        else if (!same(b)) list.push_back(b);
    }
    if (!placed) list.push_back(fresh);
    (void)input.bind(capture_action_, capture_column_, sh::input::to_string(list));
}

bool OptionsPages::step_capture() {
    if (capture_action_ < 0) return false;
    menu_.rebuild();
    const auto got = shell_.services.input.poll_capture();
    if (got && got->empty()) return true;
    if (got) bind(*got);
    capture_action_ = -1;
    menu_.refresh();
    shell_.sound.effect(MenuSound::kChoose);
    return true;
}

// Every language under its own name: who has got into a wrong one finds the way back.
MenuPage OptionsPages::language_page() {
    MenuPage page{.title = shell_.tr("LANGUAGE"), .lines = {}, .form = true};
    if (!shell_.services.languages) return page;
    for (const Language& language : shell_.services.languages())
        page.lines.push_back({.label = language.name,
                              .value = [this, code = language.code] {
                                  return std::string(shell_.text("language") == code ? "◄" : "");
                              },
                              .choose = [this, code = language.code] {
                                  shell_.set("language", code);
                                  menu_.refresh();
                              }});
    return page;
}

MenuPage OptionsPages::game_page() {
    MenuLine language = enter("LANGUAGE", &OptionsPages::language_page);
    language.value = [this] { return shell_.tr_key("language.name"); };
    MenuLine debug = toggle("DEBUG MENU", "debug_menu");
    debug.help = shell_.tr("DEVELOPER AIDS WHILE PLAYING: F10");
    return {.title = shell_.tr("GAME"),
            .lines = {std::move(language),
                      {.label = shell_.tr("HEALTH DISPLAY"),
                       .value = [this] { return shell_.tr(shell_.on("health_display") ? "ALWAYS ON" : "NORMAL"); },
                       .change = [this](int) { shell_.set("health_display", shell_.on("health_display") ? 0 : 1); }},
                      toggle("AUTOSAVE", "autosave"), toggle("PAUSE IN BACKGROUND", "pause_unfocused"),
                      choice("LOG", "log", {{"", "NORMAL"}, {"*=debug", "DETAILED"}}), std::move(debug)}, .form = true};
}

MenuPage OptionsPages::mods_page() {
    MenuPage page{.title = shell_.tr("MODS"), .lines = {}, .form = true};
    auto& mods = shell_.services.mods;
    for (const auto& mod : mods.pending().mods) {
        const std::string id = mod.candidate.manifest.id;
        const auto active = [&mods, id] {
            const auto* m = mods.pending().find(id);
            return m != nullptr && m->state == sh::mods::ModState::Active;
        };
        page.lines.push_back({.label = upper(mod.candidate.manifest.name),
                              .value = [this, active] { return shell_.tr(active() ? "ON" : "OFF"); },
                              .change = [this, &mods, id, active](int) {
                                  mods.set_enabled(id, !active());
                                  if (mods.save()) (void)sh::mods::apply_live_and_reload(mods);
                                  menu_.refresh();
                              }});
    }
    if (page.lines.empty()) page.note = shell_.tr("PUT MODS IN THE FOLDER MODS");
    else if (mods.restart_pending()) page.note = shell_.tr("ACTIVE AFTER A RESTART");
    return page;
}

namespace {

class OptionsScreen final : public Screen {
public:
    OptionsScreen(FrontEndState& state, bool controls) : state_(state), controls_(controls) {}

    void step(Shell& shell, const MenuInput& in) override {
        if (!pages_) {
            pages_ = std::make_unique<OptionsPages>(shell, menu_);
            menu_.open(controls_ ? pages_->controls() : pages_->first());
        }
        ++time_;
        if (leaving_) {
            if (fade_.out()) go(make_title_screen(state_, true));
            return;
        }
        if (!shown_) {
            shown_ = fade_.in();
            return;
        }
        if (pages_->step_capture()) return;
        // The last page stays in the picture while it fades.
        if (in.hit(kButtonStart) || (menu_.depth() == 1 && in.hit(kButtonTriangle))) {
            shell.sound.effect(MenuSound::kChoose);
            leaving_ = true;
            return;
        }
        menu_.step(shell, in);
        if (!menu_.is_open()) {
            menu_.open(controls_ ? pages_->controls() : pages_->first());
            leaving_ = true;
        }
    }

    void draw(Shell& shell, view::Scene& scene) override {
        // The title's picture stays behind it, dark.
        shell.picture(scene, "BLST0466", 8);
        scene.screen_fill({0, 0, 0}, sh::gfx::Blend::Alpha, 7, 0.72f);
        menu_.draw(shell, scene, time_ / 2);
        fade_.draw(scene);
    }

private:
    FrontEndState& state_;
    bool controls_;  // begins with that page
    ListMenu menu_{24, 4};
    std::unique_ptr<OptionsPages> pages_;
    int time_ = 0;
    Fade fade_{255};
    bool shown_ = false, leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_options_screen(FrontEndState& state, bool controls) {
    return std::make_unique<OptionsScreen>(state, controls);
}

}  // namespace blasto::app
