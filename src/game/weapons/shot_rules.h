#pragma once

#include "game/events.h"
#include "game/state/actor.h"
#include "game/state/types.h"

// Bits and names shared by the files of the weapons.
namespace blasto::weapons {

constexpr Name8 kObj{"OBJ"};
constexpr Name8 kGlobal{"GLOBAL"};

constexpr s32 kBankWeapons = static_cast<s32>(id4("bl01"));
constexpr s32 kBankEffects = static_cast<s32>(id4("amfx"));

// Actor::collision_kind
enum CollisionKind : s32 {
    kKindPlayer = 0x1,
    kKindEnemy = 0x2,
    kKindPlayerShot = 0x4,
    kKindEnemyShot = 0x8,
    kKindDead = 0x10,
    kKindPickup = 0x20,
    kKindHazard = 0x40,
    kKindBabe = 0x80,
    kKindDevice = 0x100,
    kKindBlast = 0x200,
    kKindSolid = 0x400,
    kKindTarget = 0x800,
    kKindMine = 0x4000,
};
constexpr s32 kShootable = 0x4802;  // enemies, targets, mines

// Actor::flags
enum ActorFlag : s32 {
    kFlagArmored = 0x1,      // the uncharged pistol and the rapid gun bounce off
    kFlagNoBurnDeath = 0x2,  // dies by its own script, not frozen, burnt or as ash
    kFlagMissCount = 0xC,    // shots fired out of sight, 0..3
    kFlagDying = 0x20,
    kFlagMisfires = 0x40,  // its shots go wrong
    kFlagNoHeadShot = 0x80,
    kFlagSpeaks = 0x200,  // Blasto comments hits though it is no enemy
    kFlagOwnHitSound = 0x400,
    kFlagFireproof = 0x800,
    kFlagShot = 0x1000,
    kFlagCheatsDeath = 0x2000,
    kFlagNukeOnlyTells = 0x4000,
    kFlagJamsEnemyGuns = 0x8000,  // on the player
    kFlagNukeProof = 0x20000,
};

// Events of the scripts
constexpr s32 kEventKilled = 2;
constexpr s32 kEventHit = 5;
constexpr s32 kEventTouched = 0xA;
constexpr s32 kEventShielded = 0x1E;
constexpr s32 kEventStrongHit = 0x24;

// Height of the middle of the body above the feet, of the head for actors that stand on their position.
constexpr s32 three_quarters(s16 height) { return (height >> 1) + (height >> 2); }

}  // namespace blasto::weapons
