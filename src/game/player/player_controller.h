#pragma once

#include "game/camera/camera.h"
#include "game/math/angles.h"
#include "game/player/player_links.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"

namespace blasto {

// Animations of the player by set. Names say what the player does while they run.
namespace anim {  // set 0 on foot, and set 1 with a babe on the arms or riding
constexpr s32 kIdle = 0x00;
constexpr s32 kEdgeStop = 0x02;
constexpr s32 kStartWalk = 0x03;
constexpr s32 kStartRun = 0x04;
constexpr s32 kCrushed = 0x05;
constexpr s32 kRunBack = 0x06;
constexpr s32 kUse = 0x07;
constexpr s32 kHit = 0x08;
constexpr s32 kPush = 0x09;
constexpr s32 kDieFallen = 0x0A;
constexpr s32 kWalk = 0x0B;
constexpr s32 kShotFired = 0x0C;   // upper body
constexpr s32 kShotFired2 = 0x0D;  // upper body
constexpr s32 kStumble = 0x0E;     // also upper body: hurt
constexpr s32 kDie = 0x0F;
constexpr s32 kRun = 0x10;
constexpr s32 kRunJump = 0x11;
constexpr s32 kRunJumpAir = 0x12;
constexpr s32 kRunJumpLand = 0x13;
constexpr s32 kJump = 0x14;
constexpr s32 kFall = 0x15;
constexpr s32 kLand = 0x16;
constexpr s32 kTurnLeft = 0x17;
constexpr s32 kTurnRight = 0x18;
constexpr s32 kLongFall = 0x19;
constexpr s32 kStepLeft = 0x1A;
constexpr s32 kStepRight = 0x1B;
constexpr s32 kDodgeLeft = 0x1C;
constexpr s32 kDodgeRight = 0x1D;
constexpr s32 kWade = 0x1E;
constexpr s32 kWalkBack = 0x1F;
constexpr s32 kBackflip = 0x20;
constexpr s32 kHang = 0x21;
constexpr s32 kClimbUp = 0x22;
constexpr s32 kShuffleLeft = 0x23;
constexpr s32 kShuffleRight = 0x24;
}  // namespace anim

namespace swim {  // set 3
constexpr s32 kSurface = 0x00;
constexpr s32 kStroke = 0x01;
constexpr s32 kDiveDown = 0x02;
constexpr s32 kHurt = 0x03;
constexpr s32 kDrown = 0x04;
constexpr s32 kTurnRound = 0x05;
constexpr s32 kRest = 0x07;
constexpr s32 kGlide = 0x08;
constexpr s32 kSurfaceMove = 0x09;
constexpr s32 kUse = 0x0A;
constexpr s32 kStill = 0x0B;
constexpr s32 kHit = 0x0C;
constexpr s32 kSurfaceLeft = 0x0D;
constexpr s32 kSurfaceRight = 0x0E;
constexpr s32 kDodgeLeft = 0x10;
constexpr s32 kDodgeRight = 0x11;
}  // namespace swim

namespace jet {  // set 2
constexpr s32 kHover = 0x00;
constexpr s32 kRise = 0x03;
constexpr s32 kSink = 0x04;
constexpr s32 kBack = 0x05;
constexpr s32 kForward = 0x06;
constexpr s32 kRight = 0x0B;
constexpr s32 kLeft = 0x0C;
constexpr s32 kExplode = 0x0F;
}  // namespace jet

// Actor::anim_status
constexpr s32 kAnimStarted = -1;
constexpr s32 kAnimPlaying = 2;
constexpr s32 kAnimFinished = 3;

// Actor::contact_flags
constexpr s32 kContactLethal = 0x2;
constexpr s32 kContactCrushed = 0xA0;
constexpr s32 kContactFloor = 0x400;
constexpr s32 kContactFront = 0x800;
constexpr s32 kContactSides = 0x7000;
constexpr s32 kContactAnyWall = 0x7800;
constexpr s32 kContactHurt = 0x01000002;

constexpr s32 kNoWater = 0xFFFFFF;
constexpr s32 kNoRespawnHeight = 0x0FFFFFFF;

// request_game_exit
enum ExitReason : s32 { kExitCrushed = 2, kExitDied = 4, kExitFell = 8, kExitDrowned = 0x10 };

// Sound banks named by four characters.
constexpr s32 kBankBlasto = static_cast<s32>(id4("bl01"));
constexpr s32 kBankEffects = static_cast<s32>(id4("amfx"));

// The player's routines of actor.c for one slot, made anew for every use: it holds references into the World that are
// good for the current phase only.
class PlayerController {
public:
    PlayerController(World& world, int slot);

    void init();                                  // [8004A4A0]
    void update();                                // [8004AB10]
    void read_buttons(const PlayerInput& input);  // [800618E0]
    void raise_button_events();                   // [8003B468]

