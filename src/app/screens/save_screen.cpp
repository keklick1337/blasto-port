#include "app/game/saves.h"
#include "app/screens/screen.h"
#include "formats/png/sh_png.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <utility>

namespace blasto::app {

namespace {

using view::Color;
using view::TextLook;

// The machine with the memory card: its black screen lists the places for saved games.  // [8003E198]
class SaveScreen final : public Screen {
public:
    enum class Back { Title, Options, Game };

    SaveScreen(FrontEndState* state, const World* world, Back back, std::string message = {}, std::vector<std::uint8_t> picture = {})
        : state_(state), world_(world), back_(back), message_(std::move(message)), new_picture_(std::move(picture)) {}
    ~SaveScreen() override { forget_picture(); }

    void step(Shell& shell, const MenuInput& in) override {
        begin(shell);
        if (leaving_) {
            if (!fade_.out()) return;
            if (outcome.kind != Outcome::Kind::None || back_ == Back::Game) finished = true;
            else go(make_title_screen(*state_, back_ == Back::Options));
            return;
        }
        if (!shown_) {
            shown_ = fade_.in();
            return;
        }
        const u32 pressed = repeat_.update(in.held & (kButtonUp | kButtonDown), in.pressed);
        if (asking_) return answer(shell, in);
        bool confirm = in.hit(kButtonCross);
        if (in.touch) touch(shell, in, confirm);
        else if (in.pointer_moved || in.clicked) point(shell, in, confirm);
        if (asking_) return;
        if ((pressed & kButtonUp) != 0 || in.wheel > 0) return move(shell, -1);
        if ((pressed & kButtonDown) != 0 || in.wheel < 0) return move(shell, 1);
        if (in.hit(kButtonTriangle | kButtonStart)) return leave_to_menu(shell);
        if (in.hit(kButtonR1)) return toggle_autosave(shell);
        if (!any()) return;
        if (in.hit(kButtonSquare) && slot().used()) return ask(shell, Question::Delete);
        if (!confirm) return;
        shell.sound.effect(1);
        if (world_ && slot().used()) return ask(shell, Question::Replace);
        if (world_) return store(shell);
        if (slot().damaged) message_ = shell.tr("THIS FILE IS DAMAGED");
        else if (back_ == Back::Game) ask(shell, Question::Load);
        else load();
    }

    void draw(Shell& shell, view::Scene& scene) override {
        begin(shell);
        shell.picture(scene, "M_SCREEN");
        if (!any_used()) shell.sprite(scene, "M_SWITCH", {318, 95, 112, 64, 0, 0, 111, 63, 2});
        if (asking_ && question_ == Question::Delete) shell.sprite(scene, "M_MESS1", {352, 24, 120, 24, 0, 24, 119, 47, 2});
        else if (!world_) shell.sprite(scene, "M_OVERLY", {376, 24, 64, 24, 0, 48, 63, 72, 2});
        if (shell.on("autosave")) shell.sprite(scene, "M_OVERLY", {352, 64, 120, 24, 0, 72, 119, 95, 2});
        else shell.sprite(scene, "M_SWITCH", {294, 55, 56, 56, 0, 64, 55, 119, 2});
        if (!any() || (leaving_ && outcome.kind == Outcome::Kind::None))  // the way out
            shell.sprite(scene, "M_OVERLY", {432, 96, 64, 48, 0, 0, 63, 47, 2});

        text(shell, scene, kLeft, kTop, shell.tr(world_ ? "SAVE GAME" : "LOAD GAME"), kHeading,
             kRight - width(shell, shell.tr("ERASE")) - 8);
        if (!any()) {
            text(shell, scene, kLeft, kTop + 4 * kLine, message_.empty() ? shell.tr("NO SAVED GAMES") : message_);
            text(shell, scene, kLeft, kTop + 6 * kLine, shell.tr("PRESS # TO EXIT"));
        } else {
            if (asking_) draw_question(shell, scene);
            else draw_list(shell, scene);
            draw_details(shell, scene);
        }
        fade_.draw(scene);
    }

    bool has_back() const override { return !leaving_; }

private:
    enum class Question { Replace, Delete, Load };
    static constexpr int kLeft = 58, kTop = 34, kLine = 13, kRight = 272, kScale = 0xE00;
    static constexpr int kVisible = 7, kList = kTop + 17, kAnswers = kList + 5 * kLine;
    static constexpr int kDetails = kList + kVisible * kLine + 5, kPictureW = 109, kPictureH = 51;
    static constexpr Color kHeading{100, 200, 200}, kFaint{90, 110, 110}, kAlarm{200, 50, 50};

