// The pages of the port's own settings: a table that works with the mouse, a finger, the keys and a controller alike.
#include "app/screens/list_menu.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "engine/platform/phone.h"

namespace blasto::app {

using sh::gfx::Blend;
using view::Color;
using view::TextLook;

namespace {

// Rows a finger does not miss on a phone, in the same space.
constexpr float kTop = 49.f, kRowHeight = sh::phone::kPhone ? 19.f : 15.f;
constexpr int kRows = sh::phone::kPhone ? 8 : 10;
constexpr float kLeft = 26.f, kRight = 474.f;  // of a row
constexpr float kNames = 36.f, kValues = 284.f, kValuesEnd = 466.f;
constexpr float kCells = 218.f, kCellWidth = 122.f, kCellStep = 126.f;  // two fields beside each other
constexpr float kArrow = 18.f;                     // width of an arrow's field
constexpr float kBarFrom = 290.f, kBarTo = 412.f;  // of a slider
constexpr float kScrollBar = 479.f, kScrollBarWidth = 9.f;
constexpr float kBackX = 24.f, kBackY = 21.f, kBackWidth = 92.f, kBackHeight = 17.f;
constexpr float kFingerSlack = 5.f;

constexpr Color kName{255, 160, 64}, kNameChosen{255, 226, 140}, kValue{150, 205, 255}, kValueChosen{225, 245, 255},
    kArrows{230, 90, 50};

// The scale at which a text is no wider than `width`.
int fitting(const Shell& shell, const std::string& text, float width, int scale) {
    const int w = shell.fonts.width(text, {.scale = scale});
    return static_cast<float>(w) <= width
               ? scale
               : std::max(static_cast<int>(static_cast<float>(scale) * width / static_cast<float>(w)), 0x700);
}

void box(view::Scene& scene, float x, float y, float w, float h, Color color, float opacity, int order) {
    view::ScreenStyle style;
    style.blend = Blend::Alpha;
    style.opacity = opacity;
    style.order = order;
    scene.screen_rect(x, y, w, h, color, style);
}

}  // namespace

float ListMenu::scroll_range() const {
    return static_cast<float>(std::max(static_cast<int>(page_.lines.size()) - kRows, 0));
}

void ListMenu::scroll_to_line() {
    Level& level = pages_.back();
    const auto line = static_cast<float>(level.line);
    // The heading above comes into the picture with its first line.
    const bool headed = level.line > 0 && page_.lines[static_cast<std::size_t>(level.line - 1)].heading;
    level.scroll = std::clamp(level.scroll, std::max(line - kRows + 1.f, 0.f), std::min(headed ? line - 1.f : line, scroll_range()));
}

// From a heading to the next line that can be chosen.
void ListMenu::leave_heading(int way) {
    int& line = pages_.back().line;
    const int count = static_cast<int>(page_.lines.size());
    for (int i = 0; i < count && page_.lines[static_cast<std::size_t>(line)].heading; ++i) line = (line + way + count) % count;
}

ListMenu::Spot ListMenu::spot_at(const MenuInput& in) const {
    if ((pages_.size() > 1 || can_leave_) && in.over(kBackX, kBackY, kBackWidth, kBackHeight)) return {Part::Back};
    const float height = kRows * kRowHeight;
    if (scroll_range() > 0.f && in.over(kScrollBar - 4.f, kTop, kScrollBarWidth + 12.f, height)) return {Part::Bar};
    if (in.over(kLeft, kTop, kRight - kLeft, height)) {
        const int line = static_cast<int>(std::floor((in.y - kTop) / kRowHeight + pages_.back().scroll));
        if (line >= 0 && line < static_cast<int>(page_.lines.size()) && !page_.lines[static_cast<std::size_t>(line)].heading)
            return {Part::Row, line};
    }
    return {};
}

std::string_view ListMenu::note() const {
    if (!said_.empty()) return said_;
    if (page_.lines.empty()) return page_.note;
    const std::string& help = page_.lines[static_cast<std::size_t>(pages_.back().line)].help;
    return help.empty() ? page_.note : help;
}

void ListMenu::slide(float x) {
    const MenuLine& line = page_.lines[static_cast<std::size_t>(pages_.back().line)];
    if (line.slider) line.slider->set(std::clamp((x - kBarFrom) / (kBarTo - kBarFrom), 0.f, 1.f));
}

// `x` of the pointer, or below 0 for a key.
void ListMenu::press_line(Shell& shell, int number, float x) {
    const MenuLine line = page_.lines[static_cast<std::size_t>(number)];  // a copy: it may replace the page
    if (!line.cells.empty()) {
        std::size_t& cell = pages_.back().cell;
        cell = std::min(cell, line.cells.size() - 1);
        shell.sound.effect(MenuSound::kChoose);
        line.cells[cell].choose();
    } else if (line.choose) {
        shell.sound.effect(MenuSound::kChoose);
        line.choose();
    } else if (line.change) {
        shell.sound.effect(MenuSound::kChange);
        line.change(x >= kValues && x < kValues + kArrow + 6.f ? -1 : 1);
    }
}

void ListMenu::step_form(Shell& shell, const MenuInput& in, bool can_leave) {
    can_leave_ = can_leave;
    const auto leave = [&] {
        shell.sound.effect(MenuSound::kChoose);
        back();
    };
    const bool may_leave = pages_.size() > 1 || can_leave;
    if (in.hit(kButtonTriangle) && may_leave) return leave();
    const int count = static_cast<int>(page_.lines.size());
    if (count == 0) return;
    Level& level = pages_.back();

    // The keys.
    const u32 pressed = repeat_.update(in.held & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight), in.pressed);
    const int step = (pressed & kButtonDown) != 0 ? 1 : (pressed & kButtonUp) != 0 ? -1 : 0;
    if (step != 0) {
        level.line = (level.line + step + count) % count;
        leave_heading(step);
        said_.clear();
        scroll_to_line();
        shell.sound.effect(MenuSound::kMove);
    }
    const MenuLine line = page_.lines[static_cast<std::size_t>(level.line)];
    if ((pressed & (kButtonLeft | kButtonRight)) != 0 && !line.cells.empty()) {
        const std::size_t cell = (pressed & kButtonRight) != 0 ? line.cells.size() - 1 : 0;
        if (std::exchange(level.cell, cell) != cell) shell.sound.effect(MenuSound::kMove);
        return;
    }
    if ((pressed & (kButtonLeft | kButtonRight)) != 0 && line.change) {
        line.change((pressed & kButtonRight) != 0 ? 1 : -1);
        shell.sound.effect(MenuSound::kChange);
        return;
    }
    if (in.hit(kButtonSquare) && !line.cells.empty()) {
        line.cells[std::min(level.cell, line.cells.size() - 1)].clear();
        shell.sound.effect(MenuSound::kChoose);
        return;
    }
    if (in.hit(kButtonSquare) && line.clear) {
        line.clear();
        shell.sound.effect(MenuSound::kChoose);
        return;
    }
    if (in.hit(kButtonCross)) return press_line(shell, level.line, -1.f);

