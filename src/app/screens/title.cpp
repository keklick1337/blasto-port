#include "app/screens/movie_screen.h"
#include "app/screens/screen.h"
#include "engine/platform/phone.h"

#include <algorithm>
#include <vector>

namespace blasto::app {

using view::FontId;
using view::TextLook;

const std::array<Cheat, 10>& cheats() {
    constexpr unsigned short U = 0x1000, R = 0x2000, D = 0x4000, L = 0x8000;
    static const std::array<Cheat, 10> table = {{
        {'B', 0x00200, {U, D, U, D, L, R, U, D, R, L}},
        {'O', 0x02000, {U, U, D, D, R, U, R, D, L, L}},
        {'S', 0x00100, {D, D, D, L, R, D, R, U, R, R}},
        {'C', 0x00001, {R, R, L, D, U}},
        {'R', 0x00080, {U, R, R, L, D}},
        {'U', 0x00004, {R, U, D, L, D, L, R, U, D, R}},
        {'L', 0x00040, {L, L, R, L, U, L, D, D, L, L}},
        {'E', 0x08000, {L, D, L, R, D, R, L, U, U, R}},
        {'S', 0x04000, {L, D, L, R, L, U, D, D, D, L, L}},
        {'!', 0x10000, {U, R, R, L, D}},
    }};
    return table;
}

namespace {

constexpr int kIdleSteps = 0x835;  // then a demo plays

// Speech of MAINDIAG for each cheat.  // [D_800794D4]
constexpr int kCheatSpeech[] = {38, 50, 261, 71, 57, 47, 42, 222, 103, 249};

class TitleScreen final : public Screen {
public:
    TitleScreen(FrontEndState& state, bool options_page) : state_(state) {
        if (options_page) {
            page_ = Page::Options;
            entry_ = 3;
        }
    }

    void step(Shell& shell, const MenuInput& in) override {
        pulse_ = (pulse_ + 1) & 15;
        if (leaving_) {
            if (fade_.out()) finish_leaving();
            return;
        }
        if (!shown_) {
            shown_ = fade_.in();
            return;
        }
        if (in.held != 0 || in.pointer_moved || in.clicked) idle_ = 0;
        else if (++idle_ >= kIdleSteps) return leave(Outcome::Kind::Demo);

        const auto entries = this->entries(shell);
        const int count = static_cast<int>(entries.size());
        const bool sideways = page_ == Page::Options;
        const auto move_to = [&](int entry) {
            entry_ = (entry + count) % count;
            pulse_ = 0;
            shell.sound.effect(0);
        };
        bool confirm = in.hit(kButtonCross) || (in.hit(kButtonStart) && page_ == Page::Main && entry_ == 0);
        if (in.pointer_moved || in.clicked) {
            for (int i = 0; i < count; ++i) {
                const Entry& e = entries[static_cast<std::size_t>(i)];
                if (!in.over(static_cast<float>(e.x), static_cast<float>(e.y), static_cast<float>(e.w), static_cast<float>(e.h)))
                    continue;
                if (i != entry_) move_to(i);
                confirm |= in.clicked;
            }
        }
        if (in.hit(sideways ? kButtonRight : kButtonUp)) return move_to(entry_ + 1);
        if (in.hit(sideways ? kButtonLeft : kButtonDown)) return move_to(entry_ - 1);
        if (page_ == Page::Main && in.hit(kButtonRight)) return move_to(1);
        if (page_ == Page::Main && in.hit(kButtonLeft)) return move_to(0);
        // The ring of options lies around the picture: up and down reach what is there, too.
        if (sideways && in.hit(kButtonUp)) return move_to(1);
        if (sideways && in.hit(kButtonDown)) return move_to(3);
        if (confirm) return choose(shell);
        if (in.hit(kButtonTriangle)) {
            if (page_ != Page::Main) {
                shell.sound.effect(0);
                page_ = Page::Main;
                entry_ = 0;
            }
            return;
        }
        if (state_.game_finished) check_cheats(shell, in);
    }