    static void text(Shell& shell, view::Scene& scene, int x, int y, std::string_view what, std::optional<Color> color = {},
                     int end = kRight) {
        // Longer than the screen of the machine is wide: smaller.
        const int w = shell.fonts.width(what, {.scale = kScale}), room = end - x;
        shell.fonts.draw(scene, x, y, what, {.scale = w > room ? kScale * room / w : kScale, .color = color, .order = 3});
    }
    static int width(Shell& shell, std::string_view what) {
        return std::min(shell.fonts.width(what, {.scale = kScale}), kRight - kLeft);
    }

    int rows() const { return static_cast<int>(slots_.size()); }
    const SaveSlot& slot() const { return slots_[static_cast<std::size_t>(chosen_)]; }
    bool any_used() const { return std::ranges::any_of(slots_, &SaveSlot::used); }
    bool any() const { return world_ || any_used(); }  // there is something to choose
    bool can_choose(int row) const { return world_ || slots_[static_cast<std::size_t>(row)].used(); }

    static std::string name_of(Shell& shell, const SaveSlot& slot) {
        std::string line = slot.number > 0 ? std::to_string(slot.number) + "  " : "";
        if (slot.damaged) return line + shell.tr("DAMAGED");
        if (!slot.info) return line + shell.tr("EMPTY");
        const std::string place = slot.info->place.empty() ? shell.tr(place_name(slot.info->level_name)) : slot.info->place;
        if (slot.number > 0) return line + place;
        const std::string stem = slot.file.stem().string();
        return (stem == "left" ? shell.tr("LEFT OFF") : stem == "auto" ? shell.tr("AUTO") : stem) + ": " + place;
    }

    // Drawn or stepped, whichever comes first.
    void begin(Shell& shell) {
        if (loaded_) return;
        refresh(shell);
        choose_first();
    }

    void refresh(Shell& shell) {
        slots_ = Saves(shell.services.user_dir / "saves").slots(world_ != nullptr);
        chosen_ = std::clamp(chosen_, 0, std::max(rows() - 1, 0));
        if (any() && !can_choose(chosen_)) choose_first();
        show_chosen();
        loaded_ = true;
        pictured_.clear();
    }

    // Saving begins at the first place that is free, loading at the newest game.
    void choose_first() {
        chosen_ = 0;
        std::pair<std::string, std::filesystem::file_time_type> newest;  // several may be of the same minute
        for (int i = 0; i < rows(); ++i) {
            const SaveSlot& s = slots_[static_cast<std::size_t>(i)];
            if (world_ && !s.used()) {
                chosen_ = i;
                break;
            }
            std::error_code ec;
            if (s.info) {
                std::pair time{s.info->date, std::filesystem::last_write_time(s.file, ec)};
                if (time > newest) newest = std::move(time), chosen_ = i;
            } else if (newest.first.empty() && s.damaged) {
                chosen_ = i;
            }
        }
        show_chosen();
    }

    void show_chosen() { first_ = std::clamp(std::clamp(first_, chosen_ - kVisible + 1, chosen_), 0, std::max(rows() - kVisible, 0)); }

    void move(Shell& shell, int way) {
        if (!any()) return;
        do chosen_ = (chosen_ + way + rows()) % rows();
        while (!can_choose(chosen_));
        show_chosen();
        message_.clear();
        shell.sound.effect(0);
    }

    void draw_list(Shell& shell, view::Scene& scene) {
        for (int row = first_; row < std::min(first_ + kVisible, rows()); ++row) {
            const SaveSlot& s = slots_[static_cast<std::size_t>(row)];
            const std::string line = name_of(shell, s);
            const int y = kList + (row - first_) * kLine;
            text(shell, scene, kLeft, y, line, s.used() || row == chosen_ ? std::optional<Color>{} : kFaint);
            if (row == chosen_) Shell::highlight(scene, kLeft, y, width(shell, line), kLine - 2);
        }
        // Where the list goes on.
        const auto mark = [&](int y, float tip) {
            view::ScreenStyle style;
            style.order = 3;
            const auto middle = static_cast<float>(y);
            const std::array<view::CanvasVertex, 3> corners{{{kRight - 8.f, middle - tip, 0.f, 0.f, {200, 50, 50}},
                                                             {kRight + 2.f, middle - tip, 0.f, 0.f, {200, 50, 50}},
                                                             {kRight - 3.f, middle + tip, 0.f, 0.f, {200, 50, 50}}}};
            scene.screen_triangles(corners, style);
        };
        if (first_ > 0) mark(kList + 5, -2.5f);
        if (first_ + kVisible < rows()) mark(kList + (kVisible - 1) * kLine + 5, 2.5f);
        if (slot().used()) text(shell, scene, kRight - width(shell, shell.tr("ERASE")), kTop, shell.tr("ERASE"), Color{200, 90, 60});
    }

