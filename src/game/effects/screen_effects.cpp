#include "game/effects/effects.h"

#include <algorithm>

namespace blasto {

namespace {

constexpr s32 kActorIsDying = 0x20;  // Actor::flags
constexpr s32 kBossBarFrames = 75;
constexpr s32 kMeterStep = 100;  // how fast a bar grows, per frame

u8 to_byte(s32 value) { return static_cast<u8>(value); }

// Falls at once, rises step by step.
void follow(s32& shown, s32 value) { shown = value - shown > kMeterStep ? shown + kMeterStep : value; }

}  // namespace

// --- Sprites ---------------------------------------------------------------------------------------------------------

s32 Effects::create_screen_sprite(std::string_view texture) {
    if (texture.size() >= 12) return 0;
    ScreenSprite sprite;
    sprite.handle = ++sprite_handle_;
    sprite.texture = texture;
    screen_sprites_.insert(screen_sprites_.begin(), std::move(sprite));
    return sprite_handle_;
}

ScreenSprite* Effects::screen_sprite(s32 handle) {
    const auto found = std::ranges::find(screen_sprites_, handle, &ScreenSprite::handle);
    return found != screen_sprites_.end() ? &*found : nullptr;
}

void Effects::destroy_screen_sprite(s32 handle) {
    std::erase_if(screen_sprites_, [&](const ScreenSprite& sprite) { return sprite.handle == handle; });
}

void Effects::clear_screen_sprites() { screen_sprites_.clear(); }

// --- Lives -----------------------------------------------------------------------------------------------------------

void Effects::show_lives(int slot, s32 mode) {
    const PlayerState& player = world_.player(slot);
    PlayerMeters& meters = meters_[static_cast<std::size_t>(slot)];
    if (player.lives < 0) return;
    if (mode == 2) {
        pictures_.lives.push_back(
            {static_cast<s8>(slot), static_cast<s16>(meters.lives_raised != 0 ? 0xBD : 0xCC), player.lives});
    } else if (mode != 0) {
        const Actor* body = world_.actor(player.actor);
        // Over the fuel gauge when he wears the jetpack.
        meters.lives_raised = body != nullptr && body->jetpack ? 1 : 0;
        meters.lives_sprite = create_screen_sprite("BLASTO");
        ScreenSprite& face = *screen_sprite(meters.lives_sprite);
        face.slot = static_cast<s8>(slot);
        face.x = 0xE0;
        face.y = meters.lives_raised != 0 ? 0xB9 : 0xC8;
        face.width = 0x20;
        face.height = 0x14;
        face.flags = kSpriteAdd;
    } else if (meters.lives_sprite != 0) {
        destroy_screen_sprite(meters.lives_sprite);
        meters.lives_sprite = 0;
    }
}

// --- Meters ----------------------------------------------------------------------------------------------------------

bool Effects::draw_meter(MeterBar::Kind kind, int slot, s32 segments, s32 y, s32 shift, Rgb color) {
    const auto is_dying = [&](int number) {
        const Actor* body = world_.actor(world_.player(number).actor);
        return body == nullptr || (body->flags & kActorIsDying) != 0;
    };
    bool hidden = world_.game().title_state != 0 || world_.game().paused != 0;
    if (slot >= 0) {
        hidden |= is_dying(slot);
    } else {
        bool nobody = true;
        for (int i = 0; i < kMaxPlayers; ++i) nobody &= world_.player(i).connected == 0 || is_dying(i);
        hidden |= nobody;
    }
    if (hidden) return true;
    if (segments > 0) {
        pictures_.meters.push_back({kind, static_cast<s8>(slot), std::min(segments, 20), y, shift, color});
    }
    return false;
}

void Effects::update_player_health(int slot) {
    Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr) return;
    PlayerMeters& meters = meters_[static_cast<std::size_t>(slot)];
    s32& timer = meters.health_timer;
    s32& shown = meters.shown_health;
    if (shown != body->health) timer = kHealthBarFrames;
    body->health = std::max<s16>(body->health, 0);
    follow(shown, body->health);
    if (world_.game().paused != 0) {
        timer = 10;
    } else if (meters.health_always_shown != 0) {
        timer = kHealthBarFrames;
    } else if (timer != 0 && shown != 0) {
        --timer;
    } else {
        return;
    }
    const s32 segments = ((shown * 10) >> 12) + 1;
    if (segments <= 0) return;
    Rgb color{0, 100, 0x19};  // more than the usual maximum
    if (shown <= 6000) {
        const bool fades = timer + 1 < 10;
        const s32 red = (fades ? (timer * 3681) >> 12 : 9) * (15 - segments);
        const s32 green = (fades ? (timer * 2863) >> 12 : 7) * segments;
        color = {to_byte(red), to_byte(green), to_byte(green * 2)};
    }
    if (segments == 1) timer = kHealthBarFrames / 2;
    if (draw_meter(MeterBar::Kind::Health, slot, segments, 0xCE, 0, color)) timer = 0;
}

void Effects::show_boss_health(s32 health, s32 max_health) {
    const s32 frame = world_.game().frame;
    if (boss_meter_.frame != frame - 1 || boss_meter_.health != health) boss_meter_.timer = kBossBarFrames;
    boss_meter_.frame = frame;
    boss_meter_.health = health;
    if (boss_meter_.timer == 0 || max_health == 0) return;
    if (meters_[0].health_always_shown == 0) --boss_meter_.timer;

    const s32 percent = std::min(wrap_mul(health, 100) / max_health, 100);
    s32 segments = (percent * 800) >> 12;
    if (segments == 0 && health != 0) segments = 1;
    const s32 light = boss_meter_.timer < 10 ? boss_meter_.timer * 10 : 100;
    const s32 red = ((100 - percent) * 4800) >> 12;
    const s32 blue = (percent * 4800) >> 12;
    const auto channel = [&](s32 value) { return to_byte(static_cast<s32>(static_cast<u32>(light * value * 5) >> 9)); };
    if (draw_meter(MeterBar::Kind::Boss, -1, segments, 0x18, 1, {channel(red), 0, channel(blue)})) {
        boss_meter_.timer = 0;
    }
}

void Effects::show_air(int slot) {
    PlayerMeters& meters = meters_[static_cast<std::size_t>(slot)];
    follow(meters.shown_air, world_.player(slot).air);
    const s32 segments = std::min(((meters.shown_air * 0x28) >> 12) + 1, 20);
    draw_meter(MeterBar::Kind::Air, slot, segments, 0xCA, 1, {0x1E, 0x1E, 0x80});
}

void Effects::show_fuel(int slot, s32 fuel) {
    const Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr || (body->flags & kActorIsDying) != 0 || world_.game().title_state != 0) return;
    PlayerMeters& meters = meters_[static_cast<std::size_t>(slot)];
    follow(meters.shown_fuel, fuel);
    const s32 segments = std::min(((meters.shown_fuel * 0x1B) >> 12) + 1, 20);
    draw_meter(MeterBar::Kind::Fuel, slot, segments, 0xCA, 1, {0x64, 0x64, 0x42});
}

}  // namespace blasto
