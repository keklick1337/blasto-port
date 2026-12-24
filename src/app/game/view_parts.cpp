#include "app/game/play_view.h"

#include "i18n/strings.h"
#include "game/world.h"
#include "view/effects/effects_view.h"
#include "view/hud/hud_view.h"
#include "view/sound/sound_view.h"
#include "view/weapons/weapons_view.h"
#include "view/world/world_view.h"

#include <algorithm>
#include <cctype>
#include <utility>

namespace blasto::app {
namespace {

// "{jump} TO BUMP" with the key of the action. A test run plays with the original's pad and shows its texts.
std::string with_prompts(std::string text, std::string_view original, const Services& app, int slot) {
    for (std::size_t at = 0; (at = text.find('{', at)) != std::string::npos;) {
        const std::size_t end = text.find('}', at);
        if (end == std::string::npos || !app.launch.input.empty()) return std::string(original);
        const auto& actions = app.input.actions();
        const auto action = std::find_if(actions.begin(), actions.end(), [name = text.substr(at + 1, end - at - 1)](
                                                                             const auto& a) { return a.id == name; });
        if (action == actions.end()) return std::string(original);
        std::string key = app.input.prompt(static_cast<sh::input::ActionId>(action - actions.begin()), slot);
        // A button on the screen has a picture; its name is another word for that.
        if (const std::string on_screen = "touch." + action->id; slot == 0 && app.input.uses_touch() && app.strings.has(on_screen))
            key = app.strings(on_screen);
        else
            std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        text.replace(at, end - at + 1, key);
        at += key.size();
    }
    return text;
}

// The original draws no effects while the game stands. Behind the pause menu they may stay, but the title of a level
// has the place for itself.
class NotInTitles final : public view::ViewPart {
public:
    explicit NotInTitles(std::unique_ptr<view::ViewPart> part) : part_(std::move(part)) {}
    void reset() override { part_->reset(); }
    void tick(const World& world) override { part_->tick(world); }
    void after_tick(const World& world) override { part_->after_tick(world); }
    void draw(const World& world, view::Scene& scene) override {
        if (world.game().paused == 0 || world.game().title_state == 0) part_->draw(world, scene);
    }

private:
    std::unique_ptr<view::ViewPart> part_;
};

}  // namespace

std::vector<std::unique_ptr<view::ViewPart>> make_view_parts(const view::ViewServices& services,
                                                             const Services& app, int slot) {
    std::vector<std::unique_ptr<view::ViewPart>> parts;
    auto world = std::make_unique<view::WorldView>(services);
    auto effects = std::make_unique<view::EffectsView>(services, world->actors(), &world->presence());
    world->set_player(slot);
    effects->set_player(slot);
    const auto translate = [&app, slot](std::string_view text) {
        const std::string key = (text.starts_with("title.") ? "" : "game.") + std::string(text);
        return app.strings.has(key) ? with_prompts(std::string(app.strings(key)), text, app, slot) : std::string(text);
    };
    auto weapons = std::make_unique<view::WeaponsView>(services, world->actors(), translate);
    weapons->set_player(slot);
    parts.push_back(std::move(world));
    parts.push_back(std::make_unique<NotInTitles>(std::move(effects)));
    parts.push_back(std::make_unique<NotInTitles>(std::move(weapons)));
    parts.push_back(std::make_unique<view::HudView>(services, translate));
    if (services.audio != nullptr) {
        parts.push_back(std::make_unique<view::SoundView>(*services.audio, [read = services.read](const std::string& path) {
            auto file = read(path);
            return file ? file : read("convert/" + path);
        }));
    }
    return parts;
}

}  // namespace blasto::app
