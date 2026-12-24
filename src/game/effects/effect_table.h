#pragma once

#include "game/state/types.h"

#include <string_view>

// The kinds of particle emitters and billboards of the original (D_800C3C50, D_800C3F7C). The numbers are used by the
// scripts and are not changed; the names are the port's.
namespace blasto {

enum class EmitterType : s32 {
    Bubbles = 0,
    PlasmaSparks = 1,
    RedSmoke = 2,
    GreenSmoke = 3,
    GreenCloud = 4,
    PlasmaSteam = 5,
    BigDebris = 6,
    Debris = 7,
    Splinters = 8,
    SmokePuff = 9,
    SmallSmokePuff = 10,
    DustCloud = 11,
    AlienBits = 12,
    EyebotBits = 13,
    FlameSparks = 14,
    GreenDrip = 15,
    BlueSparks = 16,
    JellyBits = 17,
    EyeBossBits = 18,
    SheikBits = 19,
    CyanSmoke = 20,
    FishBits = 21,
    TinyBits = 22,
    TallSplash = 23,
    SmallSplash = 24,
    WideSplash = 25,
    SurfaceBubbles = 26,
    SurfaceSmoke = 27,
    Feathers = 28,
    Count
};

enum EmitterDefFlag : s32 {
    kEmitterAdditive = 0x1,
    kEmitterTriangle = 0x2,  // the fourth corner lies on the third
    kEmitterSpins = 0x4,
    kEmitterWanders = 0x8,              // sideways step by chance
    kEmitterFades = 0x20,               // by fade_step per frame; a new colour with each start
    kEmitterUnused40 = 0x40,            // PlasmaSteam has it, no code asks for it
    kEmitterScalesWithDistance = 0x80,  // otherwise the size on the screen is fixed when the emitter is made
    kEmitterUnderWaterOnly = 0x100,
    kEmitterAboveWaterOnly = 0x200,
    kEmitterRisesABit = 0x400,
    kEmitterRises = 0x800,  // neither: up and down
};

struct EmitterDef {
    u8 duration;         // frames the emitter lives
    u8 respawn_period;   // a particle starts again after period / 2 .. period frames; 0 = never
    u8 vel_x_spread;     // -n .. n
    u8 vel_y_start;      // direction by the flags
    u8 max_vel_y;        // the gravity works below this speed
    u8 width;            // 1 .. n
    u8 height;           // 0 = as the width
    u8 offset_x_spread;  // -n .. n
    u8 offset_y_spread;
    u8 red, green, blue;
    u8 shade_spread;                   // brightness by chance
    u8 start_delay;                    // 0 .. n - 1 frames until a particle starts
    s8 gravity;                        // down is positive
    s8 drag;                           // slows vel_x
    u8 texture_rows, texture_columns;  // the picture holds several, each particle takes one
    s16 fade_step;
    s32 flags;
    std::string_view texture;
};

enum class BillboardType : s32 {
    Puff = 0,
    Explosion = 1,
    Fireball = 2,
    FlareBlinking = 3,
    Flare = 4,
    FlareFading = 5,
    Charge = 6,
    Charging = 7,
    ChargeFading = 8,
    ChargingFading = 9,
    Plasma = 10,
    PlasmaTrail = 11,
    Nuke = 12,
    Rings = 13,
    Flash = 14,
    Zap = 15,
    NukeFire = 16,
    NukeFlash = 17,
    Jet = 18,
    JetPuff = 19,
    SteamColumn = 20,
    SteamCloud = 21,
    FireGlow = 22,
    Teleport = 23,
    Clone = 24,
    ForceField = 25,
    HeatShot = 26,
    FlareWide = 27,
    ExplosionGrey = 28,
    PlasmaTurning = 29,
    LightningBack = 30,
    LightningFront = 31,
    Bubble = 32,
    EyebotPiece = 33,
    EyeBossPiece = 34,
    SheikPiece = 35,
    JellyPiece = 36,
    FishPiece = 37,
    TinyPiece = 38,
    Shadow = 39,
    Count
};

enum BillboardDefFlag : s32 {
    kBillboardAdditive = 0x1,
    kBillboardStandsOnPos = 0x2,
    kBillboardHangsFromPos = 0x4,
    kBillboardDiamond = 0x8,
    kBillboardEndsWhenDone = 0x10,  // after the animation or the fading, and when it is far away
    kBillboardPulses = 0x20,        // fades out and in again
    kBillboardSpins = 0x40,
    kBillboardFadesAtEnd = 0x100,  // after the animation
    kBillboardPlaysOnce = 0x200,
    kBillboardTurnsWithView = 0x400,  // the angle follows the place on the screen
    kBillboardStartsFading = 0x800,
    kBillboardShadow = 0x1000,  // subtracts
};

struct BillboardDef {
    u8 columns, rows;                // pictures of the animation
    u8 width_factor, height_factor;  // half size in world units = size * factor
    s16 fade_rate;                   // brightness lost per frame, / 128; 666 = at once
    s16 fade_frames;
    s16 frame_delay;  // game frames per picture; 0 = each frame another
    s16 spin;         // angle per frame, 256 = full turn; TurnsWithView: shift of the canvas x
    s32 flags;
    std::string_view texture;  // PUFF is not on the disc: such a billboard ends unseen
};

// Null for a number outside of the table.
const EmitterDef* emitter_def(s32 type);
const BillboardDef* billboard_def(s32 type);

}  // namespace blasto
