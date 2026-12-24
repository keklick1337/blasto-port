#include "view/hud/crosshair.h"

#include "game/player/free_view.h"
#include "game/world.h"

namespace blasto::view {

void Crosshair::tick(World& world, int slot) {
    before_ = now_;
    now_ = Shown::No;
    const PlayerState& state = world.player(slot);
    const Actor* player = world.actor(state.actor);
    if (state.controls_locked != 0 || world.game().title_state != 0 || player == nullptr || player->mount) return;
    if (const auto aim = aim_point(world, slot)) now_ = aim->target ? Shown::OnTarget : Shown::Yes;
}

void Crosshair::draw(Scene& scene) const {
    if (before_ == Shown::No || now_ == Shown::No) return;
    const Color color = now_ == Shown::OnTarget ? Color{255, 70, 50} : Color{235, 235, 235};
    constexpr float x = kCrosshairX, y = kCrosshairY;
    constexpr float kWide = 1.6f;  // canvas pixels are narrow
    constexpr float kGap = 2.f, kLength = 4.f;
    // The dark rim first, so that it is seen before a bright sky.
    for (const bool rim : {true, false}) {
        ScreenStyle style;
        style.order = 3;
        style.blend = Blend::Alpha;
        style.opacity = rim ? 0.55f : 0.9f;
        const float more = rim ? 0.5f : 0.f, width = rim ? 1.7f : 0.7f;
        const Color c = rim ? Color{0, 0, 0} : color;
        for (const float way : {-1.f, 1.f}) {
            scene.screen_line(x + way * (kGap - more) * kWide, y, x + way * (kGap + kLength + more) * kWide, y, width,
                              c, style);
            scene.screen_line(x, y + way * (kGap - more), x, y + way * (kGap + kLength + more), width, c, style);
        }
    }
}

}  // namespace blasto::view
