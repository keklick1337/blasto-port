// The texts over the game: what scripts write and the title of a level. The bars, the lives and the weapon belong to the
// parts that know them (effects, weapons).
#pragma once

#include "game/world.h"
#include "view/hud/game_font.h"
#include "view/view_part.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace blasto::view {

class HudView final : public ViewPart {
public:
    // The player's language for a text of the game; the text itself when there is no translation.
    using Translate = std::function<std::string(std::string_view)>;

    explicit HudView(const ViewServices& services, Translate translate = {});

    void reset() override { texts_.clear(), last_texts_.clear(), title_.clear(); }
    void tick(const World& world) override;
    void draw(const World& world, Scene& scene) override;

private:
    struct Text {
        int x = 0, y = 0;
        Color color;
        std::string text;
    };
    void read_titles(const TextureStore::ReadFile& read);
    std::string tr(std::string_view text) const { return translate_ ? translate_(text) : std::string(text); }

    sh::frame::Renderer& renderer_;
    const ViewOptions& options_;
    GameFonts fonts_;
    Translate translate_;
    std::map<int, std::vector<std::string>> titles_;  // by level number, of tables/titles.json
    std::vector<Text> texts_, last_texts_;  // of the last two ticks
    std::vector<std::string> title_;        // shown now
    std::string title_key_;                 // of its lines among the translations
};

}  // namespace blasto::view
