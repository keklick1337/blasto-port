#include "app/screens/list_menu.h"

#include <algorithm>

namespace blasto::app {

using sh::gfx::Blend;
using view::Color;

namespace {

constexpr int kTop = 0x48, kSpacing = 0x10;

std::string line_text(const MenuLine& line) { return line.value ? line.label + "  " + line.value() : line.label; }

}  // namespace

void ListMenu::open(MakePage page) {
    pages_.clear();
    enter(std::move(page));
}

void ListMenu::enter(MakePage page) {
    drag_ = Drag::None;
    finger_ = false;
    said_.clear();
    pages_.push_back({std::move(page)});
    make();
}

void ListMenu::back() {
    drag_ = Drag::None;
    finger_ = false;
    said_.clear();
    if (!pages_.empty()) pages_.pop_back();
    if (!pages_.empty()) make();
}

void ListMenu::make() {
    stale_ = false;
    page_ = pages_.back().make();
    if (page_.form) pages_.back().scroll = std::clamp(pages_.back().scroll, 0.f, scroll_range());
    pages_.back().line = std::clamp(pages_.back().line, 0, std::max(static_cast<int>(page_.lines.size()) - 1, 0));
    leave_heading(1);
}

int ListMenu::first_line(int lines) const {
    return std::clamp(pages_.back().line - lines / 2, 0, std::max(static_cast<int>(page_.lines.size()) - lines, 0));
}

void ListMenu::step(Shell& shell, const MenuInput& in, bool can_leave) {
    if (pages_.empty()) return;
    if (stale_) make();
    if (page_.form) return step_form(shell, in, can_leave);
    if (in.hit(kButtonTriangle) && (pages_.size() > 1 || can_leave)) {
        shell.sound.effect(MenuSound::kChoose);
        back();
        return;
    }
    const int count = static_cast<int>(page_.lines.size());
    if (count == 0) return;
    int& chosen = pages_.back().line;
    bool confirm = in.hit(kButtonCross);
    const u32 pressed = repeat_.update(in.held & (kButtonUp | kButtonDown | kButtonLeft | kButtonRight), in.pressed);
    const int before = chosen;
    if ((pressed & kButtonUp) != 0 || in.wheel > 0) chosen = (chosen + count - 1) % count;
    else if ((pressed & kButtonDown) != 0 || in.wheel < 0) chosen = (chosen + 1) % count;
    int way = (pressed & kButtonRight) != 0 ? 1 : (pressed & kButtonLeft) != 0 ? -1 : 0;

    // A list that scrolls would run away under the pointer: there it takes a click to choose.
    const bool scrolls = count > shown_lines_;
    // A finger covers the lines: it may move on to the right one, and what is under it when it leaves counts.
    finger_ = in.touch && (finger_ || in.clicked);
    const bool leaves = finger_ && !in.down;
    if (leaves) finger_ = false;
    const bool clicked = in.touch ? leaves : in.clicked;
    if (clicked || finger_ || (in.pointer_moved && !scrolls && !in.touch)) {
        const int first = first_line(shown_lines_);
        for (int i = first; i < std::min(first + shown_lines_, count); ++i) {
            if (!in.over(40.f, static_cast<float>(top_ + (i - first) * kSpacing - 2), 432.f, kSpacing)) continue;
            if (clicked && (i == before || !scrolls || in.touch)) {
                if (page_.lines[static_cast<std::size_t>(i)].choose) confirm = true;
                else way = in.x < 256.f ? -1 : 1;
            }
            chosen = i;
            break;
        }
    }
    if (chosen != before) shell.sound.effect(MenuSound::kMove);
    const MenuLine line = page_.lines[static_cast<std::size_t>(chosen)];  // a copy: it may replace the page
    if (way != 0 && line.change) {
        line.change(way);
        shell.sound.effect(MenuSound::kChange);
    } else if (in.hit(kButtonSquare) && line.clear) {
        line.clear();
        shell.sound.effect(MenuSound::kChoose);
    } else if (confirm) {
        shell.sound.effect(MenuSound::kChoose);
        if (line.choose) line.choose();
        else if (line.change) line.change(1);
    }
}

void ListMenu::draw_panel(view::Scene& scene, int height) {
    view::ScreenStyle style;
    style.blend = Blend::Average;
    style.order = 3;
    const auto top = static_cast<float>((0xF0 - height) / 2), bottom = top + static_cast<float>(height);
    constexpr std::uint8_t c = 0x5A, d = 0x1E;
    const auto corner = [](float x, float y, Color color) { return view::CanvasVertex{x, y, 0.f, 0.f, color}; };
    scene.screen_quad({corner(12.f, top, {c, d, c}), corner(500.f, top, {d, c, c}), corner(12.f, bottom, {c, c, d}),
                       corner(500.f, bottom, {c, d, c})},
                      style);
}

void ListMenu::draw(Shell& shell, view::Scene& scene, int time, int lines) const {
    if (pages_.empty()) return;
    if (page_.form) return draw_form(shell, scene);
    // A single line too many finds room below the title; the list need not scroll for it.
    const bool one_more = static_cast<int>(page_.lines.size()) == lines + 1;
    if (one_more) ++lines;
    top_ = one_more ? kTop - kSpacing : kTop;
    shown_lines_ = lines;
    const view::TextLook normal{.scale = 0x1000, .order = 1, .translucent = true, .blend = Blend::Add, .widest = 470};
    view::TextLook title = normal;
    title.scale = 0x1400;
    title.color = Color{255, 50, 50};
    shell.fonts.draw_centered(scene, 0x100, 0x20, page_.title, title);
    const int count = static_cast<int>(page_.lines.size()), first = first_line(lines);
    for (int i = first; i < std::min(first + lines, count); ++i) {
        const std::string text = line_text(page_.lines[static_cast<std::size_t>(i)]);
        const int y = top_ + (i - first) * kSpacing;
        if (i != pages_.back().line) {
            shell.fonts.draw_centered(scene, 0x100, y, text, normal);
            continue;
        }
        view::TextLook chosen = normal;
        chosen.scale = 0x1400;
        const int beat = time & 7;
        chosen.wobble = beat < 4 ? beat - 2 : 6 - beat;
        shell.fonts.draw_centered(scene, 0x100, y - 2, text, chosen);
    }
    const view::TextLook mark{.scale = 0xC00, .color = Color{200, 50, 50}, .order = 1};
    if (first > 0) shell.fonts.draw_centered(scene, 0x100, kTop - 14, shell.tr("MORE....."), mark);
    if (first + lines < count) shell.fonts.draw_centered(scene, 0x100, kTop + lines * kSpacing, shell.tr("MORE....."), mark);
    if (!page_.note.empty())
        shell.fonts.draw_centered(scene, 0x100, 0xD4, page_.note, {.scale = 0xD00, .color = Color{80, 255, 255}, .order = 1});
}

}  // namespace blasto::app