    // The pointer.
    if (in.wheel != 0)
        level.scroll = std::clamp(level.scroll - static_cast<float>(in.wheel) * 2.f, 0.f, scroll_range());
    const Spot spot = spot_at(in);
    if (in.pointer_moved || in.clicked) over_back_ = spot.part == Part::Back;
    if (drag_ == Drag::None && spot.part == Part::Row && (in.pointer_moved || in.clicked || in.wheel != 0) &&
        spot.line != level.line) {
        level.line = spot.line;
        said_.clear();
        shell.sound.effect(MenuSound::kMove);
    }
    if (spot.part == Part::Row && (in.pointer_moved || in.clicked) && in.x >= kCells &&
        !page_.lines[static_cast<std::size_t>(spot.line)].cells.empty())
        level.cell = in.x >= kCells + kCellStep - 2.f ? 1 : 0;
    if (in.clicked) {
        finger_ = in.touch;
        moved_ = false;
        drag_from_ = in.y;
        scroll_from_ = level.scroll;
        const bool on_slider = spot.part == Part::Row && in.x >= kBarFrom - 8.f && in.x < kValuesEnd &&
                               page_.lines[static_cast<std::size_t>(spot.line)].slider.has_value();
        if (spot.part == Part::Bar)
            drag_ = Drag::Bar;
        else if (on_slider)
            drag_ = Drag::Slider, shell.sound.effect(MenuSound::kChange);
        else if (finger_)
            drag_ = Drag::List;
        else if (spot.part == Part::Back)
            return leave();
        else if (spot.part == Part::Row)
            return press_line(shell, spot.line, in.x);
    }
    switch (drag_) {
        case Drag::None:
            break;
        case Drag::Slider:
            slide(in.x);
            break;
        case Drag::Bar: {
            const float shown = kRows / static_cast<float>(count), way = kRows * kRowHeight;
            level.scroll =
                std::clamp(((in.y - kTop) / way - shown * 0.5f) * static_cast<float>(count), 0.f, scroll_range());
            break;
        }
        case Drag::List:
            moved_ |= std::abs(in.y - drag_from_) > kFingerSlack;
            if (moved_) level.scroll = std::clamp(scroll_from_ - (in.y - drag_from_) / kRowHeight, 0.f, scroll_range());
            break;
    }
    if (in.down || drag_ == Drag::None) return;
    const bool tapped = drag_ == Drag::List && !moved_;
    drag_ = Drag::None;
    if (!tapped) return;
    if (spot.part == Part::Back) return leave();
    if (spot.part == Part::Row) press_line(shell, spot.line, in.x);
}

