// The guns of a player: buttons, charging, reload, ammunition, locks of the heat seeker, the glow at the muzzle.

#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/vectors.h"
#include "game/weapons/weapons.h"

#include <algorithm>

namespace blasto {

using namespace weapons;

namespace {

constexpr s32 kSpecialPressed = 0x10;
constexpr s32 kSpecialHeld = 0x20;
constexpr s32 kSpecialReleased = 0x40;
constexpr s32 kSpecialIdle = 8;
constexpr s32 kPistolPressed = 1;
constexpr s32 kPistolHeld = 2;
constexpr s32 kPistolReleased = 4;

constexpr s32 kHumSound = 1;  // of charging

const WeaponDefinition& definition(s32 weapon) { return kWeapons[static_cast<std::size_t>(weapon)]; }

s16 minus(s32 value) { return static_cast<s16>(-value); }

// The special weapons without a use of their own in the endless cycle and in pickups: 5 is left out.
s16 next_weapon(s16 weapon) {
    if (weapon < 7) {
        ++weapon;
    } else {
        weapon = 2;
    }
    if (weapon == kWeaponXenomatic) ++weapon;
    return weapon;
}

}  // namespace

int PlayerWeapons::locked_count() const {
    return static_cast<int>(
        std::count_if(lock_targets.begin(), lock_targets.end(), [](EntityRef ref) { return !!ref; }));
}

int Weapons::lock_count(int slot) const { return player(slot).locked_count(); }

void Weapons::clear_locks(int slot) { player(slot).lock_targets = {}; }

bool Weapons::is_locked(int slot, EntityRef target) const {
    const auto& locks = player(slot).lock_targets;
    return std::find(locks.begin(), locks.end(), target) != locks.end();
}

void Weapons::clear_triggers(int slot) {
    PlayerWeapons& w = player(slot);
    w.banner_frame = 0;
    w.double_tap_frame = 0;
    w.special_press_frame = 0;
    w.special_queued = 0;
    w.pistol_queued = 0;
    w.recent_shot_frames = {};
    w.double_tap_active = 0;
    clear_locks(slot);
}

void Weapons::reset_for_menu(int slot) {
    clear_triggers(slot);
    PlayerWeapons& w = player(slot);
    w.special_weapon = 0;
    w.pistol_level = 0;
    w.endless = 0;
    w.pistol_charge = -8;
    w.special_charge = -8;
    w.ammo = 0;
}

void Weapons::reset_for_new_game(int slot) {
    clear_triggers(slot);
    PlayerWeapons& w = player(slot);
    const PlayerState& state = world_.player(slot);
    w.endless = 0;
    world_.scripts().start(state.actor, "pwrdown", kObj);
    world_.scripts().start(state.actor, "addgun", kObj);
    if (state.invulnerable != 0) {
        w.pending_health = w.max_health();
    } else if (Actor* body = world_.actor(state.actor)) {
        body->health = w.max_health();
    }
    if ((links_->cheat_flags() & kCheatLaser) != 0) give_laser_upgrade(slot);
    w.special_weapon = 0;
    w.pistol_level = 0;
    w.big_health = 0;
    w.pistol_charge = minus(definition(kWeaponPistol).reload);
}

void Weapons::remove_special_weapon(int slot, s32 weapon) {
    PlayerWeapons& w = player(slot);
    if (weapon != 0 && weapon != w.special_weapon) return;
    world_.scripts().start(world_.player(slot).actor, "addgun", kObj);
    w.special_weapon = 0;
    w.ammo = 0;
}

void Weapons::drop_special_weapon(int slot) {
    clear_triggers(slot);
    PlayerWeapons& w = player(slot);
    const EntityRef body_ref = world_.player(slot).actor;
    world_.scripts().start(body_ref, "addgun", kObj);
    world_.scripts().start(body_ref, "pwrdown", kObj);
    if ((links_->cheat_flags() & kCheatLaser) != 0) {
        give_laser_upgrade(slot);
    } else if (w.special_weapon != 0) {
        spawn_powerup(slot, w.special_weapon, w.ammo, w.endless != 0 ? 7 : 6);
    }
    w.special_weapon = 0;
    w.endless = 0;
    clear_locks(slot);
    w.ammo = 0;
    if (Actor* body = world_.actor(body_ref)) {
        body->shadow = 0;
        links_->renew_shadow(*body);
        body->floor_found = 0;
    }
}

void Weapons::interrupt(int slot) {
    PlayerWeapons& w = player(slot);
    w.pistol_charge = -3;
    if (w.special_charge >= -2) w.special_charge = -3;
    w.pistol_queued = 0;
    w.special_queued = 0;
    w.update_frame = 0;
    w.double_tap_active = 0;
    w.special_press_frame = 0;
    w.double_tap_frame = 0;
    stop_charge_effects(slot);
    clear_locks(slot);
}

void Weapons::stop_charge_effects(int slot) {
    Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr) return;
    if (Actor* gun = world_.actor(body->gun)) {
        links_->billboards_destroy(gun->billboards);
        gun->billboards = 0;
    }
    links_->stop_sound(kBankWeapons, kHumSound);
}