    void draw(Shell& shell, view::Scene& scene) override {
        shell.picture(scene, "BLST0466", 6, false);
        const int wobble = pulse_ < 8 ? pulse_ - 4 : 12 - pulse_;
        const auto entries = this->entries(shell);
        for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
            const Entry& e = entries[static_cast<std::size_t>(i)];
            const bool chosen = i == entry_;
            if (e.text.empty()) {  // the way back
                shell.sprite(scene, chosen ? "C_EXITON" : "C_EXITOF", {430, 177, 32, 32});
                continue;
            }
            shell.fonts.draw(scene, e.x, e.y, e.text,
                             {.font = FontId::Large, .scale = e.scale, .translucent = !chosen, .wobble = chosen ? wobble : 0});
        }
        if (state_.cheats != 0) {
            std::string active;
            for (const Cheat& c : cheats()) active += (state_.cheats & c.flag) != 0 ? c.letter : '-';
            shell.fonts.draw_centered(scene, 256, 150, "CHEAT: " + active, {.font = FontId::Large, .scale = 0xC00});
        }
        fade_.draw(scene);
    }

    bool has_back() const override { return page_ == Page::Start; }

private:
    enum class Page { Main, Options, Start };
    enum class Target { None, Load, Controls, Sound, Credits, Setup };
    struct Entry {
        std::string text;
        int x, y, w, h;
        int scale = 0x1000;
    };

    std::vector<Entry> entries(Shell& shell) const {
        std::vector<Entry> list;
        constexpr int kTop = 0x14, kBottom = 0xDC - 31, kMiddle = 0x78 - 15;
        const auto add = [&](std::string_view english, int side, int y, int scale = 0x1000, int widest = 440) {
            const std::string text = shell.tr(english);
            TextLook look{.font = FontId::Large, .scale = scale};
            int w = shell.fonts.width(text, look);
            if (w > widest) {  // other languages have longer words
                look.scale = scale = scale * widest / w;
                w = shell.fonts.width(text, look);
            }
            const int x = side < 0 ? 0 : side > 0 ? 0x200 - w : 0x100 - w / 2;
            list.push_back({text, x, y, w, view::GameFonts::line_height(look), scale});
        };
        switch (page_) {
            case Page::Main:
                add("START", 0, kBottom);
                add("LOAD", 1, kMiddle);  // the port's own; the original has it under OPTIONS only
                list.back().x -= 12;
                add("OPTIONS", 0, kTop);
                add("QUIT", 1, 214, 0x800, 0x200 - 24 - list.front().x - list.front().w);  // the port's own
                list.back().x -= 12;
                break;
            case Page::Options:
                add("LOAD", 1, kMiddle);
                add("CONTROLS", 0, kTop);
                add("SOUND", -1, kMiddle);
                add("CREDITS", 0, kBottom);
                list.push_back({"", 430, 177, 32, 32});
                // The port's own, left of CREDITS.
                add(sh::phone::kPhone ? "SETTINGS" : "PC SETUP", -1, 186, 0xA00, list[3].x - 24 - 12);
                list.back().x += 24;
                break;
            case Page::Start:
                add("START GAME", 0, kBottom);
                add("VIEW BABES", 0, kTop);
                break;
        }
        return list;
    }