    void reset_safe_positions();      // [80040CE8]
    void clear_safe_positions();      // [80040CAC]
    void respawn(s32 reason);         // [80040DA0]
    s32 die(s32 anim_set, s32 anim);  // [8004127C]

private:
    // player_controller.cpp
    s32 restart_base_anim(s32 anim);                                 // [80040678]
    void set_idle_anim() { set_anim(anim::kIdle); }                  // [800406F4]
    void set_anim(s32 anim) { links.anim_set(self, anim); }          // [80040720]
    void set_anim_now(s32 anim) { links.anim_set_now(self, anim); }  // [80040750]
    s32 loop(s32 anim, s32 speed, s32 blend) { return links.anim_loop(self, anim, speed, blend); }
    s32 once(s32 anim, s32 speed, s32 blend) { return links.anim_once(self, anim, speed, blend); }
    s32 start_anim_set(s32 set, s32 anim, s32 fallback);   // [80041178]
    void set_state_flag(s32 before, s32 flag, s32 event);  // [800407BC]
    void raise(s32 event, s32 arg = 0) { world.scripts().raise_event(self.self, event, arg); }
    bool contact(ContactSlot which, Surface& out) { return links.contact_surface(self, which, out); }
    s32 contact_kind(ContactSlot which);  // -1 = nothing is touched
    bool used_surface(Surface& out);      // the switch or door he is using
    static s32 surface_yaw(const Surface& surface) { return heading_of(surface.normal.x, surface.normal.z); }
    void stop_velocity() { self.vel = {}; }
    void add_forward(Vec3i& target, s32 pitch, s32 yaw, s32 roll, s32 length);
    bool looking() const { return camera.script_short_a == static_cast<s16>(CameraMode::Look); }
    CameraMode camera_mode() const { return static_cast<CameraMode>(camera.script_short_a); }
    void set_camera_mode(CameraMode mode) { camera.script_short_a = static_cast<s16>(mode); }
    MovementMode mode() const { return static_cast<MovementMode>(state.movement_mode); }
    void set_mode(MovementMode mode) { state.movement_mode = static_cast<s32>(mode); }
    bool held(u32 buttons) const { return (static_cast<u32>(body.held) & buttons) != 0; }
    bool held_before(u32 buttons) const { return (static_cast<u32>(body.held_before) & buttons) != 0; }
    bool pressed(u32 buttons) const { return held(buttons) && !held_before(buttons); }
    bool carrying() const { return static_cast<bool>(self.mount); }
    Actor* jetpack() { return world.actor(self.jetpack); }
    void remember_normal(Vec3i& normal, ContactSlot which, EntityRef owner);  // [800405AC]
    bool reaches_for_ledge() const;
    bool wall_beside();
    void turn_to_ledge();
    void move_with_ledge();
    void move_climbing();
    void update_body_size();

    // buttons.cpp
    void add_stick_directions();
    void mirror_controls();
    void invert_pitch();

    // modern_controls.cpp
    void apply_view(const PlayerInput& input);
    void steer_by_view();
    void fly_by_view(s32 x, s32 y);
    void swim_by_view(bool moves, s32 way, s32 push);
    void aim_by_view();

    // respawn.cpp
    void record_safe_position();             // [80040A68]
    bool restore_safe_position(Vec3i& out);  // [80040BCC]
    void store_safe_position();

    // hazards.cpp
    void die_burning();                                // [80041130]
    void update_death();                               // [800413C4]
    void apply_hazard_damage(s32 anim_set, s32 anim);  // [800414A4]
    bool stop_at_edge();                               // [800409AC]
    void use_surface(const Surface& surface);          // [800408F4]

    // environment.cpp
    void update_environment();  // [80042EF0]
    void update_surface_hazard();
    void keep_inside_levels();
    void update_water_mode();
    void update_quicksand();
    void update_movement_mode();
    void enter_movement_mode();
    void look_around();
    void toggle_locked_camera();
    void update_weapon();

    // controls.cpp
    void read_controls();  // [80044194]
    void use_and_hit();
    void remember_used(const RayHit& hit);
    void control_ground();
    void steer_on_ground();
    void jump_on_ground();
    void choose_ground_speed();
    void guard_edge();
    void control_swimming();
    void steer_slowly();
    void control_at_surface();
    void control_diving();
    void swim_dodge(s32 left_anim, s32 right_anim, s32 speed);
    void use_in_water();
    // A floor just above the water in front of the player: pulls him up to it.
    bool climb_out_of_water(s32 reach, s32 pitch, s32 roll);
    void control_hanging();
    void control_flying();
    void hover();
    s32 dodge_in_flight(s32& left_flame, s32& right_flame);
    void choose_flight_anim(s32 speed, s32& left_flame, s32& right_flame);

    // ground_state.cpp
    void update_state();  // [80046828]
    void turn_body();
    void follow_wanted_yaw(s32 divisor);
    void turn_on_the_spot();
    void update_upper_anim();
    void turn_torso();
    void update_ground_state();
    void apply_wading_drag();  // [80040810]
    void floor_step(s32 step);
    void idle_state();
    void step_round();
    void wait_for_performance();
    void use_state();
    void push_state();
    void hit_state();
    void start_moving(s32 anim, s32 divisor, s32 step_frame, s32 next);
    void moving_state(s32 anim);
    void wade_state();
    void edge_stop_state();
    void sidestep_state(s32 anim, s32 step);
    void back_state();
    void run_back_state();
    void fall_off_backwards();
    void backflip_state();
    bool has_jetpack_fuel();
    // While the level ends nothing but a much deeper fall counts.
    bool fell_more_than(s32 height, s32 while_ending) const;
    bool start_jetpack_in_fall();
    bool take_off();
    void jump_state();
    void run_jump_state();
    void fall_state();
    void run_jump_air_state();
    void die_of_landing();
    void check_long_fall();
    void land_state(s32 anim, s32 blend);
    void hanging_state(s32 anim);
    void climb_up_state();
    void watch_death();
    void crushed_state();
    void die_state();
    void die_fallen_state();
    void long_fall_state();

    // swimming_state.cpp
    void update_swimming_state();
    void aim_swim_camera();
    void float_at_surface();
    void surface_when_high();
    void swim_dodge_state(s32 anim, s32 direction, s32 next);
    void update_flying_state();

    // special_state.cpp
    void update_special_anim();  // [80049EF4]
    void perform_idle();
    void sink_dead();

    World& world;
    GameState& game;
    PlayerSystem& system;
    PlayerLinks& links;
    const int slot;
    PlayerState& state;
    PlayerBody& body;
    Actor& self;
    Actor& camera;
};

}  // namespace blasto
