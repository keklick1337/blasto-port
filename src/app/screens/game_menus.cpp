#include "app/screens/game_menus.h"

#include "game/level/level_system.h"
#include "game/math/fixed.h"

#include <algorithm>
#include <cmath>

namespace blasto::app {

using sh::gfx::Blend;
using view::Color;
using view::TextLook;

void GameMenus::reset() {
    menu_.close();
    page_ = Menus::Page::None;
    requests_.clear();
    save_ = load_ = false;
    notice_steps_ = 0;
}

std::optional<std::pair<MenuRequest, s32>> GameMenus::take_request() {
    if (requests_.empty()) return std::nullopt;
    const auto first = requests_.front();
    requests_.pop_front();
    return first;
}

std::string GameMenus::prompt(std::string_view action) const {
    const auto& actions = shell_.services.input.actions();
    for (std::size_t i = 0; i < actions.size(); ++i)
        if (actions[i].id == action) return shell_.services.input.prompt(static_cast<sh::input::ActionId>(i), 0);
    return {};
}

MenuPage GameMenus::pause_page() {
    MenuPage page{.title = shell_.tr("PAUSED"), .lines = {}};
    if (can_return_)
        page.lines.push_back({.label = shell_.tr("RETURN TO HUB"), .choose = [this] { ask(MenuRequest::ReturnToHub); }});
    page.lines.push_back(
        {.label = shell_.tr("SOUND OPTIONS"), .choose = [this] { menu_.enter(pages_.sound()); }});
    page.lines.push_back(
        {.label = shell_.tr("GAME OPTIONS"), .choose = [this] { menu_.enter(pages_.first()); }});
    page.lines.push_back({.label = shell_.tr("SAVE GAME"), .choose = [this] { save_ = true; }});
    page.lines.push_back({.label = shell_.tr("LOAD GAME"), .choose = [this] { load_ = true; }});
    page.lines.push_back({.label = shell_.tr("RESUME GAME"), .choose = [this] { ask(MenuRequest::Resume); }});
    page.lines.push_back({.label = shell_.tr("QUIT GAME"), .choose = [this] { menu_.enter([this] { return quit_page(); }); }});
    return page;
}

MenuPage GameMenus::quit_page() {
    return {.title = shell_.tr("QUIT?"),
            .lines = {{.label = shell_.tr("NO"), .choose = [this] { menu_.back(); }},
                      {.label = shell_.tr("YES"), .choose = [this] { ask(MenuRequest::GiveUp); }}}};
}

MenuPage GameMenus::continue_page() {
    return {.title = "",
            .lines = {{.label = shell_.tr("CONTINUE"),
                       .value = [this] { return std::to_string(counts_.continues); },
                       .choose = [this] { ask(MenuRequest::Continue); }},
                      {.label = shell_.tr("LOAD GAME"), .choose = [this] { load_ = true; }},
                      {.label = shell_.tr("QUIT GAME"), .choose = [this] { menu_.enter([this] { return quit_page(); }); }}}};
}

void GameMenus::step(const World& world, const MenuInput& in) {
    ++time_;
    if (notice_steps_ > 0) --notice_steps_;
    const Menus& menus = world.system<Menus>();
    const GameState& game = world.game();
    counts_ = {game.babes_saved, game.babes_remaining, game.enemies_killed, game.enemies_remaining, world.player(0).lives,
               game.continues};
    can_return_ = menus.can_return_to_hub();
    const Menus::Page before = std::exchange(page_, menus.page());
    if (page_ != before) {
        menu_.close();
        map_steps_ = 0;
        if (page_ == Menus::Page::Pause) menu_.open([this] { return pause_page(); });
        if (page_ == Menus::Page::Continue) menu_.open([this] { return continue_page(); });
        return;  // the key that brought it here is not for it
    }
    if (page_ == Menus::Page::Map) {
        ++map_steps_;
        if (in.hit(kButtonCross | kButtonTriangle | kButtonStart) || in.clicked) ask(MenuRequest::CloseMap);
        return;
    }
    if (!menu_.is_open() || pages_.step_capture()) return;
    const bool pause = page_ == Menus::Page::Pause;
    if (pause && (in.hit(kButtonStart) || (menu_.depth() == 1 && in.hit(kButtonTriangle)))) return ask(MenuRequest::Resume);
    menu_.step(shell_, in, false);
}

void GameMenus::draw(World& world, view::Scene& scene) {
    if (page_ == Menus::Page::Map) {
        draw_map(world, scene);
    } else if (menu_.is_open()) {
        if (!menu_.is_form()) ListMenu::draw_panel(scene);
        // The original's pages have the counts of the level below them; the longer ones of the port need the room.
        const bool original_page = !menu_.is_form() && menu_.depth() <= 2;
        menu_.draw(shell_, scene, time_ / 2, original_page ? 6 : 8);
        if (original_page) draw_counts(scene);
    }
    if (notice_steps_ > 0)
        shell_.fonts.draw_centered(scene, 0x100, 0xDC, notice_,
                                   {.scale = 0x1000, .order = 0, .opacity = std::min(1.f, static_cast<float>(notice_steps_) / 30.f)});
}

void GameMenus::draw_counts(view::Scene& scene) const {
    const TextLook look{.scale = 0x1000, .color = Color{80, 255, 255}, .order = 1, .translucent = true, .blend = Blend::Add,
                        .widest = 222};
    const auto line = [&](int x, int y, std::string_view label, int count) {
        shell_.fonts.draw_centered(scene, x, y, shell_.tr(label) + " x " + std::to_string(count), look);
    };
    line(0x80, 0xAA, "BABES SAVED", counts_.babes_saved);
    line(0x80, 0xBA, "BABES REMAINING", counts_.babes_left);
    line(0x180, 0xAA, "ENEMIES KILLED", counts_.enemies_killed);
    line(0x180, 0xBA, "ENEMIES REMAINING", counts_.enemies_left);
    if (counts_.lives >= 0) line(0x100, 0xCA, "LIVES REMAINING", counts_.lives);
}

// [80092DF0] The original redraws it 20 times a second, three steps here.
void GameMenus::draw_map(World& world, view::Scene& scene) {
    constexpr int kLeft = 0x40, kTop = 0x18, kWidth = 384, kHeight = 192, kHalf = kWidth / 2;
    const int frame = map_steps_ / 3;
    scene.screen_fill({0, 0, 0}, Blend::Opaque, 9);
    view::ScreenStyle style;
    style.order = 8;
    for (int i = 0; i < 16; ++i) {
        const auto x = static_cast<float>(0x4C + i * 0x18);
        scene.screen_line(x, kTop, x, kTop + kHeight, 1.f, {0, 0x14, 0}, style);
    }
    for (int i = 0; i < 12; ++i) {
        const auto y = static_cast<float>(0x20 + i * 0x10);
        scene.screen_line(kLeft, y, kLeft + kWidth, y, 1.f, {0, 0x0D, 0}, style);
    }
    const int number = world.game().map_level;
    LevelSystem& system = levels(world);
    const LevelInstance* level = world.level(world.first_level());
    while (level && level->level_id != number - 1) level = world.level(level->next);
    const open::LevelEntry* entry = world.level_table().find(number - 1);
    const fmt::MapPlacement* place = entry != nullptr && entry->map ? &*entry->map : nullptr;
    const LevelData* data = level ? system.data(level->self) : nullptr;
    const bool known = place != nullptr && data != nullptr;
    const std::string name = (known ? "MAP" : "NOMAP") + std::to_string(known ? number : 0);
    const std::array<view::Texture, 2> halves = {shell_.textures.find(name + "A"), shell_.textures.find(name + "B")};

    // A section that was just found appears from the top to the bottom.
    const int found = world.system<Menus>().map_section();
    const auto uncovered = [&](int x, int y) {
        if (found < 0 || x / 128 != found % 3) return true;
        const int row = y / 96, shown = found < 3 ? 0 : found < 6 ? 1 : -1;
        if (shown >= 0 && row != shown) return true;
        const int depth = shown >= 0 ? y - shown * 96 : y;
        return depth < frame * 2;
    };
    constexpr int kStep = 2;  // the original covers squares of two pixels
    style.order = 7;
    style.smooth = false;
    for (int y = 0; y < kHeight; y += kStep) {
        for (int x = 0; x < kWidth;) {
            const auto visible = [&](int at) {
                if (!known) return true;
                s32 cell_x = 0, cell_z = 0;
                if (!uncovered(at, y) || !system.map_point_to_cell(at + 1, y + 1, *level, cell_x, cell_z)) return false;
                const auto index = static_cast<std::size_t>(data->cell_index(cell_x, cell_z));
                return index / 8 < data->map_cells.size() && (data->map_cells[index / 8] >> (index & 7) & 1) != 0;
            };
            const int half = x / kHalf, end_of_half = (half + 1) * kHalf, first = x;
            while (x < end_of_half && visible(x)) x += kStep;
            if (x > first && halves[static_cast<std::size_t>(half)]) {
                style.texture = halves[static_cast<std::size_t>(half)];
                const auto u = static_cast<float>(first - half * kHalf), v = static_cast<float>(y);
                const auto w = static_cast<float>(x - first);
                scene.screen_sprite({.x = static_cast<float>(kLeft + first), .y = static_cast<float>(kTop + y), .width = w,
                                     .height = kStep, .texels = {u, v, u + w, v + kStep}},
                                    style);
            }
            if (x == first) x += kStep;
        }
    }
    style = {};
    const int limit = found >= 6 ? kHeight : 96;
    if (found >= 0 && frame * 2 <= limit) {
        const int x = kLeft + found % 3 * 128 + 64, y = kTop + (found >= 3 && found < 6 ? 96 : 0) + 0x2A;
        if ((frame >> 2 & 1) != 0)
            shell_.fonts.draw_centered(scene, x, y, shell_.tr("MAP BONUS"), {.scale = 0x1000, .order = 3});
    } else if (known) {
        const PlayerState& player = world.player(0);
        const Actor* body = world.actor(player.actor);
        const LevelInstance* inside = world.level(player.level);
        if (body) {
            const s32 px = body->pos.x + (inside ? inside->offset.x : 0), pz = body->pos.z + (inside ? inside->offset.z : 0);
            const bool turned = (place->quarter_turns & 1) != 0;
            const s32 scale_x = place->scale_x >> 12, scale_y = place->scale_y >> 12;
            const auto mx = static_cast<float>(scale_x ? ((turned ? pz : px) - place->offset_x) / scale_x + kLeft : kLeft);
            const auto my = static_cast<float>(scale_y ? ((turned ? px : pz) - place->offset_y) / scale_y + kTop : kTop);
            const float angle = static_cast<float>(player.camera_rot.y + place->quarter_turns * 1024) * 6.2831853f / 4096.f;
            const auto point = [](float x, float y, float a, float size) {
                return std::array{x + std::sin(a) * size, y - std::cos(a) * size * 0.5f};
            };
            const auto middle = point(mx, my, angle, 16.f);
            const auto tip = point(middle[0], middle[1], angle, 16.f);
            constexpr float kBack = 0x600 * 6.2831853f / 4096.f;
            const auto left = point(middle[0], middle[1], angle - kBack, 8.f), right = point(middle[0], middle[1], angle + kBack, 8.f);
            const auto arrow = [&](float dx, float dy, Color color, int order) {
                style.order = order;
                scene.screen_line(left[0] + dx, left[1] + dy, tip[0] + dx, tip[1] + dy, 1.f, color, style);
                scene.screen_line(tip[0] + dx, tip[1] + dy, right[0] + dx, right[1] + dy, 1.f, color, style);
            };
            if ((frame >> 3 & 1) != 0) {
                arrow(-1.f, 1.f, {0, 0, 0}, 5);
                arrow(0.f, 0.f, {255, 255, 255}, 4);
            }
            const Color cross = (frame >> 2 & 1) != 0 ? Color{255, 255, 255} : Color{0, 0, 0};
            style.order = 4;
            scene.screen_line(mx - 4.f, my, mx + 4.f, my, 1.f, cross, style);
            scene.screen_line(mx, my - 2.f, mx, my + 2.f, 1.f, cross, style);
        }
    }
    std::string text = shell_.tr(shell_.services.input.uses_touch() ? "TOUCH THE MAP TO CLOSE IT." : "PRESS * TO EXIT THE MAP.");
    if (const auto at = text.find('*'); at != std::string::npos) text.replace(at, 1, prompt("menu_confirm"));
    shell_.fonts.draw_centered(scene, 0x100, 0xD7, text, {.scale = 0x1000, .order = 2});
}

}  // namespace blasto::app
