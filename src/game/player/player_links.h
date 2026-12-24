#pragma once

#include "game/world.h"

namespace blasto {

// What the player's code needs to know of a triangle.
struct Surface {
    Vec3s normal{};  // 4096 = 1
    u16 flags = 0;   // kind in bits 0..3, 0x20 low ceiling, number of a tag from bit 10 on
    u8 tag_id = 0;
    u8 tag_value = 0;
    s16 vertex_y[3]{};

    s32 kind() const { return flags & 0xF; }
    s32 tag() const { return static_cast<s16>(flags) >> 10; }
};

constexpr s32 kStepFallDead = 0x500;  // of anim_step(): he falls down dead

enum SurfaceKind : s32 {
    kSurfaceNone5 = 5,
    kSurfaceDeadly4 = 4,
    kSurfaceDeadly6 = 6,
    kSurfaceFire = 7,
    kSurfaceSlippery = 0xA,  // cannot be climbed or walked on with a babe
    kSurfaceKill = 0xF,
};

// Which triangle of an actor: the ones the collision found last.
enum class ContactSlot : s32 { Ground = 1, Wall = 2, Ledge = 3, Floor = 4 };

// What a ray found.
struct RayHit {
    s32 triangle = 0;  // key inside its cell, 0 = nothing
    EntityRef level{};
    s32 cell_x = 0;
    s32 cell_z = 0;
    explicit operator bool() const { return triangle != 0; }
};

// Everything the code of the player and the camera calls in other parts of the game, in one place. The standard one
// forwards to those parts; the comparison with the original gives answers recorded from it instead.
class PlayerLinks {
public:
    virtual ~PlayerLinks() = default;

    // --- Level and collision ---
    enum class Contact { None, Player, Actor };                      // what happens when it touches another actor
    virtual void move(Actor& actor, s32 mask, Contact contact) = 0;  // [8005B710]
    virtual bool contact_surface(const Actor& actor, ContactSlot slot, Surface& out) = 0;  // [800589CC]
    virtual RayHit cast_ray(const Vec3i& from, const Vec3i& direction, s32 kind) = 0;      // [80059A3C]
    virtual bool surface_of(const RayHit& hit, Surface& out) = 0;                          // [80058A8C]
    virtual void store_ground_normal(int slot, const Vec3i& normal) = 0;                   // for the motion on slopes
    virtual s32 water_height(s32 x, s32 z) = 0;                                            // [8006F2F4]
    virtual bool level_contains(const LevelInstance& level, const Actor& player, const Vec3i& pos) = 0;  // [80042DC8]
    virtual EntityRef find_tagged(s32 tag, s32 id) = 0;                                                  // [80080D58]
    virtual void apply_floor_force(Actor& player) = 0;                                                   // [800833A8]
    virtual void begin_loading() = 0;  // [D_800CCD0C = 1]
    virtual bool is_loading() = 0;

    // --- Animation ---
    virtual void anim_bank_select(Actor& actor, s32 set, s32 variant) = 0;             // [8007A3B4]
    virtual s32 anim_bank_use(Actor& actor, s32 set, s32 variant) = 0;                 // [8007A5EC] 1 ready, 0 loading
    virtual void anim_restart(Actor& actor, s32 anim) = 0;                             // [8007A814]
    virtual void anim_set(Actor& actor, s32 anim) = 0;                                 // [8007A8A4]
    virtual void anim_set_now(Actor& actor, s32 anim) = 0;                             // [8007A98C]
    virtual s32 anim_loop(Actor& actor, s32 anim, s32 speed, s32 blend) = 0;           // [8007AB54]
    virtual s32 anim_once(Actor& actor, s32 anim, s32 speed, s32 blend) = 0;           // [8007AC6C]
    virtual void upper_anim_set(Actor& actor, s32 anim) = 0;                           // [8007AD84]
    virtual void upper_anim_set_now(Actor& actor, s32 anim) = 0;                       // [8007AE04]
    virtual void upper_anim_restart_now(Actor& actor, s32 anim) = 0;                   // [8007A880]
    virtual s32 upper_anim_advance(Actor& actor, s32 anim, s32 speed, s32 blend) = 0;  // [8007AEEC]
    virtual s32 anim_speed(const Actor& actor) = 0;                                    // [8007B388]
    virtual s32 anim_blend_speed(const Actor& actor) = 0;                              // [8007B3B8]
    virtual s32 anim_first_frame(const Actor& actor, s32 anim) = 0;                    // [8007B3E8]
    virtual s32 anim_last_frame(const Actor& actor, s32 anim) = 0;                     // [8007B40C]
    // Plays a sound or a step when the animation passed a frame since `before`; `once`: not the same again.
    // [8004D3C4]
    virtual void anim_sound(Actor& player, bool once, s32 before, s32 now, s32 frame, s32 bank, s32 sound) = 0;
    virtual void anim_step(Actor& player, bool once, s32 before, s32 now, s32 frame, s32 step) = 0;
    virtual s32 surface_below(const Actor& actor) = 0;  // [8004D378]
    // Sizes of the character the actor uses now: width, height, depth of its body.  // [D_800C1CE8]
    virtual Vec3s body_size(const Actor& actor) = 0;
    virtual void apply_character_defaults(Actor& actor) = 0;  // [8005DA28]
    virtual void attach_shadow(Actor& actor) = 0;             // [80040038]

    // --- Weapons ---
    virtual s32 weapon_update(Actor& player) = 0;           // [8008D53C] shot to fire, 0 = none
    virtual void shoot(Actor& player, s32 shot) = 0;        // [8008C050]
    virtual void drop_egg(Actor& player) = 0;               // [8008FAAC]
    virtual void reset_weapons(Actor& player) = 0;          // [8008B584]
    virtual void update_weapon_effects(Actor& player) = 0;  // [80091A7C]

    // --- Effects ---
    virtual void jetpack_breaks(Actor& player) = 0;          // [part of 800414A4]
    virtual void jetpack_explodes(Actor& player) = 0;        // [part of 80046828]
    virtual void body_effects(Actor& player, s32 kind) = 0;  // [8008A550]

    // --- Sound ---
    static constexpr s32 kMainBank = -1;                                  // [8007798C]
    static constexpr s32 kEnemyBank = -2;                                 // [80077904]
    virtual void sound(s32 bank, s32 number) = 0;                         // [80073464 with -2, -2]
    virtual void sound_default_volume(s32 bank, s32 number) = 0;          // [80073464 with -1, -2]
    virtual void sound_on_actor(Actor& actor, s32 bank, s32 number) = 0;  // [80078204]
    // step: 0x100 left, 0x200 right, 0x400 landing, 0x500 falling dead; low bits: kind of the floor  // [80078260]
    virtual void footstep(Actor& player, s32 step) = 0;
    virtual void voice_hurt(Actor& player, s32 kind, s32 health) = 0;  // [80098ED4]
    virtual void voice_long_fall(Actor& player) = 0;                   // [800991F8]
    virtual void voice_climb(Actor& player) = 0;                       // [80099DF8]
    virtual void voice_event(Actor& player, s32 line, s32 yaw) = 0;    // [8009A4B0]
    virtual void voice_stop_centred() = 0;                             // [80097F9C when D_800CD150]
};

// Forwards to the parts of the game.
std::unique_ptr<PlayerLinks> make_player_links(World& world);

}  // namespace blasto
