// What happens when something is hit: shots into enemies and players, touch, death.

#include "game/math/angles.h"
#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {

using namespace weapons;

namespace {

constexpr s32 kRicochetSound = 0x22;
constexpr s32 kThudSound = 0x23;

s16 low(s32 value) { return static_cast<s16>(value); }

void stop(Actor& shot) {
    shot.forward_speed = 0;
    shot.vel = {};
}

// Shots that only bounce off armour.
bool is_weak_shot(s32 code) {
    return (shot_weapon(code) == kWeaponPistol && shot_charge(code) == 0) || shot_weapon(code) == kWeaponRapid;
}

void set_removed_flag(World& world, EntityRef level_ref, s16 flag) {
    LevelInstance* level = world.level(level_ref);
    if (level == nullptr || flag == 0) return;
    if (const auto index = static_cast<std::size_t>(flag); flag > 0 && index < std::size(level->flags)) {
        level->flags[index] = 1;
    }
}

}  // namespace

void Weapons::blow_off_joint(Actor& actor, s32 joint, s32 height) {
    Vec3i pos = actor.pos;
    pos.y -= height;
    actor.scaled_bone = joint;
    actor.bone_scale = {};
    links_->emitter(2, pos, 16);
    links_->emitter_color(links_->emitter(15, pos, 16), 150, 0, 0);
}

void Weapons::play_impact(int slot, s32 range, s32 sound) {
    if (links_->player_is_leaving(slot)) return;
    const s32 pitch = links_->get_pitch(kBankWeapons, sound);
    links_->set_pitch(kBankWeapons, sound, low(pitch + world_.random().next() % range), 0);
    links_->play(kBankWeapons, sound, -1);
}

void Weapons::play_enemy_hit(const Actor& actor, const Actor& shot, s32 weapon) {
    if ((actor.flags & kFlagOwnHitSound) != 0) {
        const s16 sound = kWeapons[static_cast<std::size_t>(weapon)].impact_sound;
        if (sound != kSilent) links_->play_at(&shot, links_->level_bank(), sound);
        return;
    }
    const s32 pitch = links_->get_pitch(kBankWeapons, kRicochetSound);
    links_->set_pitch(kBankWeapons, kRicochetSound, low(pitch + world_.random().next() % 7), 0);
    links_->place_sound(actor, kBankWeapons, kRicochetSound, -30);
    links_->play(kBankWeapons, kRicochetSound);
}

void Weapons::start_frozen(Actor& actor, s32 long_version) {
    world_.scripts().start(actor.self, "frozen", kObj, {reserve_heavy_effect(125) ? long_version : 2});
}