s32 Weapons::read_triggers(int slot) {
    PlayerWeapons& w = player(slot);
    const u32 held = links_->held_buttons(slot);
    const u32 before = links_->previous_buttons(slot);
    if (w.special_weapon != 0 && (w.trigger_state & (kPistolPressed | kPistolHeld)) == 0) {
        s32 state = kSpecialReleased;
        if ((held & kButtonCircle) != 0) {
            state = kSpecialHeld;
        } else if ((before & kButtonCircle) == 0) {
            state = kSpecialIdle;
        }
        if (state != kSpecialIdle) {
            if (state == kSpecialHeld && (w.trigger_state & (kSpecialPressed | kSpecialHeld)) == 0) {
                state = kSpecialPressed;
            }
            w.trigger_state = state;
            return state;
        }
    } else if ((before & kButtonCircle) == 0 && (held & kButtonCircle) != 0) {
        links_->play(kBankEffects, 0, (links_->get_volume(kBankEffects, 0) * 41600) >> 16);  // no weapon
    }
    const bool now = (held & kButtonSquare) != 0;
    const bool then = (before & kButtonSquare) != 0;
    w.trigger_state = now ? (then ? kPistolHeld : kPistolPressed) : (then ? kPistolReleased : 0);
    return w.trigger_state;
}

// The hum starts low and climbs while it fades out over the time of the charge.
void Weapons::start_charge_sound(const WeaponDefinition& weapon) {
    const s16 volume = static_cast<s16>(links_->get_volume(kBankWeapons, kHumSound));
    links_->set_pitch(kBankWeapons, kHumSound, 0x2D, 0);
    links_->play(kBankWeapons, kHumSound, static_cast<s16>((volume * 0x4B) >> 8));
    links_->set_pitch(kBankWeapons, kHumSound, 0x3C, weapon.max_charge);
    links_->fade_sound(kBankWeapons, kHumSound, volume, weapon.max_charge);
}

