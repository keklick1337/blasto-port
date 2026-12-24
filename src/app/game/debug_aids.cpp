#include "app/game/debug_aids.h"

#include "engine/log/sh_log.h"
#include "game/debug/debug_tools.h"
#include "game/math/angles.h"
#include "game/script/script_system.h"
#include "game/weapons/weapon_table.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <limits>

namespace blasto::app {

namespace {

// Added to the square of a range: nothing is so near. Twice the sum still fits into 32 bits.
constexpr s32 kBlind = -0x30000000;
constexpr s32 kStays = 0x20000;  // of Actor::sense_flags: it is not removed for being far away
constexpr s16 kFullTank = 3000, kFullAir = 2000;

void keep_full(World& world) {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState& player = world.player(slot);
        const Actor* body = world.actor(player.actor);
        if (player.connected == 0 || body == nullptr) continue;
        PlayerWeapons& weapons = world.system<Weapons>().player(slot);
        if (weapons.special_weapon > 0 && weapons.special_weapon < kWeaponCount) {
            const s16 full = kWeapons[static_cast<std::size_t>(weapons.special_weapon)].ammo;
            weapons.ammo = std::max(weapons.ammo, full);
        }
        if (Actor* pack = world.actor(body->jetpack); pack != nullptr && pack->script_short_b > 0)
            pack->script_short_b = std::max(pack->script_short_b, kFullTank);
        player.air = std::max(player.air, kFullAir);
    }
}

void collect_scripts(ScriptSystem& system, s32 first, std::vector<s32>& numbers) {
    for (s32 n = first; const ScriptInstance* s = system.scripts().find(n); n = s->next_sibling) {
        numbers.push_back(n);
        collect_scripts(system, s->first_child, numbers);
    }
}

}  // namespace

void DebugAids::connect(World& world) {
    actions_.clear();
    senses_.clear();
    frozen_.clear();
    hidden_ = original_ = {};
    used_ = false;
    world.on_phase(Phase::Status, [this](World& w) {
        for (const auto& [what, action] : std::exchange(actions_, {})) {
            SH_LOG_INFO(GAME, "debug: %s", what.c_str());
            action(w);
        }
    });
    // Also those that the scripts of this tick have made: they look around at once.
    world.on_phase(Phase::Contacts, [this](World& w) {
        if (unseen) blind(w);
    });
}

void DebugAids::note_use() {
    if (std::exchange(used_, true)) return;
    SH_LOG_INFO(GAME, "this game is played with debug aids from here on");
}

void DebugAids::ask(std::string what, std::function<void(World&)> action) {
    note_use();
    actions_.emplace_back(std::move(what), std::move(action));
}

void DebugAids::blind(World& world) {
    for (const EntityRef ref : debug::enemies_near(world, 0, 0)) {
        Actor& enemy = *world.actor(ref);
        if (enemy.sight_range_squared_bonus == kBlind) continue;
        senses_.push_back({ref, enemy.sight_range_squared_bonus, enemy.near_range_squared_bonus});
        enemy.sight_range_squared_bonus = enemy.near_range_squared_bonus = kBlind;
    }
}

void DebugAids::before_tick(World& world) {
    if (any()) note_use();
    if (endless) keep_full(world);
    GameState& game = world.game();
    const auto switch_on = [](bool on, s32& field, std::pair<s32, s32>& before) {
        before = {on && field == 0 ? 1 : 0, field};
        if (on) field = 1;
    };
    switch_on(show_hidden, game.ignore_required_flags, hidden_);
    switch_on(original_cheats, game.cheats_enabled, original_);
    // The scripts that measure for themselves; this very tick measures anew when they are done.
    if (unseen)
        for (const EntityRef ref : debug::enemies_near(world, 0, 0))
            world.actor(ref)->player_distance_squared = kFarAway;
    if (!freeze_enemies) return;
    for (const EntityRef ref : debug::enemies_near(world, 0, 0)) {
        Actor& enemy = *world.actor(ref);
        Frozen& f = frozen_.emplace_back(
            Frozen{ref, enemy.vel, enemy.local_vel, enemy.sense_flags, enemy.gravity, enemy.forward_speed, {}});
        enemy.vel = {};
        enemy.local_vel = {};
        enemy.sense_flags &= kStays;
        enemy.gravity = enemy.forward_speed = 0;
        collect_scripts(world.scripts(), enemy.first_script, f.scripts);
        for (const s32 number : f.scripts) ++world.scripts().scripts()[number].pause_count;
    }
}

// Only what still is as before_tick() left it: a shot that hit in between counts.
void DebugAids::after_tick(World& world, const PlayerInput& input) {
    GameState& game = world.game();
    if (hidden_.first != 0 && game.ignore_required_flags == 1) game.ignore_required_flags = hidden_.second;
    if (original_.first != 0 && game.cheats_enabled == 1) game.cheats_enabled = original_.second;
    hidden_ = original_ = {};
    for (const Senses& s : senses_) {
        Actor* enemy = world.actor(s.actor);
        if (enemy == nullptr) continue;
        if (enemy->sight_range_squared_bonus == kBlind) enemy->sight_range_squared_bonus = s.sight;
        if (enemy->near_range_squared_bonus == kBlind) enemy->near_range_squared_bonus = s.near;
    }
    senses_.clear();
    for (const Frozen& f : frozen_) {
        Actor* enemy = world.actor(f.actor);
        for (const s32 number : f.scripts) {
            ScriptInstance* script = world.scripts().scripts().find(number);
            if (script != nullptr && script->owner == f.actor && script->pause_count > 0) --script->pause_count;
        }
        if (enemy == nullptr) continue;
        if (enemy->vel == Vec3i{}) enemy->vel = f.vel;
        if (enemy->local_vel == Vec3s{}) enemy->local_vel = f.local_vel;
        if (enemy->sense_flags == (f.sense_flags & kStays)) enemy->sense_flags = f.sense_flags;
        if (enemy->gravity == 0) enemy->gravity = f.gravity;
        if (enemy->forward_speed == 0) enemy->forward_speed = f.forward_speed;
    }
    frozen_.clear();
    cheats.after_tick(world, input);
}

void DebugAids::release(World& world) const {
    if (cheats.god && world.player(0).invulnerable == 1) world.player(0).invulnerable = 0;
}

}  // namespace blasto::app
