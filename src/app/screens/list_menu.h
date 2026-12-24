// Menus that are a list of lines, in the look of the original's pause menu: used by it and by the port's own pages.
#pragma once

#include "app/screens/shell.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace blasto::app {

struct MenuLine {
    std::string label;                         // as it is shown
    std::function<std::string()> value = {};   // after the label; empty: none
    std::function<void(int way)> change = {};  // left -1, right 1
    std::function<void()> choose = {};         // empty: choosing it changes the value by 1
    std::function<void()> clear = {};          // the remove key
    struct Slider {
        std::function<float()> get;       // 0..1
        std::function<void(float)> set;
    };
    std::optional<Slider> slider = {};  // a form shows it as a bar
    std::string help = {};              // a form shows it under the list while the line is chosen
    // Of a form: two fields side by side instead of a value, each of its own. Left and right go between them.
    struct Cell {
        std::function<std::string()> value;
        std::function<void()> choose, clear;
    };
    std::vector<Cell> cells = {};
    bool heading = false;  // of a form: names the lines below it, and nobody can choose it
};

struct MenuPage {
    std::string title;
    std::vector<MenuLine> lines;
    std::string note = {};  // under the list, unless the chosen line has a help
    // A form has the names on the left and the values on the right, with arrows and bars for the mouse; else the lines
    // stand in the middle as in the original's menus.
    bool form = false;
};

class ListMenu {
public:
    using MakePage = std::function<MenuPage()>;

    // `delay`, `period`: of a direction that is held, in steps.
    ListMenu(int delay, int period) : repeat_(delay, period) {}

    void open(MakePage page);   // from nothing
    void enter(MakePage page);  // one page deeper
    void back();                // the page before; closes the first one
    void close() { pages_.clear(); }
    bool is_form() const { return page_.form; }
    bool is_open() const { return !pages_.empty(); }
    int depth() const { return static_cast<int>(pages_.size()); }
    // Under the list of a form until another line is chosen: what came of the last one.
    void say(std::string text) { said_ = std::move(text); }
    void refresh() { stale_ = true; }  // the lines are made again (another language, a mod switched)
    void rebuild() {  // at once, where step() is not called
        if (stale_ && !pages_.empty()) make();
    }

    // `can_leave`: the back button closes the first page.
    void step(Shell& shell, const MenuInput& input, bool can_leave = true);
    // `time` in ticks of the original, for the wobble. `lines`: that fit under the title.
    void draw(Shell& shell, view::Scene& scene, int time, int lines = 8) const;
    static void draw_panel(view::Scene& scene, int height = 0xD0);  // [800A27C4]

private:
    struct Level {
        MakePage make;
        int line = 0;
        std::size_t cell = 0;  // the one asked for; a line without so many has its last
        float scroll = 0.f;  // of a form, in lines
    };
    enum class Drag { None, Slider, Bar, List };
    enum class Part { None, Back, Bar, Row };
    struct Spot {
        Part part = Part::None;
        int line = 0;
    };
    // form_menu.cpp
    void step_form(Shell& shell, const MenuInput& input, bool can_leave);
    void draw_form(Shell& shell, view::Scene& scene) const;
    Spot spot_at(const MenuInput& input) const;
    void press_line(Shell& shell, int line, float x);
    void leave_heading(int way);
    void slide(float x);
    float scroll_range() const;
    void scroll_to_line();
    int first_line(int lines) const;
    void make();
    std::string_view note() const;  // under the list of a form

    std::vector<Level> pages_;
    MenuPage page_;
    std::string said_;
    KeyRepeat repeat_;
    mutable int shown_lines_ = 8, top_ = 0x48;  // as last drawn
    bool stale_ = false;
    bool can_leave_ = true;
    Drag drag_ = Drag::None;
    float drag_from_ = 0.f, scroll_from_ = 0.f;
    bool finger_ = false, moved_ = false, over_back_ = false;
};

}  // namespace blasto::app
