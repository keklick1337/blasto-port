#include "app/touch/play_controls.h"

#include "app/game/session.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_links.h"
#include "game/player/player_system.h"
#include "game/weapons/weapons.h"
#include "game/world.h"

#include <algorithm>
#include <array>
#include <string>

namespace blasto::app {

namespace {

// Thumbs rest at the lower corners. The right one has what it presses all the time under it and the rest around that.
constexpr std::array<sh::input::touch::ControlInfo, kTouchControls> kTable = {{
    {"stick", {.14f, .70f, .38f}, true},
    {"shoot", {.895f, .70f, .24f}},
    {"jump", {.80f, .86f, .19f}},
    {"special", {.79f, .62f, .165f}},
    {"press", {.71f, .72f, .17f}},
    {"dodge_left", {.86f, .46f, .13f}},
    {"dodge_right", {.95f, .46f, .13f}},
    {"dive", {.70f, .90f, .15f}},
    {"camera", {.71f, .53f, .13f}},
    {"pause", {.955f, .10f, .12f}},
    {"map", {.875f, .10f, .12f}},
}};

// PlayerController::use_and_hit() and use_in_water() look for a switch like this; the button shows a little before it
// is in reach.
bool switch_ahead(World& world, int slot, const Actor& self, bool in_water) {
    constexpr s32 kWalls = 3, kEarlier = 0x50;
    PlayerSystem& players = world.system<PlayerSystem>();
    CollisionSystem& collision = world.system<CollisionSystem>();
    const PlayerBody& body = players.body(slot);
    Vec3i from = self.pos, way{};
    Vec3s angles = self.rot;
    if (in_water) {
        if (self.anim_id != 0x00 && self.anim_id != 0x09) angles.x = static_cast<s16>(angles.x + 0x400);
    } else {
        from.y -= 0x1CC;
        angles.y = static_cast<s16>(body.aim_yaw);
    }
    add_rotated_forward(way, angles, self.depth + (in_water ? 0x64 : 0x1E) + kEarlier);
    PlayerLinks& links = players.links();
    const EntityRef last = collision.last_level();
    const RayHit hit = links.cast_ray(from, way, kWalls);
    collision.last_level() = last;
    Surface surface;
    if (!hit || !links.surface_of(hit, surface) || surface.tag() <= 0 ||
        !links.find_tagged(surface.tag(), surface.tag_id))
        return false;
    // Many walls have a tag. These are the ones whose scripts wait for a hand.
    constexpr std::array<std::string_view, 5> kSwitches{"BUTTON", "BUTTONB", "SWITCH", "SWITCH1", "NOPRESS"};
    const LevelData* data = levels(world).data(hit.level);
    const auto tag = static_cast<std::size_t>(surface.tag() - 1);
    if (data == nullptr || tag >= data->geometry->file.effect_names.size()) return false;
    const std::string& name = data->geometry->file.effect_names[tag];
    return std::find(kSwitches.begin(), kSwitches.end(), name) != kSwitches.end();
}

}  // namespace

std::span<const sh::input::touch::ControlInfo> touch_control_table() { return kTable; }

PlaySituation situation_of(World& world, int slot) {
    PlaySituation now;
    const PlayerState& player = world.player(slot);
    const Actor* self = world.actor(player.actor);
    if (self == nullptr || world.game().paused != 0) return now;
    now.controls = player.controls_locked == 0;
    now.gallery = level_name(world.game().level_id) == "BABES";
    now.health = self->health;
    const auto mode = static_cast<MovementMode>(player.movement_mode);
    using Moves = PlaySituation::Moves;
    now.moves = mode == MovementMode::Jetpack      ? Moves::Jetpack
                : mode == MovementMode::UnderWater ? Moves::Water
                : mode == MovementMode::Hanging    ? Moves::Hanging
                                                   : Moves::Ground;
    now.special = world.system<Weapons>().player(slot).special_weapon != 0;
    if (now.controls && !now.gallery && now.moves != Moves::Hanging)
        now.press = static_cast<bool>(self->mount) || switch_ahead(world, slot, *self, now.moves == Moves::Water);
    return now;
}

std::uint32_t controls_for(const PlaySituation& now) {
    using C = TouchControl;
    using Moves = PlaySituation::Moves;
    if (!now.controls) return bit(C::Pause);
    std::uint32_t bits = bit(C::Stick) | bit(C::Jump) | bit(C::Pause);
    if (now.gallery) return bits | bit(C::DodgeLeft) | bit(C::DodgeRight) | bit(C::Special) | bit(C::Press);
    bits |= bit(C::Map);
    if (now.moves == Moves::Hanging) return bits;
    bits |= bit(C::Shoot) | bit(C::Dive);
    // With the jetpack the stick goes sideways, and the right dodge stands for the hovering.
    if (now.moves != Moves::Jetpack) bits |= bit(C::DodgeLeft) | bit(C::DodgeRight) | bit(C::Camera);
    else if (!now.modern) bits |= bit(C::DodgeRight);
    if (now.special) bits |= bit(C::Special);
    if (now.press) bits |= bit(C::Press);
    return bits;
}

}  // namespace blasto::app
