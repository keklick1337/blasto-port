#include "game/weapons/weapons.h"

#include "game/state_io.h"

namespace blasto {

void Weapons::sync(StateIo& io) {
    for (PlayerWeapons& w : players_) w.sync(io);
    shared_.sync(io);
}

void Weapons::begin_tick() {
    pictures_ = {};
    pictures_.markers.swap(gun_markers_);
}

void Weapons::update_effects() {
    const GameState& game = world_.game();
    // The first frames of a level and the last one, before the change, show nothing.
    if (game.frame < 20 || (game.next_level != kNextLevelNone && game.seamless_level_change == 0)) return;
    if (game.paused == 0) {
        if (shared_.heavy_effect_a != 0) --shared_.heavy_effect_a;
        if (shared_.heavy_effect_b != 0) --shared_.heavy_effect_b;
    }
    for (int slot = 0; slot < kMaxPlayers; ++slot) {  // the ammo number, also while the game is paused
        PlayerWeapons& w = player(slot);
        if (w.special_weapon == 0 || w.ammo <= 0) w.ammo_display_timer = 0;
        if (w.ammo_display_timer == 0) continue;
        --w.ammo_display_timer;
        const s32 light = w.ammo_display_timer < 25 ? w.ammo_display_timer * 5 : 127;
        pictures_.ammo.push_back(
            {slot, w.ammo, {static_cast<u8>(light * 2), static_cast<u8>(light), static_cast<u8>(light)}});
    }
}

void Weapons::interrupt_while_paused() {
    if (world_.game().paused == 0 && world_.game().reloading == 0) return;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (world_.player(slot).connected != 0) interrupt(slot);
    }
}

}  // namespace blasto