    void draw_question(Shell& shell, view::Scene& scene) {
        text(shell, scene, kLeft, kList + kLine, name_of(shell, slot()));
        text(shell, scene, kLeft, kList + 3 * kLine,
             shell.tr(question_ == Question::Replace  ? "REPLACE THIS GAME?"
                      : question_ == Question::Delete ? "DELETE THIS GAME?"
                                                      : "LEAVE AND LOAD THIS?"));
        text(shell, scene, kLeft, kAnswers, shell.tr("YES"), yes_ ? std::optional<Color>{} : kHeading);
        text(shell, scene, kLeft + 70, kAnswers, shell.tr("NO"), yes_ ? kHeading : std::optional<Color>{});
        Shell::highlight(scene, kLeft + (yes_ ? 0 : 70), kAnswers, width(shell, shell.tr(yes_ ? "YES" : "NO")), kLine - 2);
    }

    // The picture of the chosen game and what else is known of it.
    void draw_details(Shell& shell, view::Scene& scene) {
        if (!message_.empty()) return text(shell, scene, kLeft, kDetails + kLine, message_, kHeading);
        if (slot().damaged || (!slot().info && !world_)) return;
        if (pictured_ != slot().file) load_picture(shell);
        int x = kLeft;
        if (picture_) {
            view::ScreenStyle style;
            style.order = 3;
            style.texture = picture_;
            scene.screen_sprite({.x = kLeft, .y = kDetails, .width = kPictureW, .height = kPictureH,
                                 .texels = {0.f, 0.f, static_cast<float>(picture_.width), static_cast<float>(picture_.height)}},
                                style);
            x += kPictureW + 7;
        }
        if (!slot().info) return;
        const SaveInfo& info = *slot().info;
        const auto line = [&](int row, const std::string& what) { text(shell, scene, x, kDetails + row * kLine, what, kHeading); };
        line(0, shell.tr("LIVES") + " " + std::to_string(info.lives));
        line(1, shell.tr("BABES") + " " + std::to_string(info.babes_saved));
        const auto space = info.date.find(' ');
        line(2, info.date.substr(0, space));
        if (space != std::string::npos) line(3, info.date.substr(space + 1));
    }

    void load_picture(Shell& shell) {
        forget_picture();
        pictured_ = slot().file;
        std::vector<std::uint8_t> bytes = new_picture_;  // what a free place would get
        if (slot().used()) {
            std::ifstream in(Saves::picture_file(slot().file), std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(in), {});
        }
        if (bytes.empty()) return;
        const auto pixels = sh::png::decode_rgba8(bytes);
        constexpr std::uint32_t kMost = 2048;
        if (!pixels || pixels.value().width == 0 || pixels.value().width > kMost || pixels.value().height > kMost) return;
        const auto& p = pixels.value();
        textures_ = &shell.textures.textures();
        picture_.id = textures_->create(static_cast<int>(p.width), static_cast<int>(p.height), p.pixels);
        picture_.width = static_cast<std::uint16_t>(p.width);
        picture_.height = static_cast<std::uint16_t>(p.height);
    }

    void forget_picture() {
        if (picture_) textures_->destroy(picture_.id);
        picture_ = {};
    }

    void answer(Shell& shell, const MenuInput& in) {
        if (in.hit(kButtonLeft | kButtonRight | kButtonUp | kButtonDown)) {
            yes_ = !yes_;
            shell.sound.effect(0);
        }
        bool confirm = in.hit(kButtonCross);
        // A finger is broader than a line.
        const float more = in.touch ? 8.f : 0.f, y = static_cast<float>(kAnswers - 2) - more;
        if (in.over(kLeft - 4, y, 60, kLine + 2.f * more)) yes_ = true, confirm |= in.clicked;
        else if (in.over(kLeft + 66, y, 60, kLine + 2.f * more)) yes_ = false, confirm |= in.clicked;
        if (!confirm && !in.hit(kButtonTriangle)) return;
        asking_ = false;
        shell.sound.effect(0);
        const bool yes = std::exchange(yes_, false) && confirm;
        if (!yes) return;
        if (question_ == Question::Replace) return store(shell);
        if (question_ == Question::Load) return load();
        const auto removed = Saves::remove(slot().file);
        refresh(shell);
        message_ = shell.tr(removed ? "DELETED" : "CANNOT DELETE");
    }

