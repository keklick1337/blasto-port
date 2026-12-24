// Pictures of what src/game/effects keeps: particles, billboards, flames, steam, ribbons, sprites on the screen, bars.
#pragma once

#include "game/actors/draw_state.h"
#include "game/effects/effects.h"
#include "view/hud/game_font.h"
#include "view/view_part.h"
#include "view/world/presence.h"

#include <array>
#include <memory>

namespace blasto::view {

class EffectsView final : public ViewPart {
public:
    // `actors`: the actors as they are drawn, for what hangs on them; captured before this part's tick(). `presence`:
    // which of them come or go, null: none.
    EffectsView(const ViewServices& services, const ActorDrawList& actors, const Presence* presence = nullptr)
        : renderer_(services.renderer), textures_(services.textures), options_(services.options), actors_(actors),
          presence_(presence), fonts_(services.textures, nullptr, services.options) {}

    // The player whose screen this is: he sees his own bars and sprites and those for everybody.
    void set_player(int slot) { slot_ = slot; }

    void reset() override;
    void tick(const World& world) override;
    void draw(const World& world, Scene& scene) override;

private:
    // The state of one tick.
    struct Moment {
        std::array<Emitter, kMaxEmitters> emitters{};
        std::array<blasto::Billboard, kMaxBillboards> billboards{};
        std::vector<blasto::ScreenSprite> sprites;
        EffectPictures pictures;
        s32 frame = 0;
    };

    bool is_mine(int slot) const { return slot < 0 || slot == slot_; }
    std::optional<Transform> place_of(EntityRef actor, float alpha) const;
    float share_of(EntityRef actor, float alpha) const;

    void draw_emitters(Scene& scene);
    void draw_emitter(Scene& scene, const Emitter& before, const Emitter& now);
    void draw_billboards(Scene& scene);
    void draw_billboard(Scene& scene, const blasto::Billboard& before, const blasto::Billboard& now);
    void draw_flame(Scene& scene, const JetFlame& flame, float size);
    void draw_steam_jet(Scene& scene, const SteamJet& before, const SteamJet& now);
    void draw_ribbon(Scene& scene, const EnergyRibbon& ribbon);
    void draw_sprites(Scene& scene);
    void draw_meter(Scene& scene, const MeterBar& bar, float offset_y);
    void draw_look_frame(Scene& scene, const LookFrame& before, const LookFrame& now);

    sh::frame::Renderer& renderer_;
    TextureStore& textures_;
    const ViewOptions& options_;
    const ActorDrawList& actors_;
    const Presence* presence_;
    GameFonts fonts_;
    int slot_ = 0;
    bool fresh_ = true;
    Moment before_, now_;
    std::vector<blasto::Billboard> leaving_;  // of actors that are on their way out
};

}  // namespace blasto::view