s32 Weapons::fire_control(int slot) {
    PlayerWeapons& w = player(slot);
    const s32 trigger = read_triggers(slot);
    const s32 now = frame();
    w.update_frame = now;
    const bool has_bomb =
        (w.special_weapon == kWeaponFlame && w.ammo >= 20) || (w.special_weapon == kWeaponFreezer && w.ammo >= 10);
    const s32 bomb = w.special_weapon == kWeaponFlame ? kShotFlameBomb : kShotIceBomb;
    const auto is_bomb_charging = [&w]() {
        return w.double_tap_active == 1 && (w.special_weapon == kWeaponFlame || w.special_weapon == kWeaponFreezer);
    };
    switch (trigger) {
        case kSpecialPressed:
            if (has_bomb) {
                if (now - w.double_tap_frame >= 31 && now - w.special_press_frame < 7) {
                    w.special_press_frame = 0;
                    w.double_tap_active = 1;
                    w.special_charge = 0;
                    w.double_tap_frame = now;
                } else {
                    w.special_press_frame = now;
                    if (w.special_weapon == kWeaponFlame) w.flame_stream = static_cast<s16>(allocate_flame_stream());
                }
            }
            [[fallthrough]];
        case kSpecialHeld: {
            w.special_queued = 0;
            if (w.special_weapon == kWeaponHeatSeeker && w.special_charge >= 0) acquire_lock(slot);
            const WeaponDefinition& weapon = definition(is_bomb_charging() ? bomb : w.special_weapon);
            if ((weapon.flags & kWeaponChargeSound) != 0 && w.special_charge == 1) start_charge_sound(weapon);
            if (w.special_charge >= weapon.max_charge) {
                if ((weapon.flags & kWeaponAutomatic) != 0) return fire(slot, w.special_weapon);
            } else {
                ++w.special_charge;
            }
            return 0;
        }
        case kSpecialReleased:
            stop_charge_effects(slot);
            if (is_bomb_charging()) {
                w.double_tap_active = 0;
                return fire(slot, bomb);
            }
            if (w.special_charge < 0) {
                if ((definition(w.special_weapon).flags & kWeaponKeepsTrigger) != 0) w.special_queued = 1;
                clear_locks(slot);
                return 0;
            }
            return fire(slot, w.special_weapon);
        case 0:
            if (w.special_weapon != 0 && w.special_charge < 0) {
                if (++w.special_charge == 0 && w.special_queued != 0) {
                    w.special_queued = 0;
                    return fire(slot, w.special_weapon);
                }
            }
            if (w.pistol_charge > 0) return 0;
            if (w.pistol_charge < 0 && ++w.pistol_charge != 0) return 0;
            if (w.pistol_queued != 0) {
                w.pistol_queued = 0;
                return fire(slot, kWeaponPistol);
            }
            return 0;
        case kPistolPressed:
            if (w.pistol_charge < 0) {
                ++w.pistol_charge;
                if ((definition(kWeaponPistol).flags & kWeaponKeepsTrigger) != 0) w.pistol_queued = 1;
                return 0;
            }
            return fire(slot, kWeaponPistol);
        case kPistolHeld: {
            if (w.pistol_queued != 0 && w.pistol_charge >= 0) {
                w.pistol_queued = 0;
                return fire(slot, kWeaponPistol);
            }
            const WeaponDefinition& pistol = definition(kWeaponPistol);
            if ((pistol.flags & kWeaponChargeSound) != 0 && w.pistol_charge == 1) start_charge_sound(pistol);
            if (w.pistol_charge >= pistol.max_charge) {
                if ((pistol.flags & kWeaponAutomatic) != 0) return fire(slot, kWeaponPistol);
            } else {
                ++w.pistol_charge;
            }
            return 0;
        }
        case kPistolReleased:
            if (w.pistol_charge >= 15) return fire(slot, kWeaponPistol);
            if (w.pistol_charge > 0) {
                w.pistol_charge = minus(definition(kWeaponPistol).reload);
                stop_charge_effects(slot);
            }
            return 0;
        default:
            return 0;
    }
}