    void choose(Shell& shell) {
        const auto fade_to = [&](Target target) {
            shell.sound.effect(0);
            target_ = target;
            leaving_ = true;
        };
        switch (page_) {
            case Page::Main:
                shell.sound.effect(1);
                if (entry_ == 0) {
                    if (!state_.game_finished) return leave(Outcome::Kind::NewGame);
                    page_ = Page::Start;
                } else if (entry_ == 1) {
                    target_ = Target::Load;
                    leaving_ = true;
                } else if (entry_ == 2) {
                    page_ = Page::Options;
                    entry_ = 3;
                } else {
                    leave(Outcome::Kind::Quit);
                }
                return;
            case Page::Options:
                switch (entry_) {
                    case 0: return fade_to(Target::Load);
                    case 1: return fade_to(Target::Controls);
                    case 2: return fade_to(Target::Sound);
                    case 3: return fade_to(Target::Credits);
                    case 5: return fade_to(Target::Setup);
                    default: break;
                }
                shell.sound.effect(0);
                page_ = Page::Main;
                entry_ = 0;
                return;
            case Page::Start:
                shell.sound.effect(0);
                return leave(entry_ == 0 ? Outcome::Kind::NewGame : Outcome::Kind::Babes);
        }
    }

    void finish_leaving() {
        switch (target_) {
            case Target::Load: return go(make_load_screen(state_, {}, page_ == Page::Options));
            case Target::Controls: return go(make_options_screen(state_, true));
            case Target::Sound: return go(make_sound_screen(state_));
            case Target::Credits: return go(make_credits_screen(state_));
            case Target::Setup: return go(make_options_screen(state_, false));
            case Target::None: break;
        }
        leaving_ = false;
    }

    // [800382FC]
    void check_cheats(Shell& shell, const MenuInput& in) {
        const u32 pressed = in.pressed & 0xF000;
        if (pressed == 0) return;
        for (std::size_t i = 0; i < cheats().size(); ++i) {
            const Cheat& cheat = cheats()[i];
            std::size_t& progress = progress_[i];
            progress = (pressed & ~static_cast<u32>(cheat.code[progress])) != 0 ? 0 : progress + 1;
            if (progress < std::size(cheat.code) && cheat.code[progress] != 0) continue;
            state_.cheats ^= cheat.flag;
            progress_.fill(0);
            if (!shell.sound.speech_playing()) shell.sound.speech(kCheatSpeech[i]);
            return;
        }
    }

    FrontEndState& state_;
    Page page_ = Page::Main;
    int entry_ = 0;
    int pulse_ = 0;
    int idle_ = 0;
    Fade fade_{255};
    bool shown_ = false, leaving_ = false;
    Target target_ = Target::None;
    std::array<std::size_t, 10> progress_{};
};

// One picture after the other: fade in, wait, fade out.  // [80036DF0]
class BootScreen final : public Screen {
public:
    explicit BootScreen(FrontEndState& state) : state_(state) {}

    void step(Shell& shell, const MenuInput& in) override {
        if (in.pressed != 0 || in.clicked) skip_ = true;
        switch (phase_) {
            case 0:
                if (fade_.in()) phase_ = 1;
                break;
            case 1:
                if (++age_ >= 120 || skip_) phase_ = 2;
                break;
            default:
                if (!fade_.out()) return;
                phase_ = age_ = 0;
                skip_ = false;
                if (++picture_ < std::size(kPictures)) return;
                shell.sound.stop_music();
                FrontEndState& state = state_;
                // The music of the front end begins while the intro still runs.
                go(make_movie_screen({"INT"}, [&state] { return make_title_screen(state); }, 105));
        }
    }

    void draw(Shell& shell, view::Scene& scene) override {
        shell.picture(scene, kPictures[std::min(picture_, std::size(kPictures) - 1)], 6, false);
        fade_.draw(scene);
    }

private:
    static constexpr const char* kPictures[] = {"WARNING2", "L_SCEA", "L_SISA", "L_BLASTO"};
    FrontEndState& state_;
    std::size_t picture_ = 0;
    int phase_ = 0, age_ = 0;
    bool skip_ = false;
    Fade fade_{255};
};

}  // namespace

std::unique_ptr<Screen> make_title_screen(FrontEndState& state, bool options_page) {
    return std::make_unique<TitleScreen>(state, options_page);
}
std::unique_ptr<Screen> make_boot_screen(FrontEndState& state) { return std::make_unique<BootScreen>(state); }

}  // namespace blasto::app
