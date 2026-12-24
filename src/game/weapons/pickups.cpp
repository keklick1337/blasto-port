// Power-ups: weapons, ammunition, health and what else floats in a bubble.

#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <string_view>

namespace blasto {

using namespace weapons;

namespace {

// Kinds of power-ups beside the numbers of the weapons.
constexpr s32 kPickupHealth = 19;
constexpr s32 kPickupLife = 20;
constexpr s32 kPickupGold = 21;
constexpr s32 kPickupGodMode = 22;
constexpr s32 kPickupInvisible = 23;
constexpr s32 kPickupJetpack = 24;
constexpr s32 kPickupFuel = 25;
constexpr s32 kNoKind = 0x29A;

// Results of collect_powerup beside the kinds.
constexpr s32 kRefused = 0x45;
constexpr s32 kSameWeapon = 0x46;

constexpr s32 kPickupSound = 0x2F;
constexpr s16 kFullTank = 3000;
constexpr s32 kFullHealth = 0x1F40;

// The third letter of the model's name tells the kind: PUR... is the rapid gun.  // [800945B4]
s32 kind_of_model(std::string_view name) {
    switch (name.size() > 2 ? name[2] : '\0') {
        case 'S':
            return kWeaponPistol;
        case 'N':
            return kWeaponNuke;
        case 'X':
            return kWeaponXenomatic;
        case 'F':
            return kWeaponFlame;
        case 'H':
            return kWeaponHeatSeeker;
        case 'R':
            return kWeaponRapid;
        case 'C':
            return kWeaponFreezer;
        case 'M':
            return kWeaponMegaBlast;
        case 'J':
            return kPickupJetpack;
        case 'G':
            return kPickupFuel;
        case 'V':
            return kPickupHealth;
        case 'E':
            return kPickupLife;
        case 'I':
            return kPickupGodMode;
        case 'Z':
            return kPickupInvisible;
        default:
            return kNoKind;
    }
}

s16 low(s32 value) { return static_cast<s16>(value); }

}  // namespace

Actor& Weapons::spawn_powerup(int slot, s32 weapon, s32 ammo, s32 flags) {
    Actor& powerup = links_->create_actor("");
    // The script takes the player's position: he is the one who set it off.
    world_.scripts().start_for(slot, powerup.self, "powerup", kObj);
    powerup.script_short_a = low(weapon);
    powerup.script_short_b = 3;
    powerup.script_short_c = low(ammo);
    powerup.script_short_d = low(flags);
    return powerup;
}

void Weapons::give_laser_upgrade(int slot) {
    spawn_powerup(slot, kWeaponRapid, 0, 1);
    world_.scripts().start_for(slot, world_.game().self, "showLaz", kGlobal, {kNoKind});
}

void Weapons::give(int slot, s32 number, s32 ammo, s32 flags) {
    if (number < 1 || number >= kWeaponCount) return;
    const WeaponDefinition& weapon = kWeapons[static_cast<std::size_t>(number)];
    if (number != kWeaponPistol) {
        PlayerWeapons& w = player(slot);
        world_.scripts().start(world_.player(slot).actor, "getGun", kObj, {number});
        w.special_charge = std::min(w.special_charge, low(-weapon.reload));
        w.pistol_charge = -2;
        w.double_tap_active = 0;
        clear_locks(slot);
        w.special_weapon = low(number);
        w.endless = low(flags & 1);
        w.ammo = ammo == 0 ? s16{weapon.ammo} : low(ammo);
        w.ammo_display_timer = 85;
    }
    if ((flags & 2) == 0) links_->play(links_->level_bank(), weapon.pickup_sound, -1);
}

void Weapons::refill(int slot) {
    PlayerWeapons& w = player(slot);
    const PlayerState& state = world_.player(slot);
    if (Actor* body = world_.actor(state.actor)) {
        if (state.invulnerable != 0) {
            w.pending_health = low(w.max_health() - body->health);
        } else {
            body->health = w.max_health();
        }
        if (Actor* jetpack = world_.actor(body->jetpack)) jetpack->script_short_b = kFullTank;
    }
    links_->show_player_health(slot);
    if (w.special_weapon != 0) w.ammo = kWeapons[static_cast<std::size_t>(w.special_weapon)].ammo;
}

void Weapons::apply_pending_health(int slot) {
    PlayerWeapons& w = player(slot);
    if (w.pending_health != 0) links_->show_player_health(slot);
    if (Actor* body = world_.actor(world_.player(slot).actor)) {
        body->health = std::min(low(body->health + w.pending_health), w.max_health());
    }
    w.pending_health = 0;
}

s32 Weapons::collect_powerup(int slot, Actor& powerup, s32 mode) {
    PlayerWeapons& w = player(slot);
    PlayerState& state = world_.player(slot);
    Actor* body = world_.actor(state.actor);
    const EntityRef game = world_.game().self;
    if (mode == 4) {
        give_laser_upgrade(slot);
        return kNoKind;
    }
    const s32 kind = mode == 3 ? powerup.script_short_a : kind_of_model(links_->model_name(powerup));
    if (mode != 0 && mode != 3) {
        if (mode == 1) links_->play(kBankEffects, kPickupSound);
        return kind;
    }
    const s16 ammo = powerup.script_short_c;
    const s16 flags = powerup.script_short_d;
    s32 result = kNoKind;
    bool taken = true;
    bool sound = true;
    switch (kind) {
        case kWeaponPistol:
            sound = false;
            if (w.pistol_level < 2) {
                ++w.pistol_level;
                world_.scripts().start_for(slot, game, "showLaz", kGlobal, {1});
                w.pistol_charge = low(-kWeapons[kWeaponPistol].reload);
            }
            give(slot, kWeaponPistol, 0, 0);
            break;
        case kWeaponRapid:
        case kWeaponFlame:
        case kWeaponHeatSeeker:
        case kWeaponXenomatic:
        case kWeaponFreezer:
        case kWeaponNuke:
        case kWeaponMegaBlast:
            sound = false;
            result = kind;
            if (w.special_weapon == kind && kind != kWeaponXenomatic) {
                result = kind == kWeaponMegaBlast ? kSameWeapon : kNoKind;
            }
            give(slot, kind, ammo, flags);
            break;
        case kPickupHealth: {
            const s32 size = links_->model_name_number(powerup);
            const bool big = size == 2 || (links_->cheat_flags() & kCheatBigHealth) != 0;
            const s32 amount = big ? kFullHealth : (size + 1) * 3000;
            if (big) w.big_health = 1;
            if (state.invulnerable != 0) {
                w.pending_health = low(amount);
            } else if (body != nullptr) {
                body->health = big ? low(amount) : std::min(low(body->health + amount), w.max_health());
            }
            links_->show_player_health(slot);
            break;
        }
        case kPickupLife:
            world_.scripts().start_for(slot, game, "drawman", kGlobal);
            state.lives = low(state.lives + (links_->model_name_number(powerup) == 3 ? 2 : 1));
            break;
        case kPickupGold:
            break;
        case kPickupJetpack:
            result = kPickupJetpack;
            break;
        case kPickupFuel: {
            Actor* jetpack = body != nullptr ? world_.actor(body->jetpack) : nullptr;
            if (jetpack == nullptr) {
                taken = sound = false;
                result = kRefused;
                break;
            }
            result = kPickupFuel;
            jetpack->script_short_b = kFullTank;
            break;
        }
        case kPickupGodMode:
            if (body == nullptr || body->health <= 0 || (body->flags & kFlagCheatsDeath) != 0) {
                taken = sound = false;
                result = kRefused;
                break;
            }
            world_.scripts().start(state.actor, "godmode", kObj);
            break;
        case kPickupInvisible:
            world_.scripts().start(state.actor, "casper", kObj);
            break;
        default:
            taken = sound = false;
            break;
    }
    if ((flags & 4) == 0) {
        if (taken) links_->remark_pickup(slot, kind);
        if (sound) links_->play(kBankEffects, kPickupSound);
    }
    return result;
}

s32 Weapons::draw_banner(int slot, Actor* model, s32 text, s32 time) {
    constexpr s32 kStart = 0x29A;
    constexpr s32 kLaser = 0x29A;
    constexpr std::array<std::string_view, 9> kModels{"PUHS666", "PUCS666", "RAPID", "FLAME", "HEAT",
                                                      "INSTA",   "FREEZE",  "NUKE1", "MEGA"};
    PlayerWeapons& w = player(slot);
    const bool paused = world_.game().paused != 0;
    const s32 bright = time < 25 ? time * 4 : 100;  // fades in
    WeaponBanner banner;
    banner.slot = slot;
    if (text == 1 && !paused) {
        const Rgb& c = kPistolColors[static_cast<std::size_t>(w.pistol_level)];
        const auto part = [bright](s32 value) { return static_cast<u8>((value * bright * 40) >> 12); };
        banner.kind = WeaponBanner::Kind::PistolLevel;
        banner.value = w.pistol_level + 1;
        banner.y = 95;
        banner.color = {part(c.r), part(c.g), part(c.b)};
        pictures_.banners.push_back(banner);
        return 1;
    }
    if (text == kLaser && !paused) {
        const auto part = [bright](s32 value) { return static_cast<u8>((value * bright) >> 12); };
        banner.kind = WeaponBanner::Kind::LaserUpgrade;
        banner.y = 40;
        banner.color = {part(9200), part(2400), part(2760)};
        pictures_.banners.push_back(banner);
        return 1;
    }
    s32 result = 1;
    if (w.banner_frame == frame()) {
        w.banner_frame = frame() + 2;
    } else if (w.banner_frame == frame() + 1) {
        w.banner_frame = 0;
        result = 0;
    } else if (time >= 3) {
        w.banner_frame = frame();
    }
    if (time == kStart) {
        if (text < 0 || text >= static_cast<s32>(kModels.size())) return result;
        Actor& gun = links_->create_actor(kModels[static_cast<std::size_t>(text)]);
        world_.scripts().start_for(slot, gun.self, "rotGun", kObj);
        gun.scale = {0x400, 0x200, 0x400};
        gun.script_short_a = low(text);
        if (paused) gun.hidden = 1;
        return result;
    }
    if (model != nullptr) model->hidden = paused ? 1 : 0;
    if (paused) return result;
    if (model != nullptr && time < 25) model->scale = {low(time * 40), low((time * 40) >> 1), low(time * 40)};
    const s32 grey = time < 25 ? time * 5 : 125;
    banner.value = text;
    banner.y = 80;
    banner.color = {static_cast<u8>(grey), static_cast<u8>(grey * 2), static_cast<u8>(grey)};
    pictures_.banners.push_back(banner);
    return result;
}

void Weapons::use_bonus_switch(int slot, EntityRef subject, s32 kind) {
    ScriptSystem& scripts = world_.scripts();
    const EntityRef game = world_.game().self;
    const EntityRef body_ref = world_.player(slot).actor;
    const Actor* body = world_.actor(body_ref);
    if (body != nullptr) links_->play_at(body, kBankEffects, 0x3A);
    switch (kind) {
        case 0:
        case 1:
            scripts.start_for(slot, game, "dnpnuke", kGlobal);
            break;
        case 2:
            player(slot).big_health = 1;
            scripts.start_for(slot, game, "drawman", kGlobal);
            refill(slot);
            break;
        case 3:
            scripts.start(body_ref, "casper", kObj);
            break;
        case 4:
            scripts.start(body_ref, "bighead", kObj);
            if (body != nullptr) links_->play_at(body, kBankWeapons, 0x1F);
            break;
        case 5:
            reset_for_new_game(slot);
            break;
        case 6:
            if (const TaggedObject* object = world_.tagged_object(subject)) {
                if (LevelInstance* level = world_.level(object->level)) level->flags[0xB4] = 1;
            }
            break;
        case 7:
            give_laser_upgrade(slot);
            break;
        case 8:
        case 9:
            if (links_->mirror_controls(slot) && body != nullptr) links_->remark_situation(slot, 0x4C, body->rot.y);
            break;
        default:
            break;
    }
}

}  // namespace blasto