// `vulnerable`: the hit costs health; the caller takes it.
void Weapons::hit_player(int slot, Actor& body, Actor& shot, bool vulnerable) {
    if (body.health <= 0) return;
    const s32 code = shot.shot_code;
    const s32 number = shot_weapon(code);
    const Vec3i pos = shot.pos;
    const s32 r = (code >> 25) & 0x7F, g = (code >> 17) & 0x7F, b = (code >> 9) & 0x7F;
    const auto glow = [this, &pos, r, g, b](s32 type, s32 size) {
        if (const s32 billboard = links_->billboard(type, pos)) {
            links_->billboard_color(billboard, r, g, b);
            links_->billboard_size(billboard, size);
        }
    };
    bool remark = vulnerable;
    switch (number) {
        case kShotFlame:
        case kShotFireball:
        case kShotSmallFireball:
        case kShotFyrball:
        case kShotFyrballSilent:
        case kShotFireGrenade:
            if (number != kShotFireGrenade) {
                links_->emitter(1, pos, 32);
                links_->emitter(9, pos, 16);
            }
            if (!vulnerable || weapon_get_damage(number) < body.health) break;
            links_->set_hazard(slot, 4);
            links_->player_die(slot, 0, 15);
            world_.scripts().start(body.self, "blashto", kObj);
            remark = false;
            links_->interrupt_speech();
            break;
        case kShotSpear: {
            const Actor* camera = world_.actor(world_.player(slot).camera);
            if (camera == nullptr || camera->water_y > camera->pos.y) {
                links_->emitter(2, pos, 32);
            } else {
                world_.scripts().start(world_.player(slot).actor, "RANDBUB", kObj);
                links_->emitter(0, pos, 16);
            }
            play_impact(slot, 4, kRicochetSound);
            break;
        }
        case kShotHeatSeeker:
            links_->emitter(9, pos, 16);
            break;
        case kShotIceGrenade:
        case kShotIce:
            if (vulnerable && body.health <= shot.damage) {
                remark = false;
                links_->interrupt_speech();
                world_.scripts().start(body.self, "bFrozen", kObj);
                body.health = 6666;
                body.flags |= kFlagDying;
                links_->player_die(slot, 0, -90);
            }
            play_impact(slot, 3, kThudSound);
            links_->emitter(16, pos, 8);
            break;
        case kShotPhlegm:
        case kShotPlasma:
        case kShotBolt:
        case kShotBoltShort:
            if (vulnerable && (shot.flags & kFlagDying) != 0) {
                remark = false;
                links_->interrupt_speech();
                const s32 left = body.health - shot.damage;
                if (left < -2000) {
                    blow_off_joint(body, 15, 350);
                    if (Actor* gun = world_.actor(body.gun)) gun->hidden = 1;
                } else if (left <= 0) {
                    blow_off_joint(body, 18, 600);
                }
            }
            links_->emitter_color(links_->emitter(1, pos, 8), r, g, b);
            glow(10, 80);
            play_impact(slot, 2, kThudSound);
            break;
        case kShotSpark:
        case kShotSparkBolt:
        case kShotLaser:
            if (number != kShotLaser) links_->emitter(11, pos, 8);
            if (number == kShotLaser && shot.damage == 0x2A0) {
                world_.scripts().raise_event(world_.player(slot).actor, kEventStrongHit);
            }
            links_->emitter_color(links_->emitter(1, pos, 4), r, g, b);
            glow(5, 100);
            glow(10, 30);
            play_impact(slot, 4, kRicochetSound);
            break;
        default:
            break;
    }
    if (remark) links_->remark_player_hit(slot, number, body.health - shot.damage);
}

// The effects of a hit and special deaths; actor_touched takes the health. Where a script lets the enemy die its
// damage is given back here.
void Weapons::hit_actor(Actor& actor, Actor& shot) {
    if (actor.health <= 0) return;
    const s32 code = shot.shot_code;
    const s32 number = shot_weapon(code);
    const s32 charge = shot_charge(code);
    const s32 level = shot_level(code);
    const int slot = slot_of_shot(shot);
    const Vec3i pos = shot.pos;
    const bool armored = (actor.flags & kFlagArmored) != 0;
    const bool deadly = shot.damage >= actor.health;
    const auto give_back = [&actor, &shot]() { actor.health = low(actor.health + shot.damage); };

    WeaponLinks::WeakSpot head;
    if ((actor.flags & kFlagNoHeadShot) == 0 && number == kWeaponPistol && charge != 0 && deadly) {
        head = links_->weak_spot(actor, level);
    }
    const s32 head_bone = head.bone & 0xFF;
    const s32 head_parameter = head.parameter & 0xFF;
    if (head.height != 0 && (head.parameter << 8 | head.bone) != 0) {
        actor.scaled_bone = head_bone;
        actor.bone_scale = {};
        const u32 color = static_cast<u32>(head.color);
        const s32 emitter = links_->emitter(head.color & 0xFF, pos, 16, 50);
        if ((color & ~0xFFu) != 0) {
            links_->emitter_color(emitter, static_cast<s32>(color >> 24), static_cast<s32>(color >> 16 & 0xFF),
                                  static_cast<s32>(color >> 8 & 0xFF));
        }
        links_->emitter(9, pos, 16);
        world_.scripts().start(actor.self, "BYEHEAD", kObj, {head.height, head_parameter, head_bone, head.color});
        give_back();
        links_->remark_enemy_hit(slot, -2, actor);
    } else if (!(number == kShotFlame && (actor.flags & kFlagFireproof) != 0) &&
               !(armored && number == kWeaponRapid && charge == 0)) {
        links_->remark_enemy_hit(slot, deadly ? number : number == kWeaponFlame ? -4 : -3, actor);
    }

    const bool dies =
        actor.health > 0 && actor.health <= shot.damage && (actor.flags & (kFlagNoHeadShot | kFlagNoBurnDeath)) == 0;
    switch (number) {
        case kWeaponPistol:
            if (armored && charge == 0) break;
            pistol_billboard(5, pos, 1, 100, charge, level);
            pistol_billboard(8, pos, 0, 30, charge, level);
            play_enemy_hit(actor, shot, number);
            break;
        case kShotFlame:
        case kWeaponFlame:
        case kShotFlameBomb:
            if (number == kShotFlame && (actor.flags & kFlagFireproof) != 0) {
                give_back();
                break;
            }
            if ((frame() & 3) == 0 && actor.shadow != 0 && std::abs(wrap_sub(actor.floor_y, actor.pos.y)) < 30) {
                links_->emitter(5, actor.pos, 16);
            }
            if (dies) world_.scripts().start(actor.self, "toashes", kObj, {reserve_heavy_effect(80) ? 0 : 1});
            break;
        case kShotIceBomb:
            if (dies) {
                give_back();
                start_frozen(actor, 1);
            }
            break;
        case kWeaponFreezer:
            if (dies) start_frozen(actor, 0);
            links_->emitter(16, pos, 8);
            break;
        case kWeaponMegaBlast:
            world_.scripts().start(world_.game().self, "megafx", kGlobal, {pos.x, pos.y, pos.z});
            break;
        case kWeaponHeatSeeker:
        case kShotHeatSeekerPart:
            links_->emitter(9, pos, 16);
            break;
        case kWeaponRapid:
            links_->emitter(9, pos, 8);
            play_enemy_hit(actor, shot, number);
            break;
        default:
            break;
    }
}