void ListMenu::draw_form(Shell& shell, view::Scene& scene) const {
    box(scene, 12.f, 6.f, 488.f, 228.f, {0, 0, 0}, 0.45f, 4);
    draw_panel(scene, 0xE4);
    const Level& level = pages_.back();
    const auto text = [&](float x, float y, const std::string& what, float width, Color color, float side) {
        const int scale = fitting(shell, what, width, 0x1000);
        const TextLook look{.scale = scale, .color = color, .order = 1};
        const auto w = static_cast<float>(shell.fonts.width(what, look));
        // The same middle line for every size.
        const float down = (12.f - 12.f * static_cast<float>(scale) / 4096.f) * 0.5f;
        shell.fonts.draw(scene, static_cast<int>(x - w * side), static_cast<int>(y + down), what, look);
    };
    const int title = fitting(shell, page_.title, 250.f, 0x1800);
    shell.fonts.draw_centered(scene, 0x100, 0x16, page_.title,
                              {.scale = title, .color = Color{255, 60, 50}, .order = 1});
    if (pages_.size() > 1 || can_leave_) {
        if (over_back_) box(scene, kBackX, kBackY, kBackWidth, kBackHeight, {255, 190, 90}, 0.25f, 2);
        text(kBackX + 6.f, kBackY + 2.f, "◄ " + shell.tr("BACK"), kBackWidth - 12.f, over_back_ ? kNameChosen : kName,
             0.f);
    }

    const int count = static_cast<int>(page_.lines.size());
    const float height = kRows * kRowHeight;
    for (int i = static_cast<int>(level.scroll); i < count; ++i) {
        const float y = kTop + (static_cast<float>(i) - level.scroll) * kRowHeight;
        // Half a line at the edge, while the list is moved, would lie over the title or the note.
        if (y < kTop - 0.5f) continue;
        if (y + kRowHeight > kTop + height + 0.5f) break;
        const MenuLine& line = page_.lines[static_cast<std::size_t>(i)];
        const bool chosen = i == level.line;
        if (chosen)
            box(scene, kLeft, y, kRight - kLeft, kRowHeight, {255, 170, 70}, 0.22f, 2);
        else if (i % 2 == 0 && !line.heading)
            box(scene, kLeft, y, kRight - kLeft, kRowHeight, {255, 255, 255}, 0.035f, 2);
        const Color name = chosen ? kNameChosen : kName, value = chosen ? kValueChosen : kValue;
        const float ty = y + 1.f + (kRowHeight - 15.f) * 0.5f;
        if (line.heading) {
            text(kLeft + 2.f, ty, line.label, kRight - kLeft - 8.f, {110, 200, 160}, 0.f);
            box(scene, kLeft, y + kRowHeight - 1.5f, kRight - kLeft, 1.f, {110, 200, 160}, 0.4f, 2);
            continue;
        }
        if (!line.cells.empty()) {
            text(kNames, ty, line.label, kCells - kNames - 6.f, name, 0.f);
            const std::size_t at = std::min(level.cell, line.cells.size() - 1);
            for (std::size_t c = 0; c < line.cells.size(); ++c) {
                const float x = kCells + static_cast<float>(c) * kCellStep;
                const bool here = chosen && c == at;
                box(scene, x, y + 1.f, kCellWidth, kRowHeight - 2.f, here ? Color{255, 190, 90} : Color{120, 150, 200},
                    here ? 0.45f : 0.12f, 2);
                text(x + kCellWidth * 0.5f, ty, line.cells[c].value(), kCellWidth - 6.f, here ? kValueChosen : kValue, 0.5f);
            }
            continue;
        }
        if (!line.value) {
            text(kNames, ty, line.label, kValuesEnd - kNames - 30.f, name, 0.f);
            if (line.choose) text(kValuesEnd, ty, "►", 20.f, chosen ? kArrows : Color{120, 60, 40}, 1.f);
            continue;
        }
        const std::string shown = line.value();
        if (line.slider) {
            text(kNames, ty, line.label, kValues - kNames - 6.f, name, 0.f);
            const float at = std::clamp(line.slider->get(), 0.f, 1.f), way = kBarTo - kBarFrom,
                        middle = y + kRowHeight * 0.5f;
            box(scene, kBarFrom - 1.f, middle - 2.5f, way + 2.f, 5.f, {0, 0, 0}, 0.6f, 2);
            box(scene, kBarFrom, middle - 1.5f, way, 3.f, {70, 80, 100}, 1.f, 1);
            box(scene, kBarFrom, middle - 1.5f, way * at, 3.f, chosen ? Color{255, 190, 90} : Color{210, 130, 50}, 1.f,
                1);
            box(scene, kBarFrom + way * at - 4.f, middle - 5.f, 8.f, 10.f, {0, 0, 0}, 0.7f, 1);
            box(scene, kBarFrom + way * at - 3.f, middle - 4.f, 6.f, 8.f,
                chosen ? Color{255, 245, 220} : Color{200, 200, 210}, 1.f, 0);
            text(kValuesEnd, ty, shown, kValuesEnd - kBarTo - 6.f, value, 1.f);
        } else if (line.change) {
            text(kNames, ty, line.label, kValues - kNames - 6.f, name, 0.f);
            const Color arrow = chosen ? kArrows : Color{120, 60, 40};
            text(kValues + 2.f, ty, "◄", kArrow, arrow, 0.f);
            text(kValuesEnd, ty, "►", kArrow, arrow, 1.f);
            text((kValues + kValuesEnd) * 0.5f, ty, shown, kValuesEnd - kValues - 2.f * kArrow - 4.f, value, 0.5f);
        } else {
            const auto wide = std::min(static_cast<float>(shell.fonts.width(line.label, {})), 230.f);
            text(kNames, ty, line.label, 230.f, name, 0.f);
            text(kValuesEnd, ty, shown, kValuesEnd - kNames - wide - 14.f, value, 1.f);
        }
    }
    if (scroll_range() > 0.f) {
        const float part = height * kRows / static_cast<float>(count),
                    at = level.scroll / static_cast<float>(count) * height;
        box(scene, kScrollBar, kTop, kScrollBarWidth, height, {0, 0, 0}, 0.45f, 2);
        box(scene, kScrollBar + 1.f, kTop + at, kScrollBarWidth - 2.f, part,
            drag_ == Drag::Bar ? Color{255, 220, 140} : Color{220, 140, 60}, 0.9f, 1);
    }
    if (const std::string below(note()); !below.empty()) text(256.f, 206.f, below, 440.f, {80, 255, 255}, 0.5f);
}

}  // namespace blasto::app