    void load() {
        outcome = {Outcome::Kind::LoadGame, slot().file};
        leaving_ = true;
    }

    void store(Shell& shell) {
        const auto written = Saves(shell.services.user_dir / "saves").write(*world_, false, slot().file);
        if (written && !new_picture_.empty()) Saves::write_picture(written.value(), new_picture_);
        refresh(shell);
        message_ = shell.tr(written ? "GAME SAVED" : "CANNOT SAVE");
        if (written) leaving_ = true;
    }

    int row_at(const MenuInput& in) const {
        for (int row = first_; row < std::min(first_ + kVisible, rows()); ++row)
            if (in.over(kLeft - 4, static_cast<float>(kList + (row - first_) * kLine - 1), 216, kLine)) return row;
        return -1;
    }

    void point(Shell& shell, const MenuInput& in, bool& confirm) {
        if (!in.clicked) return;
        if (in.over(352, 60, 124, 30)) return toggle_autosave(shell);
        if (in.over(432, 96, 64, 48)) return leave_to_menu(shell);
        if (!any()) return;
        if (in.over(kRight - 74, kTop - 8, 84, kLine + 10) && slot().used()) return ask(shell, Question::Delete);
        // The first click shows what is there, the second takes it.
        const int row = row_at(in);
        if (row < 0 || !can_choose(row)) return;
        confirm = chosen_ == row;
        if (confirm) return;
        chosen_ = row;
        message_.clear();
        shell.sound.effect(0);
    }

    // A finger moves the list; what it hits counts when it leaves without having done so.
    void touch(Shell& shell, const MenuInput& in, bool& confirm) {
        if (in.clicked) touched_ = true, moved_ = false, touch_from_ = in.y, first_before_ = first_;
        if (!touched_) return;
        const float way = in.y - touch_from_;
        moved_ |= std::abs(way) > 6.f;
        if (moved_) first_ = std::clamp(first_before_ - static_cast<int>(way / kLine), 0, std::max(rows() - kVisible, 0));
        if (in.down) return;
        touched_ = false;
        if (moved_) return;
        MenuInput tap = in;
        tap.clicked = true;
        point(shell, tap, confirm);
    }

    void ask(Shell& shell, Question question) {
        asking_ = true;
        question_ = question;
        yes_ = false;
        shell.sound.effect(0);
    }

    void toggle_autosave(Shell& shell) {
        shell.set("autosave", shell.on("autosave") ? 0 : 1);
        shell.sound.effect(0);
    }

    void leave_to_menu(Shell& shell) {
        shell.sound.effect(0);
        leaving_ = true;
    }

    FrontEndState* state_;  // null: over the game
    const World* world_;    // null: the screen loads
    Back back_;
    std::vector<SaveSlot> slots_;
    std::string message_;
    int chosen_ = 0, first_ = 0;  // `first_`: the row at the top
    KeyRepeat repeat_{20, 5};
    bool touched_ = false, moved_ = false;
    float touch_from_ = 0.f;
    int first_before_ = 0;
    bool loaded_ = false, asking_ = false, yes_ = false;
    Question question_ = Question::Replace;
    std::vector<std::uint8_t> new_picture_;
    sh::gfx::Textures* textures_ = nullptr;
    view::Texture picture_;
    std::filesystem::path pictured_;  // the game `picture_` belongs to; it may have none
    Fade fade_{255};
    bool shown_ = false, leaving_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_load_screen(FrontEndState& state, std::string message, bool from_options) {
    using Back = SaveScreen::Back;
    return std::make_unique<SaveScreen>(&state, nullptr, from_options ? Back::Options : Back::Title, std::move(message));
}
std::unique_ptr<Screen> make_load_screen_in_game() {
    return std::make_unique<SaveScreen>(nullptr, nullptr, SaveScreen::Back::Game);
}
std::unique_ptr<Screen> make_save_screen(const World& world, std::vector<std::uint8_t> picture) {
    return std::make_unique<SaveScreen>(nullptr, &world, SaveScreen::Back::Game, std::string{}, std::move(picture));
}

}  // namespace blasto::app