void Weapons::actor_touched(Actor& actor, Actor& other) {
    if (other.being_removed != 0) return;
    ScriptSystem& scripts = world_.scripts();
    const bool babe = actor.collision_kind == kKindBabe;
    switch (other.collision_kind) {
        case kKindHazard:
        case kKindDevice:
        case kKindSolid:
        case kKindTarget:
        case kKindMine:
            scripts.raise_event(other.self, kEventHit, actor.self.id);
            if ((actor.contact_flags & 0x20) != 0 && world_.player_slot_of(other.self) < 0) {  // crushed
                actor.health = -100;
                scripts.raise_event(actor.self, kEventKilled, other.self.id);
            } else {
                scripts.raise_event(actor.self, kEventHit, other.self.id);
            }
            break;
        case kKindPlayer: {
            scripts.raise_event(other.self, kEventHit, actor.self.id);
            if (other.damage <= 0) {
                if (!babe) scripts.raise_event(actor.self, kEventTouched, other.self.id);
                break;
            }
            // The player strikes with his gun: only what is in front of him.
            const s32 heading = heading_of(wrap_sub(other.pos.x, actor.pos.x), wrap_sub(other.pos.z, actor.pos.z));
            if (std::abs(angle_difference(other.rot.y, heading)) >= 0x400) return;
            actor.health = low(actor.health - other.damage);
            scripts.raise_event(actor.self, actor.health > 0 ? kEventHit : kEventKilled, other.self.id);
            other.damage = 0;
            break;
        }
        case kKindPlayerShot:
        case kKindBlast: {
            if (!babe) hit_actor(actor, other);
            if ((actor.flags & kFlagArmored) == 0 || actor.health <= 0 || !is_weak_shot(other.shot_code)) {
                scripts.raise_event(other.self, kEventHit, actor.self.id);
                if (!babe) actor.health = low(actor.health - other.damage);
            }
            if (actor.health > 0 || babe) {
                scripts.raise_event(actor.self, kEventHit, other.self.id);
            } else {
                set_removed_flag(world_, actor.level, actor.removed_flag);
                scripts.raise_event(actor.self, kEventKilled, other.self.id);
            }
            stop(other);
            if (shot_weapon(other.shot_code) == kWeaponPistol) --other.script_short_b;
            if (actor.collision_kind == kKindEnemy) {
                actor.vel.x = wrap_add(actor.vel.x, std::clamp(wrap_sub(other.pos.x, other.prev_pos.x), -50, 50));
                actor.vel.z = wrap_add(actor.vel.z, std::clamp(wrap_sub(other.pos.z, other.prev_pos.z), -50, 50));
            }
            break;
        }
        case kKindEnemy:
            if (!babe) scripts.raise_event(actor.self, kEventTouched, other.self.id);
            break;
        case 0x8000:
            scripts.raise_event(other.self, kEventTouched, actor.self.id);
            break;
        default:
            break;
    }
}

