// Shots: how they start, look and end.

#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/vectors.h"
#include "game/weapons/weapons.h"

namespace blasto {

using namespace weapons;

namespace {

const WeaponDefinition& definition(s32 weapon) { return kWeapons[static_cast<std::size_t>(weapon)]; }

const Rgb& pistol_color(s32 charge, s32 level) {
    return kPistolColors[static_cast<std::size_t>(charge + level) % kPistolColors.size()];
}

s16 low(s32 value) { return static_cast<s16>(value); }

// The colour in the upper three bytes of the code of an enemy's shot.
struct ShotColor {
    s32 r, g, b;
    explicit ShotColor(s32 code) : r(shot_flame_stream(code)), g(shot_level(code)), b(shot_charge(code)) {}
};

constexpr s32 with_color(s32 code, u32 color) {
    return (code & ~0xFF) != 0 ? code : static_cast<s32>(static_cast<u32>(code) | color);
}

}  // namespace

void Weapons::light(EntityRef who, s32 r, s32 g, s32 b) { world_.scripts().start(who, "light", kObj, {r, g, b}); }

void Weapons::flash(EntityRef who, s32 r, s32 g, s32 b) { world_.scripts().start(who, "flash", kObj, {r, g, b}); }

s32 Weapons::pistol_billboard(s32 type, const Vec3i& pos, s32 darken, s32 size, s32 charge, s32 level) {
    const Rgb& color = pistol_color(charge, level);
    const s32 billboard = links_->billboard(type, pos);
    if (billboard != 0) {
        links_->billboard_color(billboard, color.r >> darken, color.g >> darken, color.b >> darken);
        links_->billboard_size(billboard, size);
    }
    return billboard;
}

void Weapons::boost(Actor& shot, s32 factor, s32 billboard, s32 size) {
    if (billboard != 0) {
        shot.billboards = links_->billboard(billboard, shot.pos);
        if (size != 0) links_->billboard_size(shot.billboards, size);
    }
    shot.vel.x = wrap_add(shot.vel.x, fixed_mul(shot.vel.x, factor));
    shot.vel.y = wrap_add(shot.vel.y, fixed_mul(shot.vel.y, factor));
    shot.vel.z = wrap_add(shot.vel.z, fixed_mul(shot.vel.z, factor));
}

void Weapons::play_under_water(const Actor& shot, int slot) {
    const Actor* body = world_.actor(world_.player(slot).actor);
    if (body != nullptr && body->water_y < shot.pos.y) links_->play_at(&shot, kBankWeapons, 0x38);
}

s32 Weapons::allocate_flame_stream() {
    for (std::size_t i = 0; i < shared_.flame_ages.size(); ++i) {
        if (shared_.flame_ages[i] == 0) {
            shared_.flame_ages[i] = 3;
            return static_cast<s32>(i);
        }
    }
    return 0;
}

bool Weapons::reserve_heavy_effect(s32 frames) {
    if (shared_.heavy_effect_a == 0) {
        shared_.heavy_effect_a = low(frames);
        return true;
    }
    if (shared_.heavy_effect_b == 0) {
        shared_.heavy_effect_b = low(frames);
        return true;
    }
    return false;
}

// --- Start -----------------------------------------------------------------------------------------------------------

Vec3i Weapons::scatter(Actor& shooter, const Vec3i& velocity) {
    s32 range = links_->aim_spread(shooter);
    if (range == 0) range = 100;
    const auto error = [this, range](s32 angle) {
        const s32 width = (range * angle) >> 12;
        const s32 value = world_.random().next();
        return low((width != 0 ? value % width : 0) - ((range * angle) >> 13));
    };
    constexpr s32 kNear = 0x1180;
    Vec3s turn{};
    if (shooter.on_screen != 0) {
        shooter.flags &= ~kFlagMissCount;
        turn.x = error(kNear);
        turn.y = error(kNear);
    } else {
        // The first three shots of an enemy the player does not see go far wide.
        const s32 count = (shooter.flags & kFlagMissCount) / 4;
        if (count < 3) shooter.flags = (shooter.flags & ~kFlagMissCount) | ((count + 1) * 4);
        turn.x = error(kNear);
        turn.y = error(count < 3 ? 0x5DC0 : 0x3480);
    }
    return transform(rot_matrix(turn), {low(velocity.x), low(velocity.y), low(velocity.z)});
}

void Weapons::check_muzzle(Actor& shot, Actor& shooter, int slot) {
    Vec3i from;
    Vec3i direction;
    if (world_.player_slot_of(shooter.self) >= 0) {
        from = {shooter.pos.x, shot.pos.y, shooter.pos.z};
        direction = vector_difference(shot.pos, from);
    } else {
        from = {wrap_sub(shot.pos.x, shot.vel.x >> 3), wrap_sub(shot.pos.y, shot.vel.y >> 3),
                wrap_sub(shot.pos.z, shot.vel.z >> 3)};
        const Actor* target = world_.actor(world_.player(slot).actor);
        if (target == nullptr) return;
        direction = vector_difference(target->pos, shot.pos);
        if (target->bottom_offset == 0) direction.y -= three_quarters(target->height);
    }
    if (links_->level_blocks(shot, from, direction) || links_->actors_block(shot, from, direction)) {
        shot.script_int_a = 1;
    }
}

Actor* Weapons::spawn_shot(s32 code, const Vec3s& velocity) {
    const s32 number = shot_weapon(code);
    if (number < 1 || number >= kWeaponCount) return nullptr;
    const WeaponDefinition& weapon = definition(number);
    Actor& shot = links_->create_actor(weapon.model);
    shot.flags |= kFlagShot;
    shot.vel = {velocity.x, velocity.y, velocity.z};
    return finish_shot(shot, nullptr, code, world_.nearest_player(shot.pos));
}

Actor* Weapons::spawn_shot(Actor& shooter, s32 code, s32 bone, const Vec3s* offset) {
    const s32 number = shot_weapon(code);
    if (number < 1 || number >= kWeaponCount) return nullptr;
    const WeaponDefinition& weapon = definition(number);
    const bool of_enemy = (weapon.flags & kWeaponOfEnemy) != 0;
    const int own_slot = world_.player_slot_of(shooter.self);

    Actor& shot = links_->create_actor(weapon.model);
    shot.flags |= kFlagShot;
    shot.shooter = shooter.self;

    const Matrix hand = links_->bone_matrix(shooter, of_enemy ? bone : shooter.gun_bone);
    shot.pos = transform(hand, offset != nullptr ? *offset : Vec3s{0, weapon.muzzle_offset, 0});
    const bool along_z = (weapon.flags & kWeaponForwardIsZ) != 0;
    const Vec3s forward{0, along_z ? s16{0} : weapon.speed, along_z ? weapon.speed : s16{0}};
    shot.vel = vector_difference(transform(hand, forward), hand.t);
    // An enemy means the player that is nearest to him.
    const int slot = own_slot >= 0 ? own_slot : world_.nearest_player(shooter.pos);

    if (own_slot >= 0) {
        if (const auto way = links_->view_direction(own_slot, shot.pos, weapon.speed)) shot.vel = *way;
    }
    // L1 held: the player aims himself.
    if ((weapon.flags & kWeaponAimsAtTarget) != 0 &&
        (own_slot < 0 || ((links_->held_buttons(own_slot) & kButtonL1) == 0 && !links_->aims_exactly(own_slot)))) {
        const s32 widen = number == kWeaponPistol && shot_charge(code) != 0 ? 15000 : 0;
        const Actor* target = find_aim_target(shot.pos, shot.vel, code, widen);
        shot.object_a = target != nullptr ? target->self : EntityRef{};
    } else if ((weapon.flags & kWeaponFindsTarget) != 0) {
        const Actor* target = find_nearest_target(shot.pos, shot.vel, weapon.speed, of_enemy ? kKindPlayer : kShootable,
                                                  Search::Cone, slot);
        shot.object_a = target != nullptr ? target->self : EntityRef{};
    }
    if (of_enemy) {
        const Actor* target = world_.actor(world_.player(slot).actor);
        if ((shooter.flags & kFlagMisfires) != 0 || (target != nullptr && (target->flags & kFlagJamsEnemyGuns) != 0)) {
            world_.scripts().start(shot.self, "misfire", kObj, {0});
            return &shot;
        }
        shot.vel = scatter(shooter, shot.vel);
    }
    if (!weapon.model.empty() || (weapon.flags & kWeaponTurnsModel) != 0) {
        s16 pitch = 0, yaw = 0;
        direction_to_angles(shot.vel, pitch, yaw);
        shot.rot = {shot.vel.y > 0 ? low(-pitch) : pitch, yaw, 0};
    }
    return finish_shot(shot, &shooter, code, slot);
}

Actor* Weapons::finish_shot(Actor& shot, Actor* shooter, s32 code, int slot) {
    const s32 number = shot_weapon(code);
    const WeaponDefinition& weapon = definition(number);
    const bool of_enemy = (weapon.flags & kWeaponOfEnemy) != 0;
    shot.width = shot.height = shot.depth = 80;
    shot.collision_kind = of_enemy ? kKindEnemyShot : kKindPlayerShot;
    shot.health = 0;
    s32 damage = of_enemy && shooter != nullptr ? links_->shot_damage(*shooter) : 0;
    if (damage == 0) damage = weapon.damage;
    shot.damage = low(damage);
    if (shooter != nullptr) check_muzzle(shot, *shooter, slot);

    bool under_water = false;
    if ((weapon.flags & kWeaponDryOnly) != 0) {
        const Actor* body = world_.actor(world_.player(slot).actor);
        under_water = body != nullptr && body->water_y < shot.pos.y;
    }
    if (under_water) {
        player(slot).pistol_charge = -3;
        player(slot).special_charge = -3;
    }
    shot.shot_code = light_shot(shot, shooter, slot, weapon, code, under_water);
    shot.script_int_d = weapon.speed;
    if (under_water) {
        world_.scripts().start(shot.self, "misfire", kObj, {1});
    } else {
        world_.scripts().start(shot.self, weapon.script, kObj);
        if (shared_.shots_muted == 0 && !links_->player_is_leaving(slot) && shooter != nullptr &&
            (!of_enemy || shot.script_int_a == 0)) {
            play_launch_sound(shot, *shooter, slot, weapon);
        }
    }
    shot.new_flags = 0;
    return &shot;
}

void Weapons::play_launch_sound(Actor& shot, Actor& shooter, int slot, const WeaponDefinition& weapon) {
    s32 bank = static_cast<s32>(id4(weapon.sound_bank));
    s32 sound = -1;
    const bool silent = (weapon.launch_sound & kSilent) != 0;
    if ((weapon.launch_sound & kCharacterSound) != 0) {
        if (shooter.character_id >= 0) sound = links_->launch_sound(shooter);
        if (sound != -1 || silent) {
            bank = links_->enemy_bank();
        } else {
            sound = weapon.launch_sound & 0xFF;
        }
    } else if (!silent) {
        sound = weapon.launch_sound & 0xFF;
    }
    if (sound == -1) return;
    play_under_water(shot, slot);
    if ((weapon.flags & kWeaponLoopSound) != 0) {
        links_->loop_on_actor(shooter, bank, sound, 0x29A, weapon.reload + 5);
    } else {
        links_->play_at(world_.player_slot_of(shooter.self) >= 0 ? nullptr : &shooter, bank, sound);
    }
}

// Glow, smoke and light of the start, life time and damage. Returns the code with the default colour filled in.
s32 Weapons::light_shot(Actor& shot, Actor* shooter, int slot, const WeaponDefinition& weapon, s32 code,
                        bool under_water) {
    const s32 number = shot_weapon(code);
    const s32 charge = shot_charge(code);
    const s32 level = shot_level(code);
    const Vec3i& pos = shot.pos;
    PlayerWeapons& w = player(slot);
    const EntityRef body_ref = world_.player(slot).actor;
    Actor* body = world_.actor(body_ref);
    const bool blocked = shot.script_int_a != 0;
    const auto byte = [&shot](int index) { return (shot.billboards >> (8 * index)) & 0xFF; };
    const auto light_shooter = [this, shooter](s32 r, s32 g, s32 b) {
        if (shooter != nullptr) light(shooter->self, r, g, b);
    };
    // The core with a halo round it.
    const auto core_and_halo = [this, &shot, &pos](s32 halo_type, s32 core_type, s32 halo_size, s32 core_size) {
        const s32 halo = links_->billboard(halo_type, pos);
        const s32 core = links_->billboard(core_type, pos);
        // Kept in 16 bits by the original: from billboard 128 on the upper two numbers become 255.
        shot.billboards = static_cast<s16>(halo << 8 | core);
        links_->billboard_size((shot.billboards >> 8) & 0xFF, halo_size);
        links_->billboard_size(shot.billboards & 0xFF, core_size);
    };

    switch (number) {
        case kWeaponRapid:
        case kWeaponPistol: {
            if (number == kWeaponRapid) {
                if ((shared_.shot_counter++ & 7) == 0) {
                    links_->emitter(1, pos, 16);
                    links_->emitter(9, pos, 8);
                }
                const Rgb& color = pistol_color(charge, level);
                light(body_ref, color.r, color.g, color.b);
            } else {
                s32 r = 0, g = 0, b = 0;
                links_->billboard_get_color(pistol_billboard(5, pos, 0, 30, charge, level), r, g, b);
                light(body_ref, r, g, b);
                if (charge != 0 || level != 0) shot.script_short_d = 1;  // with a tail
            }
            shot.script_int_b = number == kWeaponRapid ? 15 : 20;
            shot.damage = low(shot.damage + weapon.damage * (charge + level));
            const s32 sound = level + 0x1C;
            links_->set_pitch(kBankWeapons, sound, low(links_->get_pitch(kBankWeapons, sound) - charge * 3), 0);
            links_->play(kBankWeapons, sound,
                         (low(links_->get_volume(kBankWeapons, sound)) * (charge * 10 + 90) * 0x280) >> 16);
            play_under_water(shot, slot);
            links_->remark_shooting(slot);
            break;
        }
        case kWeaponNuke:
            if (under_water) {
                shot.hidden = 1;
                links_->emitter_color(links_->emitter(8, pos, 12), 170, 170, 170);
            } else {
                boost(shot, charge * 0x62, 4, 15);
                links_->billboard_color(shot.billboards, 140, 100, 0);
                shot.vel.y -= 200;
                light(body_ref, 140, 100, 0);
            }
            break;
        case kWeaponXenomatic:
            if (!under_water) boost(shot, charge * 0x222, 0, 0);
            break;
        case kShotFlameBomb:
            if (!under_water) {
                boost(shot, charge * 0x52, 2, 18);
                shot.vel.y -= 250;
                light(body_ref, 180, 180, 0);
            }
            break;
        case kShotIceBomb:
            if (!under_water) {
                boost(shot, charge * 0x52, 7, 18);
                links_->billboard_color(shot.billboards, 150, 150, 250);
                shot.vel.y -= 250;
                light(body_ref, 0, 0, 180);
            }
            break;
        case kShotEgg:
            shot.script_int_c = 1;
            break;
        case kShotFireGrenade:
        case kShotIceGrenade:
            boost(shot, (world_.random().next() & 3) | 0x148, number == kShotFireGrenade ? 2 : 7, 18);
            if (number == kShotIceGrenade) links_->billboard_color(shot.billboards, 100, 100, 255);
            shot.vel.y = shot.vel.y - 70 - (world_.random().next() & 0x7F);
            break;
        case kShotJello:
            shot.vel.y -= 250;
            break;
        case kWeaponFlame:
            if (!under_water) {
                shot.billboards = links_->billboard(11, pos);
                links_->billboard_size(shot.billboards, 20);
                if (shared_.last_flame_frame >= frame() - 4 && ++shared_.shot_counter < 6) {
                    shot.script_short_c = 1;
                } else {
                    links_->emitter(14, pos, 2);
                    shared_.shot_counter = 0;
                }
                flash(body_ref, 150, 100, 0);
            }
            shared_.last_flame_frame = frame();
            break;
        case kWeaponFreezer:
        case kShotIce:
            links_->emitter(16, pos, 4);
            if (shooter != nullptr) flash(shooter->self, 50, 50, 230);
            break;
        case kWeaponMegaBlast:
            shot.billboards = links_->billboard(4, pos);
            links_->billboard_size(shot.billboards, 30);
            break;
        case kWeaponHeatSeeker:
            light(body_ref, 150, 80, 0);
            shot.object_a = w.lock_targets[0];
            shot.object_b = w.lock_targets[1];
            if (shot.object_b) shot.object_c = w.lock_targets[2];
            if (body != nullptr && (!shot.object_b || !shot.object_c)) body->flags |= kFlagSpeaks;
            clear_locks(slot);
            break;
        case kShotHeatSeekerPart:
            if (body != nullptr) body->flags |= kFlagSpeaks;
            break;
        case kShotHeatSeeker:
            if (shooter != nullptr && shooter->damage == 0x2A0) world_.scripts().raise_event(body_ref, kEventStrongHit);
            shot.object_a = body_ref;
            light_shooter(150, 80, 0);
            break;
        case kShotFireball:
        case kShotSmallFireball:
        case kShotFyrball:
        case kShotFyrballSilent: {
            const s32 shift = number == kShotSmallFireball ? 1 : 0;
            core_and_halo(2, 0x16, 10 >> shift, 20 >> shift);
            links_->billboard_depth_bias(byte(0), 0);
            code = with_color(code, 0x965A0000);
            break;
        }
        case kShotSpear: {
            shot.scale = {0x2000, 0x2000, 0x2000};
            const Actor* camera = world_.actor(world_.player(slot).camera);
            if (camera != nullptr && camera->pos.y >= camera->water_y) {
                world_.scripts().start(body_ref, "RANDBUB", kObj);
                links_->emitter(0, pos, 8);
            }
            shot.script_int_b = 60;
            break;
        }
        case kShotPhlegm: {
            code = with_color(code, 0x829600);
            shot.billboards = links_->billboard(7, pos);
            if (shot.billboards != 0) {
                links_->billboard_size(shot.billboards, 35);
                links_->billboard_color(shot.billboards, 0, 0, shot_charge(code));
            }
            shot.billboards |= links_->billboard(6, pos) << 8;
            if (byte(1) != 0) {
                links_->billboard_size(byte(1), 30);
                links_->billboard_color(byte(1), 100, shot_level(code), 0);
            }
            break;
        }
        case kShotPlasma:
            if (!blocked) {
                shot.script_int_b = 35;
                shot.script_int_c = links_->emitter(1, pos, 30);
                core_and_halo(11, 0x16, 10, 20);
                const ShotColor c(code);
                links_->billboard_color(byte(0), c.r, c.g, c.b);
                links_->billboard_color(byte(1), c.r >> 1, c.g >> 1, c.b >> 1);
                links_->emitter_color(shot.script_int_c, c.b + (c.b >> 1), c.g + (c.g >> 1), c.r + (c.r >> 1));
                links_->billboard_depth_bias(byte(0), 0);
            }
            break;
        case kShotSpark:
            if (!blocked) {
                shot.script_int_b = 50;
                links_->emitter(11, pos, 16);
                const ShotColor c(code);
                shot.billboards = links_->billboard(7, pos);
                if (shot.billboards != 0) {
                    links_->billboard_size(shot.billboards, 18);
                    links_->billboard_color(shot.billboards, c.r, c.g, c.b);
                }
                shot.billboards |= links_->billboard(6, pos) << 8;
                if (byte(1) != 0) {
                    links_->billboard_size(byte(1), 15);
                    links_->billboard_color(byte(1), c.b, c.g, c.r);
                }
                light_shooter(c.r, c.g, c.b);
            }
            break;
        case kShotSparkBolt:
        case kShotLaser:
            if (number == kShotSparkBolt) links_->emitter(11, pos, 16);
            if (!blocked) {
                shot.script_int_b = 20;
                shot.script_short_d = 1;
                const s32 muzzle_flash = links_->billboard(5, pos);
                links_->billboard_size(muzzle_flash, 15);
                code = with_color(code, 0xC86400);
                const ShotColor c(code);
                links_->billboard_color(muzzle_flash, c.r, c.g, c.b);
                light_shooter(c.r, c.g, c.b);
            }
            break;
        case kShotBolt:
        case kShotBoltShort:
            if (number == kShotBolt) {
                if (blocked) break;
                core_and_halo(0x1E, 0x1F, 35, 40);
                links_->billboard_color(byte(1), 100, 150, 150);
                links_->billboard_color(byte(0), 150, 100, 150);
                links_->billboard_depth_bias(byte(0), 0);
            }
            shot.script_int_b = number == kShotBolt ? 40 : 20;
            if (!blocked) {
                shot.script_short_d = 1;
                const s32 muzzle_flash = links_->billboard(5, pos);
                links_->billboard_size(muzzle_flash, 15);
                code = with_color(code, 0x965A0000);
                const ShotColor c(code);
                links_->billboard_color(muzzle_flash, c.r, c.g, c.b);
                light_shooter(c.r, c.g, c.b);
                if (shot.billboards == 0) {
                    core_and_halo(11, 0x16, 10, 20);
                    links_->billboard_color(byte(1), c.r >> 1, c.g >> 1, c.b >> 1);
                    links_->billboard_color(byte(0), c.r, c.g, c.b);
                    links_->billboard_depth_bias(byte(0), 0);
                }
            }
            break;
        case kShotFlame:
            shot.billboards = links_->billboard(11, pos);
            links_->billboard_size(shot.billboards, 20);
            if ((frame() & 3) != 0) shot.script_short_c = 1;
            break;
        default:
            break;
    }
    return code;
}

// --- Flight ----------------------------------------------------------------------------------------------------------

void Weapons::draw_bolt(Actor& shot) {
    BoltPicture bolt;
    bolt.shot = shot.self;
    bolt.pos = shot.pos;
    bolt.step = shot.beam_step;
    bolt.length = shot.script_short_b;
    const s32 number = shot_weapon(shot.shot_code);
    if (number == kWeaponPistol || number == kWeaponRapid) {
        bolt.color = pistol_color(shot_charge(shot.shot_code), shot_level(shot.shot_code));
    } else {
        const ShotColor c(shot.shot_code);
        bolt.color = {static_cast<u8>(c.r), static_cast<u8>(c.g), static_cast<u8>(c.b)};
    }
    if ((shot.script_short_d & 1) != 0) {
        if (shot.script_short_c > 10) shot.script_short_c = 10;
        bolt.tail = shot.script_short_c;
    }
    pictures_.bolts.push_back(bolt);
}

// Flames leave the gun every frame but fly far: a second one fills the gap to the flame fired before.
bool Weapons::fill_flame_gap(Actor& shot) {
    const std::size_t stream = static_cast<std::size_t>(shot_flame_stream(shot.shot_code)) % kFlameStreams;
    Vec3i& last = shared_.flame_pos[stream];
    u8& age = shared_.flame_ages[stream];
    constexpr u8 kHadFlame = 0x80;
    const bool first_of_frame = shared_.flame_frame != frame();
    if (first_of_frame) {
        for (u8& other : shared_.flame_ages) {
            if (other != 0) other = static_cast<u8>((other & 0x7F) - 1);
        }
        shared_.flame_frame = frame();
    }
    if (first_of_frame || (age & kHadFlame) == 0) {
        last = shot.pos;
        age = kHadFlame | 2;
        return false;
    }
    const s32 number = shot_weapon(shot.shot_code);
    if (number == kWeaponFlame || number == kShotFlame) {
        const auto byte = [&shot](int index) { return (shot.billboards >> (8 * index)) & 0xFF; };
        if (byte(1) == 0) shot.billboards |= links_->billboard(11, {}) << 8;
        links_->billboard_size(byte(1), links_->billboard_get_size(byte(0)) + 2);
        links_->billboard_pos(byte(1), {wrap_add(shot.pos.x, last.x) >> 1, wrap_add(shot.pos.y, last.y) >> 1,
                                        wrap_add(shot.pos.z, last.z) >> 1});
        s32 r = 0, g = 0, b = 0;
        links_->billboard_get_color(byte(0), r, g, b);
        links_->billboard_color(byte(1), r, g, b);
    }
    last = shot.pos;
    return true;
}

void Weapons::update_shot(Actor& shot) {
    const s32 number = shot_weapon(shot.shot_code);
    const Vec3i pos = shot.pos;
    const auto byte = [&shot](int index) { return (shot.billboards >> (8 * index)) & 0xFF; };
    const auto puff = [this, &pos](s32 type, s32 size, s32 r, s32 g, s32 b) {
        const s32 billboard = links_->billboard(type, pos);
        links_->billboard_size(billboard, size);
        links_->billboard_color(billboard, r, g, b);
    };
    const auto mark = [this, &shot](EntityRef target) {
        const Actor* actor = world_.actor(target);
        if (actor != nullptr && actor->on_screen != 0) draw_marker(target, slot_of_shot(shot));
    };
    switch (number) {
        case kWeaponPistol:
        case kWeaponRapid:
        case kShotLaser:
        case kShotSparkBolt:
            draw_bolt(shot);
            break;
        case 100:  // not a shot: the band of light of the energy drain
            links_->ribbon_to_player(shot);
            break;
        case kWeaponFreezer:
        case kShotIce:
            puff(5, 30, 30, 20, 120);
            links_->emitter(10, pos, 1);
            break;
        case kWeaponFlame:
        case kShotFlame:
            links_->billboard_pos(byte(0), pos);
            fill_flame_gap(shot);
            shot.script_short_d = low(shot.script_short_d + (number == kShotFlame ? 2 : 4));
            links_->billboard_size(byte(0), shot.script_short_d);
            links_->billboard_color(byte(0), 150, shot.script_short_a * 5, shot.script_short_a * 5);
            break;
        case kShotIceBomb:
            links_->billboard_pos(shot.billboards, pos);
            puff(5, 30, 0, 0, 120);
            links_->emitter(10, pos, 2);
            break;
        case kShotFlameBomb:
            links_->billboard_pos(shot.billboards, pos);
            puff(5, 30, 130, 120, 0);
            links_->emitter(10, pos, 2);
            break;
        case kShotFireGrenade:
        case kShotIceGrenade:
            links_->billboard_pos(shot.billboards, pos);
            if ((frame() & 1) != 0) {
                links_->emitter(10, pos, 2);
            } else if (number == kShotIceGrenade) {
                puff(5, 30, 50, 50, 200);
            } else {
                puff(5, 30, 130, 120, 0);
            }
            break;
        case kWeaponXenomatic: {
            const s32 time = frame() * 49;
            puff(13, 20, time & 0xFF, (time + 80) & 0xFF, (time + 160) & 0xFF);
            break;
        }
        case kShotBolt:
        case kShotBoltShort:
        case kShotFireball:
        case kShotSmallFireball:
        case kShotPlasma:
        case kShotFyrball:
        case kShotFyrballSilent:
            if (number == kShotBolt || number == kShotBoltShort) {
                draw_bolt(shot);
                if ((shot.script_short_d & 2) != 0) {
                    links_->billboards_destroy(shot.billboards);
                    shot.billboards = 0;
                    shot.script_short_d = low((shot.script_short_d & ~2) | 4);
                }
            }
            links_->billboard_pos(byte(1), pos);
            links_->billboard_pos(byte(0), pos);
            if ((shot.script_short_d & 4) == 0) {
                const ShotColor c(shot.shot_code);
                puff(5, number == kShotSmallFireball ? 15 : 30, c.r, c.g, c.b);
            }
            break;
        case kShotHeatSeekerPart:
            if ((shot.flags & kFlagDying) == 0) mark(shot.object_a);
            break;
        case kWeaponHeatSeeker:
        case kShotHeatSeeker:
            if ((shot.flags & kFlagDying) == 0) {
                mark(shot.object_a);
                mark(shot.object_b);
                mark(shot.object_c);
            }
            links_->emitter(10, pos, 2);
            break;
        case kWeaponNuke:
            if ((frame() & 3) == 0) links_->emitter(9, pos, 2);
            [[fallthrough]];
        case kWeaponMegaBlast:
            links_->billboard_pos(shot.billboards, pos);
            break;
        case kShotTimeBomb:
            links_->emitter(10, pos, 2);
            break;
        case kShotPhlegm:
            puff(5, 28, 0, 120, 120);
            links_->billboard_pos(byte(0), pos);
            links_->billboard_pos(byte(1), pos);
            break;
        case kShotSpark:
            links_->billboard_pos(byte(0), pos);
            links_->billboard_pos(byte(1), pos);
            if ((frame() & 3) == 0) puff(8, 16, 0, 0, 150);
            break;
        default:
            break;
    }
}

// --- End -------------------------------------------------------------------------------------------------------------

void Weapons::explode_shot(Actor& shot) {
    const s32 code = shot.shot_code;
    const s32 number = shot_weapon(code);
    const int slot = slot_of_shot(shot);
    const Vec3i pos = shot.pos;
    const ShotColor half(static_cast<s32>(static_cast<u32>(code) >> 1 & 0x7F7F7F00u));
    if (number < kWeaponCount && definition(number).impact_sound != kSilent && !links_->player_is_leaving(slot)) {
        links_->play_at(&shot, links_->level_bank(), definition(number).impact_sound);
    }
    if (shot.wall_triangle != 0) {
        s32 part = 0;
        if (const EntityRef object = links_->tagged_wall(shot, part)) {
            const s32 args[] = {part, pos.x, pos.y, pos.z, shot.self.id};
            world_.scripts().send_message(object, shot.self, 1, args);
        }
    }
    const auto sparks = [this, &pos](s32 count) {
        const s32 type = (world_.random().next() & 1) != 0 ? 11 : 1;
        links_->emitter(type, pos, count);
    };
    switch (number) {
        case kShotSpear: {
            const Actor* camera = world_.actor(world_.player(slot).camera);
            if (camera == nullptr || camera->water_y > camera->pos.y) {
                links_->emitter(1, pos, 16);
            } else {
                world_.scripts().start(world_.player(slot).actor, "RANDBUB", kObj);
                links_->emitter(0, pos, 16);
            }
            break;
        }
        case kShotPhlegm:
        case kShotPlasma:
        case kShotBolt:
        case kShotBoltShort:
            if (const s32 billboard = links_->billboard(10, pos)) {
                links_->billboard_color(billboard, half.r, half.g, half.b);
                links_->billboard_size(billboard, 80);
            }
            [[fallthrough]];
        case kShotLaser:
        case kShotSpark:
        case kShotSparkBolt:
            sparks(16);
            if (const s32 billboard = links_->billboard(5, pos)) {
                links_->billboard_size(billboard, 90);
                links_->billboard_color(billboard, half.r, half.g, half.b);
            }
            break;
        case kWeaponPistol: {
            sparks((shot_level(code) + shot_charge(code) + 1) * 8);
            const s32 billboard = links_->billboard(5, pos);
            links_->billboard_color(billboard, shot_flame_stream(code), shot_level(code), shot_charge(code));
            links_->billboard_size(billboard, 17);
            pistol_billboard(5, pos, 1, 90, shot_charge(code), shot_level(code));
            break;
        }
        case kShotSmallFireball:
        case kWeaponHeatSeeker:
        case kShotFireball:
        case kShotHeatSeeker:
            links_->billboard_size(links_->billboard(1, pos), number == kShotSmallFireball ? 40 : 80);
            break;
        case kWeaponNuke: {
            nuke_all_enemies(shot.self);
            const s32 billboard = links_->billboard(17, pos);
            links_->billboard_size(billboard, 100);
            const EntityRef game = world_.game().self;
            world_.scripts().start(game, "expvibe", kGlobal, {30});
            if (billboard != 0) world_.scripts().start(game, "nukefx", kGlobal, {billboard});
            light(world_.player(slot).actor, 200, 200, 200);
            break;
        }
        case kWeaponFlame:
            links_->emitter(5, pos, 8);
            break;
        case kWeaponFreezer:
        case kShotIce:
            links_->emitter(16, pos, 8);
            break;
        case kWeaponMegaBlast:
            world_.scripts().start(world_.game().self, "megafx", kGlobal, {pos.x, pos.y, pos.z});
            break;
        case kShotFyrball:
        case kShotFyrballSilent:
            links_->emitter(5, pos, 16);
            links_->emitter(9, pos, 8);
            break;
        case kWeaponRapid:
            pistol_billboard(5, pos, 1, 90, shot_charge(code), shot_level(code));
            sparks(4);
            break;
        default:
            break;
    }
}

void Weapons::nuke_all_enemies(EntityRef cause) {
    constexpr s32 kDamage = 1500;
    // The two nearest visible ones burn with the costly effect.
    const Actor* best = nullptr;
    const Actor* second = nullptr;
    const GameState& game = world_.game();
    for (Actor* a = world_.actor(game.all_actors); a != nullptr; a = world_.actor(a->next_actor)) {
        if (a->health <= 0 || a->on_screen == 0 || a->parent || (a->collision_kind & kShootable) == 0 ||
            (a->flags & (kFlagNukeProof | kFlagNoHeadShot | kFlagNoBurnDeath)) != 0) {
            continue;
        }
        if (best == nullptr || a->player_distance_squared < best->player_distance_squared) {
            second = best;
            best = a;
        } else if (second == nullptr || a->player_distance_squared < second->player_distance_squared) {
            second = a;
        }
    }
    for (Actor* a = world_.actor(game.all_actors); a != nullptr; a = world_.actor(a->next_actor)) {
        if (a->collision_kind == kKindBabe) continue;
        const bool only_tells = (a->flags & kFlagNukeOnlyTells) != 0;
        if (!only_tells && (a->health <= 0 || a->parent || (a->collision_kind & kShootable) == 0 ||
                            (a->flags & (kFlagNukeProof | kFlagNoHeadShot)) != 0)) {
            continue;
        }
        if ((a->flags & (kFlagNukeOnlyTells | kFlagNoBurnDeath)) != 0 || !a->model) {
            bool killed = only_tells;
            if (!only_tells) {
                a->health = low(a->health - kDamage);
                killed = a->health <= 0;
            }
            world_.scripts().raise_event(a->self, killed ? kEventKilled : kEventHit, cause.id);
        } else {
            const bool costly = a == best || (a == second && reserve_heavy_effect(30));
            world_.scripts().start(a->self, "nukeash", kObj, {cause.id, 1, costly ? 1 : 0, a->on_screen});
        }
    }
}

}  // namespace blasto
