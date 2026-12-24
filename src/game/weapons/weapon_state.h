#pragma once

#include "game/input.h"
#include "game/weapons/weapon_table.h"

#include <array>
#include <vector>

namespace blasto {

constexpr int kLockTargets = 3;
constexpr int kFlameStreams = 32;

// The weapons of one player slot. The special weapon is held beside the pistol, which never runs out.
struct PlayerWeapons {
    s16 special_weapon = 0;       // D432 0 = none, else WeaponId
    s16 pistol_level = 0;         // D434 0..2
    s16 ammo = 0;                 // D436 shots left of the special weapon
    s16 big_health = 0;           // D430 1 = the maximum of the health is 8000 instead of 6000
    s16 pending_health = 0;       // D542 collected while invulnerable, added by apply_pending_health
    s16 endless = 0;              // D51A bit 0 of the pickup's flags: the next weapon follows when this one is empty
    s16 pistol_charge = -3;       // D51C above 0 frames of charging, below 0 frames of reload
    s16 special_charge = -3;      // D51E
    s16 pistol_queued = 0;        // D520 pressed during the reload
    s16 special_queued = 0;       // D522
    s16 flame_stream = 0;         // D528 stream of the flames being fired
    s16 ammo_display_timer = 0;   // D540 frames the number stays on the screen
    s32 update_frame = 0;         // D52C last frame the fire control ran
    s32 double_tap_active = 0;    // D534 1 = the bomb of the flame thrower or freezer is charging
    s32 special_press_frame = 0;  // D538
    s32 double_tap_frame = 0;     // D53C
    s32 trigger_state = 0;        // D5BC result of the last read of the buttons
    s32 recent_shot_index = 0;    // D548
    std::array<s32, 4> recent_shot_frames{};             // D0D70 at most four pistol shots in 15 frames
    std::array<EntityRef, kLockTargets> lock_targets{};  // F4858 of the heat seeker, newest first
    s32 lock_frame = 0;                                  // D5B4
    s32 lock_timer = 0;                                  // D5B8
    s32 banner_frame = 0;                                // CD438 frame of the dark phase of the weapon's name
    s32 hurt_until_frame = 0;                            // CCD9C no further damage by touch before this frame
    s32 hurt_check_frame = 0;                            // CCDA0

    s16 max_health() const { return big_health != 0 ? 8000 : 6000; }
    int locked_count() const;  // [8008B424]

    template <class Io>
    void sync(Io& io) {
        for (s16* value :
             {&special_weapon, &pistol_level, &ammo, &big_health, &pending_health, &endless, &pistol_charge,
              &special_charge, &pistol_queued, &special_queued, &flame_stream, &ammo_display_timer}) {
            io.sync(*value);
        }
        for (s32* value :
             {&update_frame, &double_tap_active, &special_press_frame, &double_tap_frame, &trigger_state,
              &recent_shot_index, &lock_frame, &lock_timer, &banner_frame, &hurt_until_frame, &hurt_check_frame}) {
            io.sync(*value);
        }
        io.sync(recent_shot_frames);
        io.sync(lock_targets);
    }
};

// The weapon state that belongs to the world, not to a player.
struct SharedWeapons {
    s16 shots_muted = 0;                           // D524
    s16 heavy_effect_a = 0;                        // D526 low byte: frames one of two costly effects still runs
    s16 heavy_effect_b = 0;                        //      high byte
    s32 last_flame_frame = 0;                      // D5C0
    s32 shot_counter = 0;                          // D5C4 smoke at every 8th rapid shot and every 6th flame
    s32 flame_frame = 0;                           // D5E8
    std::array<u8, kFlameStreams> flame_ages{};    // D2F98 0 free, bit 7 = had a flame this frame
    std::array<Vec3i, kFlameStreams> flame_pos{};  // F4878 last flame of each stream

    template <class Io>
    void sync(Io& io) {
        io.sync(shots_muted);
        io.sync(heavy_effect_a);
        io.sync(heavy_effect_b);
        io.sync(last_flame_frame);
        io.sync(shot_counter);
        io.sync(flame_frame);
        io.sync(flame_ages);
        io.sync(flame_pos);
    }
};

// What the original draws with primitives of its own in the frame: made again every tick, read by the view, not part of
// the state. Positions are those of the moment of drawing, before the movement of the same tick, like the picture of
// all actors.
struct BoltPicture {  // [8008FB78]
    EntityRef shot{};
    Vec3i pos{};
    Vec3i step{};    // one segment
    s32 length = 0;  // segments of the bright part
    s32 tail = 0;    // segments of the fading tail, 0 = none
    Rgb color{};
};
struct LockMarker {  // [8008CDB0]
    EntityRef target{};
    int slot = 0;  // player whose marker it is
};
struct RingPicture {  // [80094F70]
    Vec3i pos{};
    s32 radius = 0;
    s32 spread = 0;       // width of the outer band
    u32 inner_color = 0;  // below 0x100 a grey, else r<<24 | g<<16 | b<<8 | 1 = bright centre
    u32 outer_color = 0;
    s32 height = 0;
    s32 pulse = 0;
    s32 depth_offset = 0;
    bool jagged = false;  // the edge jumps up by `jitter` per corner
    std::array<s16, 17> jitter{};
    s32 source = 0;  // script that draws it: the same ring in the next tick
};
struct GlowDisc {  // [80094714]
    Vec3i pos{};
    s32 radius = 0;
    bool blue = false;
    s32 source = 0;
};
struct WeaponBanner {  // [800966DC] text in the middle of the canvas of 512 x 240
    int slot = 0;
    enum class Kind : u8 { Weapon, PistolLevel, LaserUpgrade } kind = Kind::Weapon;
    s32 value = 0;  // number of the weapon, or the level of the pistol from 1
    s32 y = 0;
    Rgb color{};
};

struct AmmoNumber {  // [8008BECC] shots left, in the middle of the upper edge
    int slot = 0;
    s32 ammo = 0;
    Rgb color{};
};

struct WeaponPictures {
    std::vector<BoltPicture> bolts;
    std::vector<LockMarker> markers;
    std::vector<RingPicture> rings;
    std::vector<GlowDisc> discs;
    std::vector<WeaponBanner> banners;
    std::vector<AmmoNumber> ammo;
};

}  // namespace blasto
