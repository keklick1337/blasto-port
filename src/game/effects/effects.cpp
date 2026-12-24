#include "game/effects/effects.h"

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace blasto {

namespace {

// The rotation of the world into the space of a player's camera.  // [8003AC8C]
Matrix view_rotation(const PlayerState& player) {
    Matrix camera = rot_matrix_yxz(player.camera_rot);
    scale_matrix(camera, player.view_scale);
    return transpose(camera);
}

bool camera_under_water(const World& world, const PlayerState& player) {
    const Actor* camera = world.actor(player.camera);
    return camera != nullptr && camera->water_y <= camera->pos.y;
}

}  // namespace

Effects::Sight Effects::sight_of(const Vec3i& pos, s32 distance) const {
    Sight best;
    s32 best_distance = std::numeric_limits<s32>::max();
    bool best_visible = false;
    for (const PlayerState& player : world_.players()) {
        if (player.connected == 0) continue;
        // The original subtracts in 16 bits.
        const Vec3s offset{static_cast<s16>(wrap_sub(pos.x, player.camera_pos.x)),
                           static_cast<s16>(wrap_sub(pos.y, player.camera_pos.y)),
                           static_cast<s16>(wrap_sub(pos.z, player.camera_pos.z))};
        const s32 far = std::max({std::abs(s32{offset.x}), std::abs(s32{offset.y}), std::abs(s32{offset.z})});
        Sight sight;
        sight.under_water = camera_under_water(world_, player);
        sight.near = far <= distance;
        // The offset goes in twice, as translation and as vertex, for one more bit.
        const s32 eye_z = apply_rotation(view_rotation(player), offset).z;
        sight.depth = std::clamp(eye_z * 2, 0, 0xFFFF) >> 3;
        const bool visible = sight.near && sight.depth != 0;
        if (visible > best_visible || (visible == best_visible && far < best_distance)) {
            best = sight;
            best_distance = far;
            best_visible = visible;
        }
    }
    return best;
}

bool Effects::near_a_camera(const Vec3i& pos, s32 distance) const {
    return std::ranges::any_of(world_.players(), [&](const PlayerState& player) {
        return player.connected != 0 && std::abs(wrap_sub(pos.x, player.camera_pos.x)) <= distance &&
               std::abs(wrap_sub(pos.y, player.camera_pos.y)) <= distance &&
               std::abs(wrap_sub(pos.z, player.camera_pos.z)) <= distance;
    });
}

int Effects::slot_of(const Actor& actor) const {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& player = world_.player(slot);
        const Actor* body = player.connected != 0 ? world_.actor(player.actor) : nullptr;
        if (body == nullptr) continue;
        if (body == &actor || body->jetpack == actor.self || body->gun == actor.self) return slot;
    }
    return world_.nearest_player(actor.pos);
}

void Effects::begin_tick() {
    if (pictures_taken_ == 0) return;
    pictures_taken_ = 0;
    pictures_.meters.clear();
    pictures_.lives.clear();
    pictures_.tints.clear();
    pictures_.look_frames.clear();
    // While the game is paused no script draws them again. In the original they are gone from the picture then.
    if (world_.game().paused != 0) return;
    pictures_.steam_jets.clear();
    pictures_.flames.clear();
    pictures_.ribbons.clear();
}

void Effects::update() {
    update_shadows();
    const GameState& game = world_.game();
    // The first frames of a level and the last one, before the change, show nothing.
    if (game.frame < 20 || (game.next_level != kNextLevelNone && game.seamless_level_change == 0)) {
        for (Emitter& emitter : emitters_) emitter.shown = 0;
        for (Billboard& billboard : billboards_) billboard.shown = 0;
        return;
    }
    if (game.paused == 0) update_emitters();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (world_.player(slot).connected != 0) update_player_health(slot);
    }
    if (game.paused == 0) update_billboards();
}

// --- Stored state ----------------------------------------------------------------------------------------------------

namespace {

void sync(StateIo& io, Rgb& color) {
    io.sync(color.r);
    io.sync(color.g);
    io.sync(color.b);
}

}  // namespace

void Particle::sync(StateIo& io) {
    for (s16* value : {&angle, &angle_step, &offset_x, &offset_y, &vel_x, &vel_y, &width, &height, &red, &green, &blue,
                       &respawn_period, &next_respawn, &start_delay, &shown_x, &shown_y, &shown_angle}) {
        io.sync(*value);
    }
    for (u8* value : {&column, &row, &lives, &shown, &shown_life}) io.sync(*value);
    blasto::sync(io, shown_color);
}

void Emitter::sync(StateIo& io) {
    io.sync(used);
    if (used == 0) {
        if (io.is_loading()) *this = {};
        return;
    }
    io.sync(serial);
    io.sync(pos);
    for (s16* value : {&age, &type, &frames_left, &view_distance, &particle_count}) io.sync(*value);
    io.sync(flags);
    io.sync(shown);
    io.sync(shown_additive);
    if (particle_count < 0 || particle_count > kMaxParticles || emitter_def(type) == nullptr) {
        io.fail();
        *this = {};
        return;
    }
    for (int i = 0; i < particle_count; ++i) particles[static_cast<std::size_t>(i)].sync(io);
}

void Billboard::sync(StateIo& io) {
    io.sync(used);
    // The next billboard of the slot goes on with these.
    io.sync(generation);
    io.sync(angle);
    if (used == 0) {
        if (io.is_loading()) {
            const u8 kept_generation = generation;
            const s16 kept_angle = angle;
            *this = {};
            generation = kept_generation;
            angle = kept_angle;
        }
        return;
    }
    io.sync(serial);
    io.sync(type);
    io.sync(pos);
    io.sync(owner);
    io.sync(flags);
    for (s16* value : {&age, &size, &width, &height, &depth_bias, &shown_angle}) io.sync(*value);
    for (u8* value : {&column, &row, &shown, &shown_column, &shown_row}) io.sync(*value);
    blasto::sync(io, color);
    blasto::sync(io, shown_color);
    for (Vec3i& corner : corners) io.sync(corner);
    if (billboard_def(type) == nullptr) {
        io.fail();
        *this = {};
    }
}

void ScreenSprite::sync(StateIo& io) {
    io.sync(handle);
    io.sync(slot);
    io.sync(texture);
    for (s16* value : {&x, &y, &width, &height, &angle, &pivot_x, &pivot_y}) io.sync(*value);
    blasto::sync(io, color);
    io.sync(depth);
    io.sync(flags);
}

void PlayerMeters::sync(StateIo& io) {
    for (s32* value :
         {&health_always_shown, &health_timer, &shown_health, &shown_air, &shown_fuel, &lives_sprite, &lives_raised}) {
        io.sync(*value);
    }
}

void BossMeter::sync(StateIo& io) {
    io.sync(frame);
    io.sync(health);
    io.sync(timer);
}

void Effects::sync(StateIo& io) {
    io.sync_parts(emitters_, 1 << 16);
    io.sync_parts(billboards_, 2 << 16);
    io.sync_parts(screen_sprites_, 3 << 16);
    io.sync(meters_);
    io.sync(boss_meter_);
    io.sync(ribbon_time_);
    io.sync(ribbon_length_);
    io.sync(serial_);
    io.sync(sprite_handle_);
    if (io.is_loading()) {
        pictures_ = {};
        pictures_taken_ = 0;
    }
}

}  // namespace blasto
