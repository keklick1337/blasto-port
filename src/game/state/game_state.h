#pragma once

#include "game/state/types.h"

namespace blasto {

// State shared by all players: the singleton of the original (D_800CDC9C) without the fields that belong to one player.
struct GameState {
    EntityRef self{};                 // port handle of this record
    s32 first_script = 0;             // 000 first ScriptInstance that runs on it, newest first; 0 = none
    s32 first_trigger = 0;            // 004 first Trigger, newest first; 0 = none
    s32 first_message = 0;            // 00C first Message, newest first; 0 = none
    EntityRef root_actors{};          // 044 first actor without a parent
    EntityRef all_actors{};           // 048 first of the list of all actors, newest first
    EntityRef groups{};               // 050 first group
    s32 frame = 0;                    // 060 frames since the level started, also while paused
    // 068 ? tested by scripts for 0 before they start something; never written by the kernel
    s32 scripts_blocked = 0;
    s16 chicken_count = 0;            // 06C chickens and eggs alive, counted by the scripts
    s16 map_level = 0;                // 06E level id + 1 = the map screen is open, 0 = closed
    s32 debug_88 = 0;                 // 088 ? debug switch
    s32 draw_models_enabled = 0;      // 098 0 = off
    s32 draw_level_enabled = 0;       // 09C 0 = off
    s32 level_tag4 = 0;               // 0A0 ? set by tag 4 of the level file
    s32 draw_distance = 0;            // 0A4 current draw distance of the level, moves toward draw_distance_target
    s32 far_distance = 0;             // 0A8 draw_distance + 7000: radius for loading and keeping cells
    Vec3i grid_start_pos{};           // 0B4 default start computed from the level grid
    s32 current_character = 0;        // 0C4 index of the character definition being filled by the script chardef
    Vec3s light1_dir{};               // 0C8 direction of light 1 (27000,-5000,5000)
    Vec3s light2_dir{};               // 0D0 direction of light 2 (-27000,-5000,-5000)
    Vec3s light3_dir{};               // 0D8 direction of light 3 (-5000,-5000,27000)
    s16 light1_color[3]{};            // 0E0 rgb of light 1 (165 each)
    s16 light2_color[3]{};            // 0E6 rgb of light 2 (0)
    s16 light3_color[3]{};            // 0EC rgb of light 3 (200,50,50)
    EntityRef script_object{};        // 0F4 ? object slot of the global scripts (episode text)
    s16 draw_actors_flag = 0;         // 10C ? set to 1 by the script GLOBAL
    s16 draw_static_models = 0;       // 10E 0 = rigid models are not drawn
    Vec3i reference_point{};          // 110 point set by command 89, distances are measured to it by command 88
    s16 unknown_120 = 0;              // 120 ?
    s16 error_flag = 0;               // 122 set when an error occurred
    s16 shadows_enabled = 0;          // 124 1 = ground shadows are drawn
    s16 unknown_128 = 0;              // 128 ? tested by scripts before sounds and effects
    s16 pickups_blocked = 0;          // 12A ? tested once by a script
    s16 background_red = 0;           // 12C current clear colour, moves toward the target
    s16 background_green = 0;         // 12E background green
    s16 background_blue = 0;          // 130 background blue
    s16 level_tag12 = 0;              // 134 ? value of tag 12 of the level file
    s16 water_red = 0;                // 136 water surface color; note order 136 r, 138 g, 13A b
    s16 water_green = 0;              // 138 water surface color
    s16 water_blue = 0;               // 13A water surface color
    s16 water_semi_transparent = 0;   // 13C 1 = water polygons are blended
    s16 water_blend_mode = 0;         // 13E PS1 semi transparency mode 0..3 of the water
    s16 water_anim_shift = 0;         // 140 shift applied to the ripple phase
    s16 water_enabled = 0;            // 142 1 = level has water
    s16 water_tint_red = 0;           // 144 full screen tint under water
    s16 water_tint_green = 0;         // 146 water second green
    s16 water_tint_blue = 0;          // 148 water second blue
    s16 water_tint_blend_mode = 0;    // 14A blend mode of the tint
    s16 level_tag20 = 0;              // 154 ?
    s16 level_tag21 = 0;              // 156 ?
    s16 babes_saved = 0;              // 15C babes saved in this level
    s16 babes_remaining = 0;          // 15E babes still to be saved in this level
    s16 enemies_killed = 0;           // 160 enemies killed in this level
    s16 enemies_remaining = 0;        // 162 enemies left in this level
    s16 paused = 0;                   // 164 menu, map or memory card screen open
    s16 messages_suppressed = 0;      // 166 not 0 = on-screen messages are not shown
    s32 continues = 0;                // 168 starts at 3
    // 16E low 6 bits: level id + 1 whose title or statistics are shown; 0x40 game over ...
    s16 title_state = 0;
    s32 game_time = 0;                // 170 frames while not paused: clock of cooldowns, respawns, effects
    s16 white_flash = 0;              // 174 darkens the whole picture: 4 x this is subtracted, 64 = black
    s32 always_draw_level = 0;        // 178 ? debug
    s32 draw_all_cells = 0;           // 180 ? debug
    s32 level_id = 0;                 // 184 level being played, 0..49
    s32 level_streaming_enabled = 0;  // 194 1 = cells are streamed in
    s32 debug_1b0 = 0;                // 1B0 ? switch set to 1 by the GLOBAL script
    s32 debug_1b4 = 0;                // 1B4 ? switch set to 1 by the GLOBAL script
    s32 debug_1b8 = 0;                // 1B8 ? switch set to 1 by the GLOBAL script
    s32 debug_1bc = 0;                // 1BC ? switch set to 1 by the GLOBAL script
    s32 sky_id = 0;                   // 1C0 0 BLACK 1..3 SPORT1-3 4 DESERT 5 SPIRE 6 CITY
    s32 prev_sky_id = 0;              // 1C4 sky being replaced, for reload detection
    s32 debug_1dc = 0;                // 1DC ? switch set to 1 by the GLOBAL script
    s32 sky_column_shift = 0;         // 1E0 horizontal scroll of the sky
    s32 sky_param_a = 0;              // 1E4 ?
    s32 sky_param_b = 0;              // 1E8 ?
    Vec3i start_pos{};                // 1F0 start position 0 of the level, or the checkpoint
    Vec3i start_pos_1{};              // 200 start position 1
    Vec3i start_pos_2{};              // 210 start position 2
    s32 start_yaws[3]{};              // 220 yaw of the three start positions
    s32 debug_22c = 0;                // 22C ? switch set to 1 by the GLOBAL script
    s32 debug_230 = 0;                // 230 ? switch set to 1 by the GLOBAL script
    s32 water_wave_amplitude = 0;     // 234 ? passed to 8006F5A8 at frame 30 and by a command (1)
    s32 hearing_range = 0;            // 23C distance of full sound volume, default 0xED8
    s32 debug_244 = 0;                // 244 ? switch set to 1 by the GLOBAL script
    s32 debug_24c = 0;                // 24C ? switch set to 1 by the GLOBAL script
    s32 debug_250 = 0;                // 250 ? switch set to 1 by the GLOBAL script
    s32 model_clip_distance = 0;      // 254 6000; 0xEE6B280 while level objects (BLO) are drawn
    s32 sound_update_disabled = 0;    // 258 ?
    s32 debug_25c = 0;                // 25C ? always 0
    // 260 level to change to: id | start<<6; -1 stay, -2 leave to the menu, -3 game won, -4 restart
    s32 next_level = 0;
    s32 danger_distance_min = 0;      // 290 1800
    s32 danger_distance_max = 0;      // 294 11500
    s32 danger_enemy_count = 0;       // 298 4
    s32 cheats_enabled = 0;           // 2D0 L2+R2 fly, doors open
    s32 seamless_level_change = 0;    // 2E0 1 = next_level is loaded beside the current one
    s32 level_to_unload = 0;          // 2E4 level id, -1 = none
    s32 target_background_red = 0;    // 2EC target clear color
    s32 target_background_green = 0;  // 2F0 target background green
    s32 target_background_blue = 0;   // 2F4 target background blue
    s32 draw_distance_target = 0;     // 2F8 target of A4
    s32 sky_brightness = 0;           // 2FC 0..0x80
    s32 sky_brightness_target = 0;    // 300 target of 2FC
    s32 draw_distance_step = 0;       // 30C change of draw_distance per frame (10)
    s32 level_change_ready = 0;       // 310 0 when a seamless load begins, 1 when the new level is there
    s32 keep_levels_loaded = 0;       // 318 1 = the old level is not unloaded
    // 31C not 0 = the player is not moved back outside of the level, no camera collision
    s32 actors_ignore_push = 0;
    s32 spawn_all_test = 0;           // 320 ? debug
    u8 babe_states[64]{};             // 430 by babe number: 0 not saved, 1 saved
    s32 ignore_required_flags = 0;    // 470 1 = placements are spawned whatever their flag
    s32 level_ending = 0;             // 474 the level is being left: the player takes no damage
    s32 blasto_nude = 0;              // 480 reward model BLASNUD; changes the ending
    s32 debug_flags = 0;              // 48C ?
    s32 reloading = 0;                // port 1.. = a player was set back, for so many ticks: nothing moves [D_800CCD0C]
    s32 cheat_flags = 0;              // port CheatFlag bits of the session [D_800100B8]
};

// GameState::next_level besides a level id.
constexpr s32 kNextLevelNone = -1;
constexpr s32 kNextLevelMenu = -2;
constexpr s32 kNextLevelWon = -3;
constexpr s32 kNextLevelRestart = -4;

// What the original kept once in its game singleton and a game with several players needs per player: the actor, the
// camera, input and lives. Scripts read these fields as fields of the game; the binding picks the slot (World::script_player).
struct PlayerState {
    Vec3i camera_pos{};               // 014 world position of the eye
    Vec3i view_scale{};               // 024 scale of the view matrix per axis, 4096 = 1
    s32 projection_distance = 0;      // port GTE H: field of view; 0 = the usual 240
    Vec3s camera_offset{};            // 034 smoothed offset in front of the eye (x, height, distance)
    Vec3s camera_rot{};               // 03C pitch, yaw, roll
    EntityRef actor{};                // 054 'player' in scripts: the Blasto actor
    EntityRef camera{};               // 058 the camera is an actor with scripts; its script_short_a is the camera mode
    s32 left_stick_x = 0;             // 070 -127..127 after the dead zone
    s32 left_stick_y = 0;             // 074 up is positive
    s32 right_stick_x = 0;            // 078
    s32 right_stick_y = 0;            // 07C
    // 090 MovementMode: 0 ground, 2 wading, 3 jetpack, 4 under water, 5 hanging on a ledge
    s32 movement_mode = 0;
    // 094 run speed of the movement mode: 0x119 walking, 0x134 swimming, jetpack or carrying
    s32 max_speed = 0;
    s16 water_tint_active = 0;        // 14C 1 = the full screen tint is drawn this frame
    s16 camera_under_water = 0;       // 14E
    s16 water_tint_forced = 0;        // 15A not 0 = tint on whatever the water
    s32 edge_guard_disabled = 0;      // 1EC not 0 = the edge guard is off
    s32 buttons = 0;                  // 2B4 raw pad buttons of this frame (PlayStation bits, as the scripts test them)
    s32 prev_buttons = 0;             // 2B8
    s32 circle_when_locked = 0;       // 2BC 1 = circle stays usable while the controls are locked
    s32 controls_locked = 0;          // 328 1 = cut scene, death or level exit: input is ignored
    s32 safe_position_index = 0;      // 42C newest entry of safe_positions
    s32 no_fall_damage = 0;           // 478 1 = the next landing does not hurt, then cleared
    s32 camera_above_water = 0;       // 484 1 = the camera is kept above the water surface
    EntityRef level{};                // 488 level part the player is in ('player_level' in scripts)
    s32 edge_guard_mode = 0;          // 490 0 off, 1 when walking, 2 always
    s32 default_camera_pitch = 0;     // 494 0x50
    s32 default_camera_yaw = 0;       // 498
    s32 default_camera_height = 0;    // 49C -1000
    s32 default_camera_distance = 0;  // 4A0 -1610
    s32 camera_pitch = 0;             // 4A4 wanted orbit
    s32 camera_yaw = 0;               // 4A8 relative to the player's yaw
    s32 camera_height = 0;            // 4AC above the target, negative is up
    s32 camera_distance = 0;          // 4B0 negative = behind the target
    s32 camera_turn_speed = 0;        // 4B4 part of the way per frame, /4096 (0x400)
    s32 camera_tilt_speed = 0;        // 4B8 0xC00
    s32 camera_follow_speed = 0;      // 4BC 0x400
    s32 camera_offset_speed = 0;      // 4C0 0x100
    s32 camera_use_target_yaw = 0;    // 4C4 1 = the camera starts behind the target
    s32 camera_jitter_filter = 0;     // 4D8 changes up to this size are ignored (2)
    s16 invisible = 0;                // 4DE invisibility power-up ('casper'): enemies aim with a random error
    s16 invulnerable = 0;             // 4E0 1 god mode or shield, 2 after a respawn ('newborn')
    s16 lives = 0;                    // 4E2 starts at 5, below 0 = game over
    s16 air = 0;                      // 4E4 air while diving, 2000 when full
    s32 controls_mirrored = 0;        // port 1 = left and right are swapped [D_800CCFC4]
    s32 connected = 0;                // port 1 = the slot is in use
    // port ring of the last places the player stood on (32C), for the return after a fall
    SafePosition safe_positions[16]{};
};

// PlayerState::movement_mode.
enum class MovementMode : s32 { Ground = 0, Unknown1 = 1, Wading = 2, Jetpack = 3, UnderWater = 4, Hanging = 5 };

}  // namespace blasto
