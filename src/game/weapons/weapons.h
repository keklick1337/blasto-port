#pragma once

#include "game/weapons/weapon_links.h"
#include "game/weapons/weapon_state.h"
#include "game/world.h"

namespace blasto {

// Weapons, shots, damage and power-ups. Shots are actors flown by scripts (pistol, heatskr, flames ...); this part
// fires them, lights them, and says what happens when they hit. Everything that belongs to a player is kept per slot;
// a shot knows who fired it (Actor::shooter).
class Weapons final : public System {
public:
    explicit Weapons(World& world) : world_(world), links_(make_weapon_links(world)) {}
    void sync(StateIo& io) override;

    PlayerWeapons& player(int slot) { return players_[static_cast<std::size_t>(slot)]; }
    const PlayerWeapons& player(int slot) const { return players_[static_cast<std::size_t>(slot)]; }
    SharedWeapons& shared() { return shared_; }
    const SharedWeapons& shared() const { return shared_; }
    // What was drawn in the last tick, for the view.
    const WeaponPictures& pictures() const { return pictures_; }

    WeaponLinks& links() { return *links_; }
    void set_links(std::unique_ptr<WeaponLinks> links) { links_ = std::move(links); }

    // --- Phases ------------------------------------------------------------------------------------------------------
    void begin_tick();      // empties the pictures
    void update_effects();  // [8008B76C, 8008BECC] the reservations of costly effects, the ammo number
    void interrupt_while_paused();

    // --- A player's weapons -----------------------------------------------------------------------------------------
    void clear_triggers(int slot);                     // [8008B4F8] queued shots, double tap and locks
    void reset_for_new_game(int slot);                 // [8008B584] also after a death: full health, the pistol only
    void reset_for_menu(int slot);                     // [80093A8C]
    void drop_special_weapon(int slot);                // [8008B7A4] at the start of a level: it becomes a pickup
    void remove_special_weapon(int slot, s32 weapon);  // [8008B684] 0 = any
    void interrupt(int slot);                          // [8009191C] pause, cut scene: stops charging, clears the locks
    void stop_charge_effects(int slot);                // [8008BB14]

    // One frame of the fire control. Returns the code of the shot to fire, 0 = none.  // [8008D53C]
    s32 fire_control(int slot);
    void shoot(int slot, s32 code);  // [8008C050] fires with the arm in the firing pose
    void update_gun(int slot);       // [80091A7C] glow of the charge, lock-on markers; ends the reload
    void drop_egg(int slot);         // [8008FAAC] of the chicken the player rides
    void use_bonus_switch(int slot, EntityRef subject, s32 kind);  // [80082A10]

    // flags: 1 endless, 2 silent, 4 no remark.
    void give(int slot, s32 weapon, s32 ammo, s32 flags);             // [800942EC]
    void give_laser_upgrade(int slot);                                // [800927A0]
    void refill(int slot);                                            // [8009465C] health, ammo, fuel
    void apply_pending_health(int slot);                              // [80094EA8]
    s32 collect_powerup(int slot, Actor& powerup, s32 mode);          // [800949C0] result of the command
    Actor& spawn_powerup(int slot, s32 weapon, s32 ammo, s32 flags);  // [8008B6E4]

    // Tells the view what to show and makes the turning model: time 29A at the start. Returns 0 in the frames where the
    // picture is off.  // [800966DC]
    s32 draw_banner(int slot, Actor* model, s32 text, s32 time);

    int lock_count(int slot) const;  // [8008B424]
    void clear_locks(int slot);      // [8008B460]

    // --- Shots ------------------------------------------------------------------------------------------------------
    // Fires a shot from a bone of the shooter (`bone` counts only for weapons of enemies, others use the gun's bone);
    // `offset` replaces the muzzle. Null when the number is no shot.  // [8008E160]
    Actor* spawn_shot(Actor& shooter, s32 code, s32 bone = 0, const Vec3s* offset = nullptr);
    // Without a shooter: at the origin, for a script to place.
    Actor* spawn_shot(s32 code, const Vec3s& velocity);
    void update_shot(Actor& shot);           // [80091244] trail and glow, once per frame of the flight
    void explode_shot(Actor& shot);          // [80092290] effects at the end; tells the tagged object it hit
    void nuke_all_enemies(EntityRef cause);  // [80092018]
    bool find_target_again(Actor& shot);     // [80094430]
    Actor* find_nuke_shot(EntityRef of);     // [800969EC]
    // One of two costly effects at a time, for `frames`; false: both are taken.  // [8008B548]
    bool reserve_heavy_effect(s32 frames);
    s32 allocate_flame_stream();  // [8008CD6C]