s32 Weapons::fire(int slot, s32 weapon) {
    PlayerWeapons& w = player(slot);
    const bool special = weapon != kWeaponPistol;
    const WeaponDefinition& def = definition(weapon);
    s32 charge = special ? w.special_charge : w.pistol_charge;
    const s32 cheats = links_->cheat_flags();
    stop_charge_effects(slot);
    if (special) {
        w.special_charge = minus(def.reload);
    } else {
        if (w.pistol_charge < 0) return 0;
        const std::size_t index = static_cast<std::size_t>(w.recent_shot_index);
        const std::size_t oldest = index + 1 < w.recent_shot_frames.size() ? index + 1 : 0;
        const s32 now = frame();
        if (now - w.recent_shot_frames[oldest] < 15) return 0;
        if ((cheats & kCheatFullCharge) != 0) charge = 15;
        w.recent_shot_frames[index] = now;
        w.recent_shot_index = static_cast<s32>(oldest);
        w.pistol_charge = minus(def.reload);
    }
    s32 code = static_cast<s32>(static_cast<u32>(w.flame_stream) << 24) |
               ((cheats & kCheatTopShots) != 0 ? 0x20000 : (w.pistol_level & 0xFF) << 16);
    if (def.charge_step != 0) code |= ((charge / def.charge_step) & 0xFF) << 8;
    code |= weapon & 0xFF;
    if (!special) return code;

    if (weapon == kShotFlameBomb) {
        w.ammo = static_cast<s16>(w.ammo - 20);
    } else if (weapon == kShotIceBomb) {
        w.ammo = static_cast<s16>(w.ammo - 10);
    } else {
        --w.ammo;
    }
    if (w.special_weapon == kWeaponHeatSeeker) {
        const int more = w.locked_count() - 1;
        if (more > 0) w.ammo = static_cast<s16>(w.ammo - more);
    }
    w.ammo_display_timer = 85;
    if (w.ammo <= 0) {
        const EntityRef body = world_.player(slot).actor;
        if ((cheats & kCheatLaser) != 0 || (w.endless != 0 && w.special_weapon != kWeaponNuke)) {
            w.special_weapon = next_weapon(w.special_weapon);
            spawn_powerup(slot, w.special_weapon, 0, 1);
            w.endless = 0;
            w.special_weapon = 0;
            world_.scripts().start(body, "addgun", kObj);
        } else {
            w.endless = 0;
            if (w.special_weapon != 0) world_.scripts().start(body, "addgun", kObj);
            w.special_weapon = 0;
            w.pistol_charge = -2;
        }
    }
    return code;
}

void Weapons::shoot(int slot, s32 code) {
    Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr) return;
    const s32 saved[] = {body->anim_frame, body->anim_next_frame, body->upper_anim_frame, body->upper_anim_next_frame};
    constexpr s32 kFiringFrame = 0x4800;
    if (!body->mount && world_.player(slot).movement_mode != static_cast<s32>(MovementMode::UnderWater)) {
        body->anim_next_frame = kFiringFrame;
        body->anim_frame = kFiringFrame;
    }
    body->upper_anim_next_frame = kFiringFrame;
    body->upper_anim_frame = kFiringFrame;
    spawn_shot(*body, code);
    body->anim_frame = saved[0];
    body->anim_next_frame = saved[1];
    body->upper_anim_frame = saved[2];
    body->upper_anim_next_frame = saved[3];
}

void Weapons::acquire_lock(int slot) {
    PlayerWeapons& w = player(slot);
    if (w.lock_frame != frame() - 1) w.lock_timer = 5;
    w.lock_frame = frame();
    if (w.lock_timer++ < 5) return;
    w.lock_timer = 0;
    Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr) return;
    // A diver lies in the water: his front is below his feet.
    const bool lies = world_.player(slot).movement_mode == static_cast<s32>(MovementMode::UnderWater) &&
                      body->anim_id != 9 && body->anim_id != 0 && body->anim_id != 13 && body->anim_id != 14;
    const Vec3s ahead = lies ? Vec3s{0, -500, 0} : Vec3s{0, 0, 500};
    Vec3i direction = links_->transform_point(*body, ahead, false, 0);
    if (const auto way = links_->view_direction(slot, body->pos, 500)) direction = *way;
    Actor* target = find_nearest_target(body->pos, direction, 500, kShootable, Search::ConeNotLocked, slot);
    if (target == nullptr || is_locked(slot, target->self)) return;
    links_->play(kBankEffects, 2, links_->get_volume(kBankEffects, 0));
    for (s32 i = w.ammo >= 3 ? 2 : w.ammo - 1; i > 0; --i) {
        w.lock_targets[static_cast<std::size_t>(i)] = w.lock_targets[static_cast<std::size_t>(i - 1)];
    }
    w.lock_targets[0] = target->self;
}

