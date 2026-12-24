#include "view/hud/hud_view.h"

#include "engine/log/sh_log.h"
#include "game/hud/menus.h"
#include "game/level/geometry.h"
#include "i18n/mini_json.h"
#include "render/frame/renderer.h"

#include <algorithm>
#include <cstdlib>

namespace blasto::view {

HudView::HudView(const ViewServices& services, Translate translate)
    : renderer_(services.renderer), options_(services.options),
      fonts_(services.textures, &services.renderer.ui_font(), services.options), translate_(std::move(translate)) {
    read_titles(services.read);
}

void HudView::read_titles(const TextureStore::ReadFile& read) {
    const auto text = read("convert/tables/titles.json");  // of older imports and their mods
    if (!text) return;
    const auto parsed = sh::i18n::json::parse(*text);
    if (!parsed) {
        SH_LOG_WARN(GAME, "titles.json: %s", parsed.error().c_str());
        return;
    }
    for (const auto& entry : parsed.value().items) {
        const auto* level = entry.find("level");
        const auto* lines = entry.find("lines");
        if (!level || !lines) continue;
        for (const auto& line : lines->items) titles_[static_cast<int>(level->integer)].push_back(line.string);
    }
}

void HudView::tick(const World& world) {
    std::swap(texts_, last_texts_);
    texts_.clear();
    for (const Event& event : world.events()) {
        if (event.type != EventType::ShowText) continue;
        const auto part = [&](std::size_t i) { return static_cast<std::uint8_t>(std::clamp(event.args[i], 0, 255)); };
        texts_.push_back({event.args[0], event.args[1], {part(2), part(3), part(4)}, event.text});
    }
    const auto& menus = world.system<Menus>();
    const s16 state = world.game().title_state;
    const bool shown = menus.page() == Menus::Page::Title && (state & kTitleReady) != 0 && (state & kTitleGameOver) == 0;
    title_.clear();
    if (!shown) return;
    const s32 level = menus.title_level();
    const open::LevelEntry* entry = world.level_table().find(level);
    if (const auto lines = titles_.find(level); lines != titles_.end()) {
        title_ = lines->second;
    } else if (entry != nullptr) {
        title_ = entry->title;
    }
    // A mod may have given the number to a level of its own.
    const std::string name(world.level_table().name(level));
    title_key_ = "title." + (name == blasto::level_name(level) ? std::to_string(level) : name) + '.';
}

void HudView::draw(const World& /*world*/, Scene& scene) {
    if (options_.hide_hud) return;
    fonts_.set_pixel_scale(static_cast<float>(renderer_.picture().h) / kCanvasH);
    TextLook look{.scale = 0x1000, .order = 1, .translucent = true, .blend = Blend::Add};
    for (const Text& text : texts_) {
        look.color = text.color;
        look.offset_x = look.offset_y = 0.f;
        const Text* old = nullptr;
        const auto away = [&text](const Text& t) { return std::abs(t.x - text.x) + std::abs(t.y - text.y); };
        for (const Text& t : last_texts_)
            if (t.text == text.text && (old == nullptr || away(t) < away(*old))) old = &t;
        if (old != nullptr) {
            look.offset_x = on_the_way(old->x, text.x, scene.alpha());
            look.offset_y = on_the_way(old->y, text.y, scene.alpha());
        }
        fonts_.draw_centered(scene, text.x, text.y, tr(text.text), look);
    }
    look.offset_x = look.offset_y = 0.f;
    // [800A2A04]
    int y = 0x84;
    for (std::size_t i = 0; i < title_.size(); ++i) {
        look.scale = i == 0 ? 0x1400 : i == 1 ? 0x1000 : 0xE00;
        look.color = i == 0 ? Color{255, 160, 64} : Color{200, 160, 100};
        const std::string key = title_key_ + std::to_string(i);
        const std::string translated = tr(key);
        fonts_.draw_centered(scene, 0x100, y, translated == key ? title_[i] : translated, look);
        y = i == 0 ? 0x9C : y + 0x10;
    }
}

}  // namespace blasto::view