    // --- Contacts ----------------------------------------------------------------------------------------------------
    // The collision of an actor found another one. `touched` takes damage and raises the events, `blocks` tells if the
    // other one is solid for it.
    void actor_touched(Actor& actor, Actor& other);                   // [8004B634] mode 0, everything but players
    bool actor_blocks(const Actor& actor, const Actor& other) const;  // mode 1
    void player_touched(int slot, Actor& body, Actor& other);         // [8004A5A0]
    bool player_blocks(int slot, const Actor& body, const Actor& other);

    void blow_off_joint(Actor& actor, s32 joint, s32 height);  // [8008BFAC]

    // --- Pictures ---------------------------------------------------------------------------------------------------
    WeaponPictures& draw() { return pictures_; }

private:
    s32 read_triggers(int slot);     // [8008D3B4]
    s32 fire(int slot, s32 weapon);  // [8008BB7C]
    void start_charge_sound(const WeaponDefinition& weapon);
    void acquire_lock(int slot);                                                                         // [8008D1FC]
    bool is_locked(int slot, EntityRef target) const;                                                    // [8008B484]
    void draw_locks(int slot);                                                                           // [8008D12C]
    void update_pistol_glow(int slot, s32 billboards);                                                   // [80090448]
    void update_special_glow(Actor& body, Actor& gun, s32 type, Rgb color, const Vec3i& pos, s32 size);  // [8009197C]

    enum class Search { Cone, Anywhere, ConeNotLocked };
    // Gives `direction` the length too, as the original does.
    Actor* find_nearest_target(const Vec3i& from, Vec3i& direction, s32 length, s32 mask, Search mode, int slot);
    // [8008DED0]
    Actor* find_aim_target(const Vec3i& from, Vec3i& velocity, s32 code, s32 widen);  // [8008DC60]
    s32 head_shot_height(const Actor& actor, s32 code, s32 damage);                   // [8008DB64]

    // The parts of spawn_shot.
    Actor* finish_shot(Actor& shot, Actor* shooter, s32 code, int slot);
    Vec3i scatter(Actor& shooter, const Vec3i& velocity);      // the direction with the enemy's error
    void check_muzzle(Actor& shot, Actor& shooter, int slot);  // wall between shooter and muzzle: script_int_a = 1
    s32 light_shot(Actor& shot, Actor* shooter, int slot, const WeaponDefinition& weapon, s32 code, bool under_water);
    void play_launch_sound(Actor& shot, Actor& shooter, int slot, const WeaponDefinition& weapon);
    void play_under_water(const Actor& shot, int slot);            // [8008E118]
    void boost(Actor& shot, s32 factor, s32 billboard, s32 size);  // [8008E060]
    void draw_bolt(Actor& shot);                                   // [8008FB78]
    void draw_marker(EntityRef target, int slot);
    bool fill_flame_gap(Actor& shot);                                                               // [80090A3C]
    s32 pistol_billboard(s32 type, const Vec3i& pos, s32 darken, s32 size, s32 charge, s32 level);  // [8008B8EC]

    void note_contact(int slot);
    void hit_player(int slot, Actor& body, Actor& shot, bool vulnerable);    // [8008C1D0]
    void hit_actor(Actor& actor, Actor& shot);                               // [8008C864]
    void start_frozen(Actor& actor, s32 long_version);                       // [8008C7F0]
    void play_impact(int slot, s32 range, s32 sound);                        // [8008C100]
    void play_enemy_hit(const Actor& actor, const Actor& shot, s32 weapon);  // [8008C6C4]
    void light(EntityRef who, s32 r, s32 g, s32 b);                          // script light
    void flash(EntityRef who, s32 r, s32 g, s32 b);                          // script flash

    int slot_of_shot(const Actor& shot) const;
    s32 frame() const { return world_.game().frame; }

    World& world_;
    std::unique_ptr<WeaponLinks> links_;
    std::array<PlayerWeapons, kMaxPlayers> players_{};
    SharedWeapons shared_{};
    WeaponPictures pictures_{};
    // Those of the guns are made when the actors move, after the picture of the tick: they are in the next one.
    std::vector<LockMarker> gun_markers_;
};

// Adds the part to a world: its system, phases and script commands.
void register_weapons(World& world);

}  // namespace blasto