void Weapons::draw_locks(int slot) {
    for (EntityRef& ref : player(slot).lock_targets) {
        if (!ref) continue;
        const Actor* target = world_.actor(ref);
        if (target == nullptr || target->being_removed != 0) {
            ref = {};
        } else if (target->on_screen != 0) {
            gun_markers_.push_back({ref, slot});
        }
    }
}

void Weapons::draw_marker(EntityRef target, int slot) { pictures_.markers.push_back({target, slot}); }

void Weapons::update_pistol_glow(int slot, s32 billboards) {
    const PlayerWeapons& w = player(slot);
    const s32 charge = w.pistol_charge;
    const s32 s = charge > 0 ? charge : 1;
    const s32 core = billboards & 0xFF;
    const s32 ring = (billboards >> 8) & 0xFF;
    const s32 halo = (billboards >> 16) & 0xFF;
    links_->billboard_size(core, charge + 8);
    links_->billboard_size(ring, charge + 10);
    links_->billboard_size(halo, charge > 0 ? charge * 2 + 34 : 20);

    // Runs through the colours of the levels while the charge grows.
    const auto part = [](s32 value, s32 factor) { return (value * factor) >> 12; };
    if (w.pistol_level == 2) {
        links_->billboard_color(core, part(s, 40950), part(s, 13650) + 100, part(s, 13650) + 100);
        links_->billboard_color(ring, part(s, 13650) + 50, part(s, 13650) + 50, 250 - part(s, 40950));
        links_->billboard_color(halo, part(s, 27300), part(s, 27300), ((s * 1365) >> 10) + 80);
    } else if (w.pistol_level != 0) {
        links_->billboard_color(core, part(15 - s, 27300), 150 - part(s, 13650), part(s, 27300));
        links_->billboard_color(ring, 50, 250 - part(s, 54600), part(s, 27300) + 150);
        links_->billboard_color(halo, part(15 - s, 21840), part(15 - s, 21840), part(s, 21840));
    } else {
        links_->billboard_color(core, 150 - part(s, 13650), part(s, 40950), 0);
        links_->billboard_color(ring, 250 - part(s, 54600), part(s, 54600) + 50, part(s, 27300) + 50);
        links_->billboard_color(halo, 80, part(s, 21840), 0);
    }
    if (charge == 1 || (charge > 0 && (frame() & 3) == 0)) {
        s32 r = 0, g = 0, b = 0;
        if (links_->billboard_get_color(halo, r, g, b)) light(world_.player(slot).actor, r, g, b);
    }
}

void Weapons::update_special_glow(Actor& body, Actor& gun, s32 type, Rgb color, const Vec3i& pos, s32 size) {
    if (gun.billboards == 0) {
        gun.billboards = links_->billboard(type, pos, &gun);
        links_->billboard_size(gun.billboards, 3);
        links_->billboard_color(gun.billboards, color.r, color.g, color.b);
        links_->billboard_depth_bias(gun.billboards, 0);
        return;
    }
    if ((frame() & 7) == 0) flash(body.self, color.r, color.g, color.b);
    links_->billboard_size(gun.billboards, size + 3);
}

