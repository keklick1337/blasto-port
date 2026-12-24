#include "game/effects/effect_table.h"

#include <array>

namespace blasto {
namespace {

// clang-format off
constexpr std::array<EmitterDef, 29> kEmitters = {{
    {120, 0, 10, 3, 10, 50, 0, 1, 0, 128, 128, 128, 50, 3, -10, 0, 0, 0, 2, kEmitterAdditive | kEmitterWanders | kEmitterFades | kEmitterScalesWithDistance | kEmitterUnderWaterOnly, "BUBBLE"},  // 0 Bubbles
    {10, 15, 20, 20, 30, 30, 0, 0, 0, 150, 150, 150, 80, 3, 1, 0, 2, 2, 25, kEmitterAdditive | kEmitterAboveWaterOnly, "BLSTPLAS"},  // 1 PlasmaSparks
    {20, 0, 60, 70, 150, 30, 0, 2, 2, 150, 30, 50, 50, 4, 10, 0, 2, 2, 10, kEmitterAdditive, "SMOKE"},  // 2 RedSmoke
    {20, 0, 80, 80, 150, 30, 0, 10, 10, 40, 150, 90, 50, 4, 10, 0, 2, 2, 10, kEmitterAdditive, "SMOKE"},  // 3 GreenSmoke
    {40, 0, 50, 150, 200, 30, 0, 100, 100, 40, 150, 90, 50, 4, 10, 0, 2, 2, 13, kEmitterAdditive | kEmitterFades, "SMOKE"},  // 4 GreenCloud
    {20, 12, 10, 20, 30, 80, 0, 0, 0, 128, 128, 128, 80, 0, -6, 0, 2, 2, 9, kEmitterAdditive | kEmitterFades | kEmitterUnused40, "BLSTPLAS"},  // 5 PlasmaSteam
    {35, 0, 60, 120, 150, 200, 200, 15, 15, 100, 100, 100, 50, 0, 10, 0, 0, 0, 10, kEmitterAdditive | kEmitterTriangle | kEmitterSpins, "TRWHITE"},  // 6 BigDebris
    {35, 0, 60, 120, 150, 100, 100, 10, 10, 100, 100, 100, 50, 0, 10, 0, 0, 0, 10, kEmitterAdditive | kEmitterTriangle | kEmitterSpins, "TRWHITE"},  // 7 Debris
    {35, 0, 60, 120, 150, 50, 50, 5, 5, 30, 20, 10, 75, 0, 10, 0, 0, 0, 10, kEmitterTriangle | kEmitterSpins, "TRWHITE"},  // 8 Splinters
    {30, 0, 6, 0, 25, 90, 0, 0, 10, 120, 120, 120, 25, 4, -2, 0, 2, 2, 5, kEmitterAdditive | kEmitterWanders | kEmitterFades | kEmitterScalesWithDistance | kEmitterAboveWaterOnly, "SMOKE"},  // 9 SmokePuff
    {10, 0, 6, 0, 10, 65, 0, 0, 2, 120, 120, 120, 25, 4, -2, 0, 2, 2, 20, kEmitterAdditive | kEmitterWanders | kEmitterFades, "SMOKE"},  // 10 SmallSmokePuff
    {20, 0, 1, 1, 4, 55, 0, 50, 30, 130, 105, 69, 25, 4, -1, 0, 2, 2, 10, kEmitterAdditive | kEmitterWanders | kEmitterFades | kEmitterScalesWithDistance, "SMOKE"},  // 11 DustCloud
    {35, 0, 60, 140, 150, 80, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "ASPLAT"},  // 12 AlienBits
    {35, 0, 60, 140, 150, 80, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "EYEBOT"},  // 13 EyebotBits
    {20, 0, 5, 5, 150, 60, 0, 50, 50, 200, 200, 200, 30, 0, 10, 0, 2, 2, 25, kEmitterAdditive | kEmitterFades, "BLSTPLAS"},  // 14 FlameSparks
    {20, 0, 10, 50, 70, 15, 0, 2, 2, 20, 120, 20, 50, 4, 5, 0, 2, 2, 10, kEmitterAdditive | kEmitterRisesABit, "SMOKE"},  // 15 GreenDrip
    {13, 0, 25, 45, 50, 120, 0, 50, 50, 0, 60, 180, 30, 0, 8, 0, 2, 2, 10, kEmitterAdditive | kEmitterFades, "BLSTPLAS"},  // 16 BlueSparks
    {35, 0, 60, 140, 150, 90, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "JELLY"},  // 17 JellyBits
    {35, 0, 60, 140, 150, 90, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "EYEBOSS"},  // 18 EyeBossBits
    {35, 0, 60, 140, 150, 110, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "SHEIK"},  // 19 SheikBits
    {10, 0, 20, 20, 150, 40, 0, 10, 10, 20, 100, 80, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterFades, "SMOKE"},  // 20 CyanSmoke
    {35, 0, 60, 140, 150, 90, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "FISH"},  // 21 FishBits
    {35, 0, 60, 140, 150, 110, 0, 0, 0, 120, 120, 120, 50, 0, 10, 0, 2, 2, 10, kEmitterAdditive | kEmitterSpins, "TINY"},  // 22 TinyBits
    {20, 0, 25, 60, 150, 60, 0, 50, 0, 32, 64, 88, 15, 4, 10, 0, 2, 2, 3, kEmitterAdditive | kEmitterFades | kEmitterAboveWaterOnly | kEmitterRises, "BLSTPLAS"},  // 23 TallSplash
    {20, 0, 10, 30, 150, 30, 0, 8, 8, 32, 64, 88, 15, 4, 5, 0, 2, 2, 5, kEmitterAdditive | kEmitterFades | kEmitterAboveWaterOnly | kEmitterRisesABit, "BLSTPLAS"},  // 24 SmallSplash
    {14, 0, 3, 15, 130, 60, 0, 60, 0, 32, 64, 88, 15, 4, 3, 0, 2, 2, 6, kEmitterAdditive | kEmitterFades | kEmitterAboveWaterOnly | kEmitterRises, "BLSTPLAS"},  // 25 WideSplash
    {40, 0, 20, 0, 4, 50, 0, 140, 10, 20, 128, 78, 50, 3, -2, 0, 0, 0, 4, kEmitterAdditive | kEmitterWanders | kEmitterFades | kEmitterScalesWithDistance, "BUBBLE"},  // 26 SurfaceBubbles
    {30, 0, 6, 0, 25, 90, 0, 140, 10, 120, 120, 120, 25, 4, -2, 0, 2, 2, 5, kEmitterAdditive | kEmitterWanders | kEmitterFades | kEmitterScalesWithDistance | kEmitterAboveWaterOnly, "SMOKE"},  // 27 SurfaceSmoke
    {120, 0, 80, 19, 20, 100, 50, 20, 20, 128, 128, 128, 25, 5, 2, 3, 2, 2, 2, kEmitterAdditive | kEmitterScalesWithDistance | kEmitterRisesABit, "FEATHR"},  // 28 Feathers
}};

constexpr std::array<BillboardDef, 40> kBillboards = {{
    {2, 2, 5, 5, 12, 0, 0, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardPlaysOnce, "PUFF"},  // 0 Puff
    {4, 4, 5, 5, 0, 0, 1, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardPlaysOnce, "EXP_16"},  // 1 Explosion
    {2, 2, 5, 5, 0, 0, 1, 4, kBillboardAdditive, "FIREBALL"},  // 2 Fireball
    {0, 0, 5, 5, 2, 666, 0, 2, kBillboardAdditive | kBillboardFadesAtEnd | kBillboardTurnsWithView, "FLARE"},  // 3 FlareBlinking
    {0, 0, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardTurnsWithView, "FLARE"},  // 4 Flare
    {0, 0, 5, 5, 19, 6, 0, 2, kBillboardAdditive | kBillboardEndsWhenDone | kBillboardTurnsWithView | kBillboardStartsFading, "FLARE"},  // 5 FlareFading
    {4, 2, 5, 5, 15, 5, 0, -2, kBillboardAdditive | kBillboardPulses | kBillboardSpins, "CHARGE"},  // 6 Charge
    {0, 0, 5, 5, 7, 10, 1, 4, kBillboardAdditive | kBillboardPulses | kBillboardSpins, "CHARGING"},  // 7 Charging
    {4, 2, 5, 5, 8, 15, 2, -2, kBillboardAdditive | kBillboardEndsWhenDone | kBillboardSpins | kBillboardStartsFading, "CHARGE"},  // 8 ChargeFading
    {0, 0, 5, 5, 8, 15, 0, 4, kBillboardAdditive | kBillboardEndsWhenDone | kBillboardSpins | kBillboardStartsFading, "CHARGING"},  // 9 ChargingFading
    {4, 2, 5, 5, 8, 15, 2, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardStartsFading, "PLASMA"},  // 10 Plasma
    {2, 2, 5, 5, 6, 666, 1, 5, kBillboardAdditive | kBillboardTurnsWithView | kBillboardStartsFading, "BLSTPLAS"},  // 11 PlasmaTrail
    {4, 2, 5, 5, 0, 0, 2, 0, kBillboardAdditive | kBillboardStandsOnPos | kBillboardEndsWhenDone | kBillboardPlaysOnce, "NUKE"},  // 12 Nuke
    {4, 2, 5, 5, 6, 20, 1, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardStartsFading, "RINGS"},  // 13 Rings
    {0, 0, 5, 5, 0, 0, 1, 8, kBillboardAdditive | kBillboardSpins, "FLASH"},  // 14 Flash
    {1, 4, 5, 5, 0, 0, 0, 0, kBillboardAdditive, "ZAP"},  // 15 Zap
    {4, 2, 5, 5, 6, 666, 2, 0, kBillboardAdditive | kBillboardStandsOnPos | kBillboardEndsWhenDone | kBillboardPlaysOnce | kBillboardStartsFading, "NUFIRE"},  // 16 NukeFire
    {0, 0, 5, 5, 7, 666, 0, 0, kBillboardAdditive | kBillboardStandsOnPos | kBillboardStartsFading, "NFLASH"},  // 17 NukeFlash
    {2, 2, 5, 10, 0, 0, 0, 0, kBillboardAdditive | kBillboardHangsFromPos, "JET"},  // 18 Jet
    {4, 2, 5, 5, 0, 0, 0, 0, kBillboardAdditive | kBillboardHangsFromPos | kBillboardEndsWhenDone | kBillboardPlaysOnce, "JETPUFF"},  // 19 JetPuff
    {4, 2, 5, 25, 0, 0, 0, 0, kBillboardAdditive | kBillboardHangsFromPos, "STEAM1"},  // 20 SteamColumn
    {2, 2, 5, 5, 0, 0, 0, 0, kBillboardAdditive | kBillboardHangsFromPos, "STEAM2"},  // 21 SteamCloud
    {0, 0, 5, 5, 0, 0, 1, 4, kBillboardAdditive | kBillboardSpins, "FIREGLOW"},  // 22 FireGlow
    {4, 2, 5, 8, 0, 0, 2, 0, kBillboardAdditive | kBillboardStandsOnPos | kBillboardEndsWhenDone | kBillboardPlaysOnce, "TRANSP"},  // 23 Teleport
    {4, 2, 5, 5, 0, 0, 0, 0, kBillboardAdditive | kBillboardStandsOnPos, "CLONE"},  // 24 Clone
    {4, 2, 5, 5, 0, 0, 0, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardPlaysOnce, "FORCE"},  // 25 ForceField
    {4, 2, 5, 5, 0, 0, 2, 0, kBillboardAdditive | kBillboardStandsOnPos | kBillboardEndsWhenDone | kBillboardPlaysOnce, "NUKE2"},  // 26 HeatShot
    {0, 0, 10, 5, 25, 5, 0, 2, kBillboardAdditive | kBillboardEndsWhenDone | kBillboardStartsFading, "FLARE"},  // 27 FlareWide
    {4, 4, 5, 5, 0, 0, 1, 0, kBillboardAdditive | kBillboardDiamond | kBillboardEndsWhenDone | kBillboardPlaysOnce, "EXP_16BW"},  // 28 ExplosionGrey
    {2, 2, 5, 5, 0, 0, 1, 8, kBillboardAdditive | kBillboardTurnsWithView, "BLSTPLAS"},  // 29 PlasmaTurning
    {0, 0, 5, 5, 1, 666, 0, -18, kBillboardAdditive | kBillboardSpins, "LITNING"},  // 30 LightningBack
    {0, 0, 5, 5, 1, 666, 0, 14, kBillboardAdditive | kBillboardSpins, "LITNING"},  // 31 LightningFront
    {0, 0, 5, 5, 0, 0, 0, 0, kBillboardAdditive, "BUBBLE"},  // 32 Bubble
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "EYEBOT"},  // 33 EyebotPiece
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "EYEBOSS"},  // 34 EyeBossPiece
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "SHEIK"},  // 35 SheikPiece
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "JELLY"},  // 36 JellyPiece
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "FISH"},  // 37 FishPiece
    {2, 2, 5, 5, 0, 0, 0, 2, kBillboardAdditive | kBillboardSpins, "TINY"},  // 38 TinyPiece
    {0, 0, 5, 5, 0, 0, 0, 0, kBillboardShadow, "SHADOW"},  // 39 Shadow
}};
// clang-format on

}  // namespace

const EmitterDef* emitter_def(s32 type) {
    return type >= 0 && type < static_cast<s32>(kEmitters.size()) ? &kEmitters[static_cast<std::size_t>(type)]
                                                                  : nullptr;
}

const BillboardDef* billboard_def(s32 type) {
    return type >= 0 && type < static_cast<s32>(kBillboards.size()) ? &kBillboards[static_cast<std::size_t>(type)]
                                                                    : nullptr;
}

}  // namespace blasto
