#pragma once

#include "game/math/fixed.h"
#include "game/world.h"

#include <optional>
#include <string_view>

namespace blasto {

enum CheatFlag : s32 { kCheatTopShots = 0x4, kCheatFullCharge = 0x40, kCheatBigHealth = 0x80, kCheatLaser = 0x2000 };

// What the weapons ask of the other parts of the game, in one place. The standard one forwards to those parts; the
// comparison with the original answers from the oracle instead.
class WeaponLinks {
public:
    virtual ~WeaponLinks() = default;

    // --- Effects ---
    // Handles fit a byte of Actor::billboards; 0 = none. `holder`: the position is in the actor's space.
    virtual s32 billboard(s32 type, const Vec3i& pos, Actor* holder = nullptr) = 0;  // [8008810C]
    virtual void billboard_size(s32 billboard, s32 size) = 0;                        // [80087A90]
    virtual s32 billboard_get_size(s32 billboard) = 0;                               // [80087A58]
    virtual void billboard_color(s32 billboard, s32 r, s32 g, s32 b) = 0;            // [80087CB0]
    virtual bool billboard_get_color(s32 billboard, s32& r, s32& g, s32& b) = 0;     // [80087C40]
    virtual void billboard_pos(s32 billboard, const Vec3i& pos) = 0;                 // [800879F0]
    virtual void billboard_depth_bias(s32 billboard, s32 bias) = 0;                  // [80087584]
    virtual void billboard_hidden(s32 billboard, bool hidden) = 0;                   // [800877C4]
    virtual void billboards_destroy(s32 four_billboards) = 0;                        // [800878C0]
    virtual s32 emitter(s32 type, const Vec3i& pos, s32 count, s32 scale = 0) = 0;   // [80083C44]
    virtual void emitter_color(s32 emitter, s32 r, s32 g, s32 b) = 0;                // [800844E4]
    virtual void ribbon_to_player(Actor& from) = 0;                                  // [80091198]
    virtual void show_player_health(int slot) = 0;  // the bar stays for the next 70 frames  // D_800CD400 = 46

    // --- Level ---
    // Is there a wall between a point and point + direction? Tells the tagged object that is hit, as a shot does.
    virtual bool level_blocks(Actor& shot, const Vec3i& from, const Vec3i& direction) = 0;  // [80059A3C]
    virtual bool actors_block(Actor& shot, const Vec3i& from, const Vec3i& direction) = 0;  // [80059824, 8005B46C]
    // The tagged polygon the actor touched as a wall in this frame.  // [800589CC, 80080D58]
    virtual EntityRef tagged_wall(const Actor& actor, s32& argument) = 0;

    // --- Actors ---
    virtual Actor& create_actor(std::string_view model) = 0;   // [8003F728]
    virtual bool model_is_loaded(std::string_view model) = 0;  // [8003DEC4]
    // Place and rotation of a bone in the world, of the whole actor for bone 0.
    virtual Matrix bone_matrix(Actor& actor, s32 bone) = 0;                                             // [8004FD0C]
    virtual Vec3i transform_point(Actor& actor, const Vec3s& offset, bool add_position, s32 bone) = 0;  // [80095A90]
    virtual std::string_view model_name(const Actor& actor) = 0;  // "" without a model
    virtual s32 model_name_number(const Actor& actor) = 0;        // [8003ED60]
    virtual s32 aim_spread(const Actor& actor) = 0;               // [8007BE5C] 0 = default
    virtual s32 shot_damage(const Actor& actor) = 0;              // [8007C678] 0 = default
    // The spot where a pistol shot of this level kills. height 0: there is none.
    struct WeakSpot {
        s32 height = 0;
        s32 parameter = 0;
        s32 bone = 0;
        s32 color = 0;
    };
    virtual WeakSpot weak_spot(const Actor& actor, s32 level) = 0;  // [8007C2F8 .. 8007C478]
    // Own sound of the character for its shots, -1 = none.
    virtual s32 launch_sound(const Actor& actor) = 0;  // [D_801F28E0]

    virtual void renew_shadow(Actor& actor) = 0;  // [80040038]

    // --- Player ---
    virtual void player_die(int slot, s32 animation_set, s32 animation) = 0;  // [8004127C]
    virtual bool player_is_leaving(int slot) = 0;       // the death or exit animation runs      // D_800CCD08
    virtual void set_hazard(int slot, s32 hazard) = 0;  // 4 = killed by an enemy             // D_800CCCEC
    // Loads the animations for carrying a babe; true when they are there.                    // [8007A3B4, 8007A5EC]
    virtual bool carry_animations_ready(Actor& body) = 0;
    virtual bool mirror_controls(int slot) = 0;  // switches the mirror mode and tells it  // D_800CCFC4
    virtual u32 held_buttons(int slot) = 0;      // 0 while the controls are locked       // D_800CDE80
    virtual u32 previous_buttons(int slot) = 0;  // D_800CDC08
    virtual s32 cheat_flags() = 0;               // D_800100B8
    // Where the view of a player with the modern controls sends a shot; null: along the gun.
    virtual std::optional<Vec3i> view_direction(int /*slot*/, const Vec3i& /*from*/, s32 /*speed*/) { return std::nullopt; }
    // He aims with a crosshair and wants no help.
    virtual bool aims_exactly(int /*slot*/) { return false; }

    // --- Sound ---
    static constexpr s32 kDefault = -2;
    virtual s32 level_bank() = 0;                                                              // [8007798C]
    virtual s32 enemy_bank() = 0;                                                              // [80077904]
    virtual s32 play(s32 bank, s32 sound, s32 volume = kDefault, s32 pan = kDefault) = 0;      // [80073464]
    virtual void play_at(const Actor* actor, s32 bank, s32 sound) = 0;                         // [80078204]
    virtual void place_sound(const Actor& actor, s32 bank, s32 sound, s32 volume_change) = 0;  // [80078044]
    virtual void loop_on_actor(Actor& actor, s32 bank, s32 sound, s32 id, s32 frames) = 0;     // [8003CB50]
    virtual void stop_sound(s32 bank, s32 sound) = 0;                                          // [80075468]
    virtual s32 get_pitch(s32 bank, s32 sound) = 0;                                            // [800752C4]
    virtual void set_pitch(s32 bank, s32 sound, s32 pitch, s32 frames) = 0;                    // [8007514C]
    virtual s32 get_volume(s32 bank, s32 sound) = 0;                                           // [80074638]
    virtual void fade_sound(s32 bank, s32 sound, s32 volume, s32 frames) = 0;                  // [800744B0]
    virtual void interrupt_speech() = 0;  // when the hero is the one who speaks             // [80097FE0, 80097F9C]
    // Remarks of Blasto; each decides itself whether he says something.
    virtual void remark_player_hit(int slot, s32 weapon, s32 health_left) = 0;  // [80098ED4]
    virtual void remark_enemy_hit(int slot, s32 how, const Actor& enemy) = 0;   // [80099670]
    virtual void remark_shooting(int slot) = 0;                                 // [8009A178]
    virtual void remark_pickup(int slot, s32 what) = 0;                         // [8009927C]
    virtual void remark_situation(int slot, s32 number, s32 yaw) = 0;           // [8009A4B0]
};

std::unique_ptr<WeaponLinks> make_weapon_links(World& world);

}  // namespace blasto