void Weapons::update_gun(int slot) {
    PlayerWeapons& w = player(slot);
    Actor* body = world_.actor(world_.player(slot).actor);
    Actor* gun = body != nullptr ? world_.actor(body->gun) : nullptr;
    if (gun == nullptr) return;
    if (w.update_frame != frame()) {  // the fire control did not run: hanging, use, locked controls ...
        if (w.update_frame == frame() - 1) {
            w.pistol_charge = -2;
            if (w.special_charge >= 0) w.special_charge = -1;
            stop_charge_effects(slot);
            clear_locks(slot);
        } else {
            if (w.pistol_charge < 0) ++w.pistol_charge;
            if (w.special_charge < 0) ++w.special_charge;
        }
    }
    if (w.special_weapon == kWeaponHeatSeeker) draw_locks(slot);

    const auto byte = [&gun](int index) { return (gun->billboards >> (8 * index)) & 0xFF; };
    if (w.special_weapon == 0 || w.pistol_charge > 0) {
        if (byte(3) != 0) stop_charge_effects(slot);
        bool is_new = false;
        if (byte(0) == 0) {
            const Vec3i muzzle{-10, 170, 25};
            s32 added = 0;
            if (byte(2) == 0) added = (links_->billboard(4, muzzle, gun) & 0xFF) << 16;
            if (byte(1) == 0) added |= (links_->billboard(6, muzzle, gun) & 0xFF) << 8;
            added |= links_->billboard(7, muzzle, gun) & 0xFF;
            gun->billboards |= added;
            links_->billboard_size(byte(0), 8);
            links_->billboard_size(byte(1), 10);
            for (int i = 0; i < 3; ++i) links_->billboard_depth_bias(byte(i), 0);
            is_new = true;
            if (byte(0) == 0) return;
        }
        if (w.pistol_charge != 0 || is_new) update_pistol_glow(slot, gun->billboards);
        return;
    }

    const s32 charge = w.special_charge;
    switch (w.special_weapon) {
        case kWeaponFlame:
        case kWeaponFreezer:
            if (w.double_tap_active != 0 && charge > 0) {
                const Rgb color = w.special_weapon == kWeaponFreezer ? Rgb{0, 0, 150} : Rgb{100, 100, 100};
                update_special_glow(*body, *gun, 6, color, {-20, 250, 0}, charge >> 2);
            }
            break;
        case kWeaponXenomatic:
            if (charge > 0) update_special_glow(*body, *gun, 4, {145, 0, 100}, {-20, 150, 0}, charge);
            break;
        case kWeaponNuke:
            if (charge < 0) {  // the next warhead grows in the gun
                const WeaponDefinition& nuke = definition(kWeaponNuke);
                if (Actor* warhead = world_.actor(gun->first_child)) {
                    const s16 scale = static_cast<s16>((static_cast<s16>(nuke.reload + charge) << 12) / 30);
                    warhead->scale = {scale, scale, scale};
                    warhead->pos.z = nuke.muzzle_offset + charge * 3;
                }
            } else if (charge != 0) {
                update_special_glow(*body, *gun, 4, {145, 120, 0}, {-20, 150, 0}, charge);
            }
            break;
        case kWeaponRapid:
            if (byte(3) == 0) {
                const Vec3i muzzle{0, definition(kWeaponRapid).muzzle_offset, 0};
                const s32 flash_board = links_->billboard(14, muzzle, gun);
                gun->billboards |= static_cast<s32>(static_cast<u32>(flash_board) << 24);
                links_->billboard_depth_bias(flash_board, 0);
                links_->billboard_size(flash_board, 50);
                if ((links_->held_buttons(slot) & kButtonCircle) == 0) links_->billboard_hidden(flash_board, true);
            }
            if (charge == -2) {
                if ((links_->held_buttons(slot) & kButtonCircle) != 0) links_->billboard_hidden(byte(3), false);
                const s32 level = w.pistol_level;
                links_->billboard_color(byte(3),
                                        level == 2   ? 108
                                        : level != 0 ? 157
                                                     : 183,
                                        level == 2   ? 158
                                        : level != 0 ? 183
                                                     : 108,
                                        level == 2 ? 158 : 108);
                return;
            }
            links_->billboard_hidden(byte(3), true);
            break;
        default:
            break;
    }
}

void Weapons::drop_egg(int slot) {
    Actor* body = world_.actor(world_.player(slot).actor);
    if (body == nullptr || world_.game().chicken_count > 0) return;
    // As in the original the empty actor stays when the chicken is not loaded.
    Actor& egg = links_->create_actor("KFCEGG");
    if (!links_->model_is_loaded("CHICKEN")) return;
    world_.scripts().start(egg.self, "EGG", kObj);
    egg.script_int_c = 0;
    egg.shooter = body->self;
    ++world_.game().chicken_count;
    egg.pos = links_->transform_point(*body, {0, -300, -300}, true, 0);
}

}  // namespace blasto
