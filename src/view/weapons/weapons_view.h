// Pictures of what src/game/weapons keeps: bolts, lock markers, energy rings, glowing discs, the number of shots left
// and the names of collected weapons. The glow of shots and guns are billboards and belong to the effects.
#pragma once

#include "game/actors/draw_state.h"
#include "game/weapons/weapon_state.h"
#include "view/hud/game_font.h"
#include "view/view_part.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::view {

class WeaponsView final : public ViewPart {
public:
    // The player's language for a text of the game; the text itself when there is no translation.
    using Translate = std::function<std::string(std::string_view)>;

    // `actors`: the actors as they are drawn, for the markers on them; captured before this part's tick().
    WeaponsView(const ViewServices& services, const ActorDrawList& actors, Translate translate = {});

    // The player whose screen this is: he sees his own markers and texts.
    void set_player(int slot) { slot_ = slot; }

    void reset() override;
    void tick(const World& world) override;
    void draw(const World& world, Scene& scene) override;

private:
    struct Marker {
        EntityRef target{};
        float offset_y = 0.f;  // of its middle from the target's place
    };

    void draw_bolt(Scene& scene, const BoltPicture& bolt, Vec3 pos) const;
    void draw_marker(Scene& scene, const Marker& marker) const;
    void draw_ring(Scene& scene, const RingPicture& before, const RingPicture& now) const;
    void draw_disc(Scene& scene, const GlowDisc& before, const GlowDisc& now) const;
    void draw_texts(Scene& scene);
    std::string tr(std::string_view text) const { return translate_ ? translate_(text) : std::string(text); }

    sh::frame::Renderer& renderer_;
    const ViewOptions& options_;
    const ActorDrawList& actors_;
    GameFonts fonts_;
    Translate translate_;
    int slot_ = 0;
    bool fresh_ = true;
    WeaponPictures before_, now_;
    std::vector<Marker> markers_;
};

}  // namespace blasto::view