bool Weapons::actor_blocks(const Actor& actor, const Actor& other) const {
    switch (other.collision_kind) {
        case kKindDevice:
        case kKindTarget:
        case kKindSolid:
            return (actor.collision_kind & 0x1004) == 0;
        case kKindEnemy:
            return (actor.collision_kind & 0x1C04) == 0;
        default:
            return false;
    }
}

void Weapons::note_contact(int slot) {
    PlayerWeapons& w = player(slot);
    if (frame() < w.hurt_check_frame) w.hurt_until_frame = 0;  // the frames began again
    w.hurt_check_frame = frame();
}

void Weapons::player_touched(int slot, Actor& body, Actor& other) {
    PlayerWeapons& w = player(slot);
    const GameState& game = world_.game();
    const PlayerState& state = world_.player(slot);
    note_contact(slot);
    const bool vulnerable =
        game.level_ending == 0 && state.invulnerable == 0 && state.controls_locked == 0 && w.hurt_until_frame < frame();
    if (other.being_removed != 0) return;
    ScriptSystem& scripts = world_.scripts();
    constexpr s32 kHurt = 0x01000002;  // Actor::contact_flags
    s32 damage = 0;
    switch (other.collision_kind) {
        case kKindEnemyShot:
        case kKindBlast:
        case kKindMine:
            if (other.damage == 0 || body.collision_kind == kKindPlayerShot) break;
            if (const s32 weapon = shot_weapon(other.shot_code);
                weapon == kShotLaser || weapon == kShotBolt || weapon == kShotBoltShort) {
                if (state.invulnerable != 0) {
                    scripts.raise_event(other.self, kEventShielded, body.self.id);
                    scripts.start(body.self, "ricoSnd", kObj);
                }
                --other.script_short_b;
            }
            if (state.invulnerable == 0 && other.damage >= 2) {
                hit_player(slot, body, other, vulnerable);
                damage = other.damage;
            }
            scripts.raise_event(other.self, kEventHit, body.self.id);
            stop(other);
            body.contact_flags |= kHurt;
            break;
        case kKindEnemy:
            if (other.damage != 0 && body.collision_kind != kKindPlayerShot) {
                body.contact_flags |= 2;
                damage = other.damage;
            }
            break;
        case kKindHazard:
        case kKindSolid:
        case kKindTarget:
            if (other.damage != 0) {
                body.contact_flags |= kHurt;
                damage = other.damage;
            }
            scripts.raise_event(other.self, kEventHit, body.self.id);
            break;
        case kKindPickup:
        case kKindDevice:
            if (game.pickups_blocked == 0) scripts.raise_event(other.self, kEventTouched, body.self.id);
            break;
        case kKindBabe:
            if (other.creator || body.mount || body.anim_id != 0x10 || body.active_anim_set != 0) break;
            links_->remark_situation(slot, 0x44, body.rot.y);
            if (!links_->carry_animations_ready(body)) break;
            set_removed_flag(world_, body.level, other.removed_flag);
            body.height = low(other.height + 800);
            body.mount = other.self;
            if (game.pickups_blocked == 0) scripts.raise_event(other.self, kEventTouched, body.self.id);
            links_->play(links_->enemy_bank(), 0x26);
            break;
        default:
            break;
    }
    if (damage != 0 && vulnerable) {
        w.hurt_until_frame = frame() + 3;
        body.health = low(body.health - damage);
    }
}

bool Weapons::player_blocks(int slot, const Actor& body, const Actor& other) {
    note_contact(slot);
    switch (other.collision_kind) {
        case kKindEnemy:
            return other.health != 0 && body.damage == 0;
        case kKindBabe:
            return body.mount != other.self && body.anim_id != 0x25 && body.anim_id != 0x20;
        case kKindDevice:
        case kKindSolid:
        case kKindTarget:
            return true;
        default:
            return false;
    }
}

}  // namespace blasto
