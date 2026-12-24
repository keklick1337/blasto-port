#pragma once

#include "game/effects/effects.h"

#include <array>
#include <string_view>

namespace blasto {

// Numbers of shots, byte 0 of Actor::shot_code. 1..8 are weapons of the player, 9..28 are fired by enemies and
// machines, 29..31 are what the player's special weapons fire after a double tap or a hit.
enum WeaponId : s32 {
    kWeaponPistol = 1,
    kWeaponRapid = 2,
    kWeaponFlame = 3,
    kWeaponHeatSeeker = 4,
    kWeaponXenomatic = 5,  // turns an enemy into one that fights for the player
    kWeaponFreezer = 6,
    kWeaponNuke = 7,
    kWeaponMegaBlast = 8,
    kShotSpear = 9,
    kShotPhlegm = 10,
    kShotLaser = 11,
    kShotFlame = 12,
    kShotFireball = 13,  // homing, like 14 and 27
    kShotSmallFireball = 14,
    kShotPlasma = 15,
    kShotFyrball = 16,
    kShotFyrballSilent = 17,
    kShotBolt = 18,
    kShotBoltShort = 19,
    kShotSpark = 20,
    kShotSparkBolt = 21,
    kShotEgg = 22,
    kShotTimeBomb = 23,
    kShotJello = 24,
    kShotFireGrenade = 25,
    kShotIceGrenade = 26,
    kShotHeatSeeker = 27,
    kShotIce = 28,
    kShotHeatSeekerPart = 29,  // one of the shots of a burst at several targets
    kShotFlameBomb = 30,       // double tap of the flame thrower
    kShotIceBomb = 31,         // double tap of the freezer
    kWeaponCount = 32,
};

enum WeaponFlag : s32 {
    kWeaponAimsAtTarget = 0x1,  // the direction goes to a target inside the aiming cone, also up and down
    kWeaponKeepsTrigger = 0x2,  // a press during the reload is remembered
    kWeaponAutomatic = 0x4,     // fires again while the button is held
    kWeaponChargeSound = 0x10,
    kWeaponOfEnemy = 0x20,
    kWeaponFindsTarget = 0x40,  // finds a target on its level, for shots that turn later
    kWeaponForwardIsZ = 0x80,   // the bone's z axis is the direction, otherwise its y axis
    kWeaponTurnsModel = 0x100,  // the model is turned along the flight
    kWeaponLoopSound = 0x200,   // the sound belongs to the shooter and goes on while he fires
    kWeaponDryOnly = 0x400,     // does not work under water
};

constexpr s32 kSilent = 0x100;          // launch_sound, impact_sound
constexpr s32 kCharacterSound = 0x200;  // launch_sound: the shooter's own sound if it has one

// One of the 32 records at D_800C42AC.
struct WeaponDefinition {
    s16 max_charge;               // 00 frames of holding the button for the full charge
    s16 speed;                    // 02 of the shot, per frame; length of the aiming cone too
    u8 ammo;                      // 04 in a pickup
    u8 charge_step;               // 05 level of the charge = frames / this, 0 = none
    u8 reload;                    // 06 frames until the next shot
    u8 muzzle_offset;             // 07 from the hand along the bone
    std::string_view sound_bank;  // 08
    s16 launch_sound;             // 0C number in the low byte, kSilent, kCharacterSound
    s16 impact_sound;             // 0E
    s16 pickup_sound;             // 10
    s16 damage;                   // 14
    std::string_view model;       // 18 empty: drawn by the view
    std::string_view script;      // 1C script [name, OBJ] that flies the shot
    s32 flags;                    // 20 WeaponFlag
    s32 texture_set;              // 24 -1 = none
};

extern const std::array<WeaponDefinition, kWeaponCount> kWeapons;

// [8008B8B8] 0 for numbers that do not exist.
s32 weapon_get_damage(s32 weapon);

// Colour of the pistol's shots by charge level + pistol level: red, yellow, blue, white.  D_800C429C
extern const std::array<Rgb, 5> kPistolColors;

// Byte fields of Actor::shot_code. Shots of enemies keep a colour in the upper three bytes instead.
constexpr s32 shot_weapon(s32 code) { return code & 0xFF; }
constexpr s32 shot_charge(s32 code) { return (code >> 8) & 0xFF; }
constexpr s32 shot_level(s32 code) { return (code >> 16) & 0xFF; }
constexpr s32 shot_flame_stream(s32 code) { return static_cast<s32>(static_cast<u32>(code) >> 24); }

}  // namespace blasto
