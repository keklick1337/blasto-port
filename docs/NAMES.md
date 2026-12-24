# Names

Readable names for the functions, globals and records of `BLASTO.EXE` as the decompilation (`src/blasto/*.c`) numbers them. A port of a function uses the name given here and mentions the address once in its comment, like `// [80042EF0]`. Names of state fields are in [`src/game/state/fields.def`](../src/game/state/fields.def), of script commands in [`src/game/script/commands.def`](../src/game/script/commands.def), of events in [SCRIPTING.md](SCRIPTING.md).

The meanings come from reading the code and its use by the scripts. A `?` marks a guess: when porting shows something else, correct the line here. `PS1:` marks code that only drives the console (ordering tables, disc, memory) and is replaced, not ported. Empty functions are left out.

- [Main loop](#main-loop)
- [Functions](#functions)
- [Globals](#globals)
- [Records](#records)

## Main loop

One frame of the original, in order (`game_main`, 80038E14). `World::tick` keeps the order of the steps that change state.

```
A. START (once)
 1 heap_init 8009B3A8(D_800D8178, 0x119800)
 2 allocate GameState (0x4E8 bytes, cleared); gs.30C=10, gs.260=0, D_800CDC9C = gs
 3 demo: if D_80010008[0] != 0 the first level is one of 1, 15, 17, 8 in turn and D_800CDDEC=1
 4 game_init 80038ADC: display 512x240, vblank callback, pad, VRAM, pools, loading screen, preload, volumes, global scripts, camera actor (update 80042174), player actor (update 8004A4A0), player animation banks, saved game 800A617C, colors, font

B. LEVEL START (repeated for every level)
 1 D_800CCDEC=0, D_800CDC4C=0 (pad unlocked), gs.60 (frame)=0
 2 ripple_table_init 8007CB94
 3 80055908 takes gs.260 (next_level) as gs.184 (level_id) and prepares the level change
 4 demo_load 80061D9C if D_800CDDEC==1
 5 level_create 8003AA70(gs.184) -> D_800CDC6C
 6 D_800CCCD0=-1, gs.90 (movement mode)=0, player.60 (carried babe)=0
 7 camera_reset_offsets 80060B98
 8 start script "surface" on the player 80062D60
 9 for each level in D_800CDC6C: 80067FC4 (load), pump disc until level.84 (state) != 0
10 n=0 (exit counter); 800776F4 wait until the sound loads are finished
11 8008B7A4 player_weapons_drop: back to the standard pistol
12 player_reset_collision 8003B92C
13 level_apply_start_info 8003A4E0 (player position, sky, colors)
14 gs.2E4=-1, gs.194=1, player velocity 224..22C=0, player.484 (hidden)=0, D_800CD044=D_800CD048=0, D_800CCE0C=0, player.27C (water)=0xFFFFFF, gs.318=0
15 camera_reset_offsets 80060B98, camera_reset_speeds 80060D08
16 gs.474=0, gs.164 (paused)=0, gs.260 (next_level)=-1

C. ONE FRAME (at most 30 per second; the counter gs.60 goes up at the end)
 1 level_update_atmosphere 8003A5F0 (draw distance, background, sky brightness ease to targets)
 2 seamless loading D_800CCD0C: cleared when nothing is loading any more, or after 451 frames
 3 primitive memory pointer = start of the buffer (PS1)
 4 level_update_portals 8003AE68 (load/unload neighbour level)
 5 8004D588 profiler, empty (PS1)
 6 ClearOTagR ordering table, select draw buffer (PS1)
 7 80052A40 finished-load callbacks
 8 texture_process_uploads 8003EB94
 9 80071F8C sound fades and sound callbacks
10 pump disc
11 if frame>=21 and next_level!=-1 and not gs.2E0: gs.328 (controls locked)=1
12 camera_build_view_matrix 8003AC8C(0,0,&D_801F4788): from frame 20 first pad_update 800618E0 and pad_raise_events 8003B468, then view matrix
13 800528C8, 800385C0 empty (PS1)
14 if frame>=20, not seamless loading, next_level==-1: 800A4F2C menu, HUD, messages, screen tint; advances gs.170 (game_time)
15 if D_800100B8 & 0x4000: draw_feedback_tint 80037CA4, other color every 256 frames
16 for each level: 80058024 spawn enemies, babes, items from placements (a slice per frame, 2000 in the first frames)
17 models_unload_unused 8003C3A8(0) every 128 frames; 8003C3A8(1) when the largest free block is below 120000 bytes
18 if not seamless loading and not paused: 80062E80 run all scripts (disabled = flag bit 0 are skipped)
19 memory_compact 8003B9D4(0) (PS1)
20 pump disc
21 if not seamless loading: actor_draw_tree 8003F114(&view, gs.44) (animation pose and drawing of all actors)
22 pump disc
23 if frame>=20 and (next_level==-1 or gs.2E0) and not seamless loading:
   23a 8008B76C heavy effects update (not while paused)
   23b pump disc
   23c 80084794 particle emitters: update and draw
   23d 8008552C empty
   23e 80088B58 screen sprites, health bar, billboards: update and draw
   23f 8008BECC ammo number of the HUD while its timer runs
   23g 80066E14 sky (x from camera yaw, y from camera pitch)
24 if seamless loading: sprite "LOADINS" at 384,192 size 92x32
25 if next_level==-1 or gs.2E0: level drawing 8006B7A0 (cells around the player; frame<20 also waits until they are loaded)
26 pump disc
27 if paused or seamless loading: 8009191C weapon_interrupt (stops charging, clears locks)
   else 27a 80058D3C clears contact bits, builds the collision lists
        27b 80041854 all actors: movement + collision, update callback (player, camera, enemies), deletion of removed actors
        27c 80058E7C moved(214) = pos - previous_pos; previous_pos = pos
28 8003C608 mask bits (PS1)
29 gs.64=0
30 8004D5D0 profiler bars, empty (PS1)
31 pump disc
32 8003DBF0 empty; 800A14A0 end of text drawing, swaps the text buffer
33 if fewer than 2 vblanks passed: VSync(0); D_800CDD20=0   -> 30 fps
34 pump disc
35 demo: sprite at 430,18 size 64x16
36 frame==12: stop the loading animation, display_set_mode 800402E8(512,240)
37 if n==0 and frame>=21: display_swap_and_draw 8004040C (so the picture stays still during the exit frames)
38 if D_800CCFCC: DrawSync, 800A5BB4 save game, D_800CCFCC=0
39 if gs.328==0 and SELECT pressed (mask 0x100) and gs.488 (player level) is set: gs.6E = level id + 1
40 if gs.6E != 0: 80092DF0 map screen (runs its own loop)
41 level_process_unload_request 80038A18 (gs.2E4)
42 if frame>100 and next_level (gs.260) != -1:
   a) gs.2E0 (seamless): more than 30 frames after D_800CDD2C: level_create, append to the list, 80067FC4 load, next_level=-1
   b) next_level == current level_id: next_level=-1 (request dropped)
   c) else: gs.474=1 unless D_800CCD08 (death/exit animation) runs; when nothing is loading and (no such animation, or lives<0 and continues==0):
        n==0: bit 0 (stop) on all scripts of the GameState; n>=5: level_remove_everything 80039E48; n++
43 D_800CCE0C = max(D_800CCE0C, 0)
44 gs.60 (frame) ++ ; repeat while n < 18

D. LEVEL END
 1 gs.4E0 (invulnerable)=0; stop the player script "ripples"
 2 models_unload_unused 8003C3A8(2)
 3 D_800CCE0C=0, D_800CDC6C=0, gs.328=0
 4 D_800CCE88 (start point) = next_level >> 6, or 0 when negative; next_level &= 0x3F when positive
 5 frame=0, player 360, 358 =0, player animation frames 2A4..2B0 =0
 6 800875E0 billboards_clear, 80083758 emitters_clear, 80054A00 empty
 7 next_level==-4: next_level = level_id (restart the level)
 8 next_level==-2 or -3: leave the loop
 9 loading_screen_show 80038984, screen_clear_black 80037C1C, continue at B

E. PROGRAM END
 1 free preload lists, close the vblank event
 2 next_level==-3: D_800100B4 = 2 normal ending, 3 when gs.480 (bonus) is set
 3 D_80010008[0]=0, game_shutdown 8009C808, executable_chain 8009C3AC("FRONTEND"): the menu is another program

Order that a port must keep: pad and view matrix (12) -> HUD (14) -> spawn (16) -> scripts (18) -> draw actors (21) -> effects (23) -> draw level (25) -> collision and update callbacks (27). The picture therefore shows the positions of the previous update.
```

## Functions

### actor.c

| Address | Name | Meaning |
|---|---|---|
| 80040678 | `player_restart_base_anim` | asks for anim set 0 and, when it is loaded, restarts the given anim on the player |
| 800406F4 | `player_set_idle_anim` | puts the player into the idle anim of the base set |
| 80040720 | `player_set_anim` | starts a player anim with blending from the current pose |
| 80040750 | `player_set_anim_now` | starts a player anim without blending |
| 80040780 | `clamp_int` | limits *value to low..high |
| 800407BC | `actor_set_state_flag` | sets a bit in state_flags and raises the event if it was not set last frame |
| 80040810 | `player_apply_wading_drag` | movement mode 2: vel x/z * 2500/4096 and move_speed * 2800/4096 |
| 800408F4 | `face_run_use_trigger` | runs the script trigger bound to a level face with x, y, z and the actor as arguments |
| 800409AC | `player_stop_at_edge` | edge guard: if the drop ahead is >= 1501 or bottomless, restores the previous position and returns 1 |
| 80040A68 | `player_record_safe_position` | adds the current position to the 16-entry safe ring when standing on harmless ground |
| 80040BCC | `player_restore_safe_position` | returns the newest valid safe position and steps the ring back |
| 80040CAC | `clear_safe_positions` | command 169: empties the safe position ring |
| 80040CE8 | `player_reset_safe_positions` | empties the ring and stores the current position as its first entry |
| 80040DA0 | `player_respawn` | puts the player back at a safe or start position and resets state; flags = reason, 4E = after death |
| 80041130 | `player_die_burning` | starts the burning death by running script "blashto" on the player |
| 80041178 | `player_start_anim_set` | requests an anim set and starts an anim of it, or a fallback anim of the base set |
| 8004127C | `player_die` | starts the player death with the given anim set and anim; negative anim = delay in frames |
| 800413C4 | `player_death_update` | keeps the death anim running, after 120 frames requests the exit "died" |
| 800414A4 | `player_apply_hazard_damage` | takes health for burning, lava or deadly surfaces and starts the matching death |
| 80041810 | `wrap_difference` | shortest signed difference a - b on a ring of size range |
| 80041854 | `actors_update` | per frame: moves all actors (platforms first), collides them, runs update functions, frees removed ones |
| 80041AA4 | `distance_squared` | squared 3D distance, 3FFF0001 if any axis is longer than 684C |
| 80041B8C | `distance_squared_horizontal` | squared distance in x and z with the same limit |
| 80041C48 | `angle_from_vector` | pitch and yaw of a direction vector |
| 80041CCC | `actor_add_velocity` | adds speed along pitch, yaw, roll to the actor's vel |
| 80041D04 | `lerp_fixed` | a + (b - a) * t / 4096 |
| 80041D28 | `lerp_angle` | lerp on the shortest way round a 4096-step circle |
| 80041DA0 | `lerp_position` | lerp of three s32 values with separate horizontal and vertical factors |
| 80041E30 | `lerp_offset` | lerp of an s16 vector towards an s32 target |
| 80041EC0 | `lerp_rotation` | lerp_angle for pitch, yaw and roll |
| 80041F44 | `camera_compute_follow_view` | wanted camera rotation and offset for the player's movement mode and stick |
| 80042174 | `camera_init` | creates the state of the camera actor with default pitch, yaw, height, distance and blends |
| 80042288 | `camera_update` | per frame camera: all modes, smoothing, collision with walls, water, shake, final eye position |
| 80042D9C | `face_normal_yaw` | yaw a face normal points to |
| 80042DC8 | `level_contains_point` | 1 if a world position is inside the bounds of a level part plus a margin of 5000 |
| 80042EF0 | `player_update_environment` | surface under the player, water, quicksand, movement mode and anim set, free look, firing |
| 80044194 | `player_read_controls` | turns stick and buttons into turning, running, jumping, use and melee for each movement mode |
| 80046828 | `player_update_state` | player state machine per anim: speeds, landing, fall damage, ledges, body yaw, upper body anim |
| 80049EF4 | `player_update_special_anim` | handles idle set 11, death set 13 and scripted sets 4 and 10 of the player |
| 8004A4A0 | `player_init` | sets size, collision, senses and start values of the player actor |
| 8004A5A0 | `player_collision_callback` | player against actor; mode 0 = touched (damage, pickup, ride), 1 = asks if the other is solid |
| 8004AB10 | `player_update` | update function of the player: respawn, environment, controls, state, anim, hazards |
| 8004B548 | `effect_update_timed` | ? moves an effect actor with actor collision only and removes it after 51 frames |
| 8004B5A4 | `projectile_update_until_wall` | ? moves a projectile, makes a wall impact and removes it on a hit or after 51 frames |
| 8004B634 | `actor_collision_callback` | actor against actor; mode 0 = touched (damage, events 5, 2, 10), 1 = asks if the other is solid |
| 8004BB00 | `actor_return_to_ground` | puts an actor that would leave its floor back to previous_checked_pos and sets state 40000 |
| 8004BBC8 | `actor_compute_aim_angles` | pitch and yaw from the actor to a target of kind 0 position, 1 angles or an actor, plus random error |
| 8004BE14 | `actor_drop_removed_turn_target` | if the turn target is being removed, keeps the current rotation as fixed angles |
| 8004BE64 | `actor_begin_update` | first update of a new actor: switches its update_function to actor_update |
| 8004BE8C | `actor_update` | update function of all other actors: senses, events, turning, aiming, anim, unloading when far |
| 8004D378 | `actor_surface_type_below` | low 4 flag bits of the floor face; without one the answer of the last call |
| 8004D3C4 | `anim_play_sound_at_frame` | plays a sound if the anim passed the given frame between old and new time |
| 8004D560 | `request_game_exit` | command 530: asks the main loop to leave the level with the given flags |

### actor_remap.c

| Address | Name | Meaning |
|---|---|---|
| 8004D5E0 | `model_number_vertices` | walks the skeleton nodes and gives vertices running numbers |
| 8004D6A4 | `model_remap_polygons` | rewrites vertex indexes of all 20 polygon types and patches texture page, palette and UV |
| 8004DA68 | `model_prepare_animated` | prepares a freshly loaded animated model: vertex numbers and textures |

### actordraw.c

| Address | Name | Meaning |
|---|---|---|
| 800942EC | `weapon_give` | gives a weapon with ammo to the player and runs script "getGun"; flag 2 = silent |
| 80094430 | `find_shot_target` | command 103: picks the actor a homing shot should follow, stored in object_a |
| 800944B8 | `find_nearest_special_powerup` | command 96: nearest PUZ666 / PUHS666 / PUCS666 actor whose type is not set |
| 800945B4 | `powerup_type_from_letter` | powerup type for the third letter of a model name, 29A = unknown |
| 8009465C | `refill_player` | command 541: full health, default ammo and full jetpack fuel |
| 80094714 | `draw_glow_disc` | draws an additive disc facing the camera, bright centre to black rim |
| 8009497C | `draw_glow_disc_command` | command 559: draw_glow_disc with script arguments |
| 800949C0 | `collect_powerup` | command 97: gives the powerup of the current actor to the player or tells its type |
| 80094EA8 | `apply_pending_health` | command 475: moves the collected health amount into the player's health |
| 80094F4C | `allocate_shot_id` | command 557: next free of 32 shot slots |
| 80094F70 | `draw_energy_ring` | draws a pulsing or lightning-like ring with inner and outer colours |
| 800957BC | `draw_energy_ring_command` | command 560: draw_energy_ring with script arguments |
| 80095800 | `load_effect_textures` | command 63: loads one of the seven effect texture sets |
| 80095830 | `fire_shot_command` | command 558: fires a weapon from the current actor with an offset |
| 80095888 | `load_weapon_textures` | command 101: loads the effect textures of a weapon |
| 800958B8 | `load_powerup_weapon_textures` | command 62: loads the effect textures of the weapon this powerup gives |
| 80095930 | `find_actor_by_model_suffix` | unused: finds an actor named like the argument plus the digits of the own model name |
| 800959F4 | `rotate_offset` | command 52: rotates vector_b by the actor's rotation into vector_a |
| 80095A90 | `actor_transform_point` | turns a local offset (optionally of a bone) into world space |
| 80095B34 | `local_to_world` | command 40: actor_transform_point on three script variables |
| 80095C48 | `is_disc_busy` | command 476: 1 while files are being read |
| 80095C94 | `actor_burst_bone` | hides one bone with scale 0 and makes the burst effect and scream (head shot) |
| 80095D6C | `actors_push_by_fan` | pushes or pulls all light actors along the axis of a fan, kills at the blades |
| 800961DC | `update_fan` | command 33: spins the fan texture and applies both air streams |
| 800962AC | `blend_light_colors` | command 34: sets up to three lights to a mix of two colours |
| 8009643C | `draw_gradient_line` | PS1: adds one tile primitive of the free-look frame |
| 80096514 | `draw_look_frame` | draws the view-finder frame while the player looks around freely |
| 800966DC | `draw_weapon_banner` | command 529: shows the name and turning model of a collected weapon |
| 800969EC | `find_nuke_shot` | command 92: finds a flying NUKE2 shot that no other actor deals with |

### anim.c

| Address | Name | Meaning |
|---|---|---|
| 80079C70 | `anim_bank_register` | enters frame file, character and slot of an animation bank |
| 80079D44 | `anim_banks_init` | registers the Blasto banks: 0 normal 1 carry 2 jetpack 3 swim 4+ specials 10 E 11 idle 13 deaths |
| 80079E88 | `player_anim_init` | anim_banks_init and first bank selection of the player |
| 80079EFC | `anim_load_done` | callback: marks the bank as loaded |
| 80079F20 | `anim_request_frames` | starts the asynchronous load of a bank |
| 8007A008 | `command_is_player_anim_bank_loaded` | command 247 |
| 8007A04C | `anim_bank_load` | loads the wanted bank by priority, replaces an unlocked one |
| 8007A228 | `character_threat` | strongest damage of an actor / 10, 0 when dead |
| 8007A334 | `anim_bank_set_lock` | writes the lock state of an animation bank |
| 8007A350 | `anim_bank_get_lock` | reads the lock state of an animation bank |
| 8007A368 | `anim_bank_lock` | locks a bank, returns the old state |
| 8007A390 | `anim_bank_unlock` | unlocks a bank, returns the old state |
| 8007A3B4 | `anim_bank_select` | asks for bank kind with index, returns 1 if accepted |
| 8007A5E0 | `anim_bank_reset` | sets 2D0 of an actor to -1 |
| 8007A5EC | `anim_bank_use` | switches an actor to a bank: 1 ready, 0 loading, -1 not requested, -2 locked |
| 8007A734 | `anim_stub_1` | PS1: empty |
| 8007A73C | `character_find` | index of a character definition by name, -1 none |
| 8007A814 | `anim_restart` | anim_set even if the animation is already running |
| 8007A838 | `anim_restart_immediate` | anim_set_immediate even if already running |
| 8007A85C | `anim_upper_restart` | anim_upper_set even if already running |
| 8007A880 | `anim_upper_restart_immediate` | anim_upper_set_immediate even if already running |
| 8007A8A4 | `anim_set` | starts an animation, blending from the current pose |
| 8007A98C | `anim_set_immediate` | starts an animation at its first frame without blending |
| 8007AA64 | `anim_set_at_offset` | starts an animation at a frame offset |
| 8007AB54 | `anim_advance_with_blend` | advances with given speed and blend speed; the carried babe follows through remap table D_800C3BF0 |
| 8007AC6C | `anim_advance` | advances the body animation (flag 1 = stop at the last frame), carried babe follows |
| 8007AD84 | `anim_upper_set` | starts an upper body animation with blending |
| 8007AE04 | `anim_upper_set_immediate` | starts an upper body animation without blending |
| 8007AE74 | `anim_upper_advance_with_blend` | advances the upper body with given speeds |
| 8007AEEC | `anim_upper_advance` | advances the upper body |
| 8007AF68 | `anim_frame_wrap` | body: keeps the frame inside first..last, sets the next frame, returns 1 when it looped |
| 8007B000 | `anim_upper_frame_wrap` | upper body: keeps the frame inside first..last, sets the next frame, returns 1 when it looped |
| 8007B098 | `anim_step` | body: state machine -1,0,1,2,3 and frame advance |
| 8007B1D4 | `anim_upper_step` | the same for the upper body |
| 8007B2E8 | `command_exchange_character_anim_speed` | command 215 |
| 8007B388 | `anim_get_speed` | animation speed of the character definition, 0x100 = 1 frame |
| 8007B3B8 | `anim_get_blend_speed` | blend speed of the character definition |
| 8007B3E8 | `anim_first_frame` | first frame of an animation |
| 8007B40C | `anim_last_frame` | last frame of an animation |
| 8007B430 | `anim_upper_first_frame` | first frame, upper body character |
| 8007B454 | `anim_upper_last_frame` | last frame, upper body character |
| 8007B478 | `anim_apply_root_motion` | moves the actor by the root node motion since the last frame, turned by its yaw |
| 8007B818 | `character_create` | new character definition with all default values, returns the index |
| 8007B9D4 | `characters_clear` | clears the names of all character definitions |
| 8007B9F8 | `command_character_begin` | command 463 |
| 8007BA30 | `command_character_set_health` | command 462 |
| 8007BA74 | `command_character_set_touch_damage` | command 461 |
| 8007BAB8 | `command_character_set_shot_spread` | command 445 |
| 8007BAFC | `command_character_add_animation` | command 460 |
| 8007BB40 | `command_character_set_anim_speed` | command 448 |
| 8007BB84 | `command_character_set_blend_speed` | command 447 |
| 8007BBC8 | `command_character_set_view_angle` | command 459 |
| 8007BC30 | `command_character_set_view_range` | command 458 |
| 8007BC74 | `command_character_set_touch_range` | command 457 |
| 8007BCB8 | `command_character_set_active_range` | command 456 |
| 8007BCFC | `command_character_set_shot_damage` | command 454 |
| 8007BD40 | `command_character_set_weapon` | command 455 |
| 8007BDF8 | `command_get_character_weapon` | command 80 |
| 8007BE5C | `character_get_shot_spread` | shot spread of an actor's character (58), 0 none |
| 8007BEA0 | `command_get_character_muzzle` | command 93 |
| 8007C0B0 | `command_character_set_attack_frames` | command 453 |
| 8007C130 | `command_character_add_anim_sound` | command 452 |
| 8007C16C | `command_character_set_size` | command 451 |
| 8007C210 | `command_character_set_velocity_retain` | command 450 |
| 8007C2B4 | `command_character_set_gravity` | command 449 |
| 8007C2F8 | `character_part_health` | body part value 0 (health), 0 when the part does not exist |
| 8007C378 | `character_part_value_1` | body part value 1 |
| 8007C3F8 | `character_part_value_2` | body part value 2 |
| 8007C478 | `character_part_color` | body part value 3 (color) |
| 8007C4F8 | `command_get_body_part_health` | unused command: character_part_health |
| 8007C52C | `command_get_body_part_value_1` | unused command: character_part_value_1 |
| 8007C560 | `command_get_body_part_value_2` | unused command: character_part_value_2 |
| 8007C594 | `command_get_body_part_color` | command 48 |
| 8007C5C8 | `command_character_add_body_part` | command 446 |
| 8007C630 | `actor_set_flags` | writes actor_flags (C8) |
| 8007C644 | `command_set_actor_flags` | command 154 |
| 8007C664 | `actor_get_flags` | reads actor_flags (C8) |
| 8007C678 | `character_get_shot_damage` | shot damage of an actor's character |
| 8007C6BC | `command_get_actor_flags` | command 153 |
| 8007C6E8 | `command_no_operation_444` | command 444, does nothing (animation list end) |
| 8007C6F0 | `command_no_operation_443` | command 443, does nothing (names an animation) |
| 8007C6F8 | `command_no_operation_442` | command 442, does nothing (names a color) |
| 8007C700 | `cutscene_cue_next` | index of the cue being written +1 |
| 8007C718 | `command_cutscene_cues_begin` | command 441 |
| 8007C800 | `command_cutscene_add_cue` | command 440 |
| 8007C968 | `command_cutscene_add_turn_cue` | command 439 |
| 8007CA34 | `command_cutscene_add_event` | command 438 |
| 8007CA90 | `command_cutscene_add_negative_event` | command 437 |
| 8007CAF4 | `command_cutscene_add_end_marker` | command 436 |
| 8007CB48 | `command_cutscene_cues_end` | command 435 |
| 8007CB94 | `ripple_table_init` | fills the 256 entry cosine table D_801F8AD8 for water ripples |
| 8007CBE4 | `absolute_quarter` | absolute value / 4 as a byte |

### audio.c

| Address | Name | Meaning |
|---|---|---|
| 800766C0 | `level_sounds_load_step` | state machine that loads the queued sound banks (VH + VHB) of a level one after another, then links them and starts pending music |
| 80076BF8 | `level_sounds_load_callback` | file-loaded callback: queues level_sounds_load_step for the next deferred call run |
| 80076C68 | `music_request_and_play` | selects the music of a level by name (sound table entry) and starts it when loaded |
| 80076C94 | `music_request_only` | selects and loads the music of a level by name but does not start it |
| 80076CBC | `script_music_play_index` | script command 654: play music of sound table entry ARG0 |
| 80076CF0 | `music_request_by_name` | looks the name up in level_sound_table; same track: fade back in, else change track |
| 80076D74 | `music_change_track` | stops the current music and starts loading the track of sound table entry a (queued if a load is running) |
| 80076EB8 | `music_buffer_allocate` | allocates once the buffer for the largest .MMD sequence file |
| 80076F54 | `music_load_step` | state machine: load music VH/VHB in 64K parts, then the .MMD sequence, then start it |
| 8007766C | `music_load_file_callback` | file-loaded callback for music_load_step |
| 800776C0 | `music_load_continue` | queues music_load_step without file data |
| 800776F4 | `audio_wait_until_loaded` | blocks until all level sounds and music have been loaded |
| 80077780 | `music_fade_out` | fades the music to volume 0 in a frames (-1 = 90) and marks it faded |
| 80077810 | `script_music_fade_out` | script command 492 |
| 8007784C | `music_fade_in` | fades the music back to its default volume in a frames (-1 = 90) |
| 800778C8 | `script_music_fade_in` | script command 491 |
| 80077904 | `sound_bank_enemy_id` | id of the enemy bank (en01..en04, enrb) of the current level (bank slot 2) |
| 8007793C | `sound_bank_ambient_id` | id of the ambient bank (am01..amvt) of the current level (bank slot 4) |
| 8007798C | `sound_bank_main_id` | id of the main effects bank (amfx, SHLL in menus) of the current level (bank slot 0) |
| 800779DC | `music_update_danger` | counts living enemies near the player, computes danger level 0..100 and passes it to the adaptive music; sets music variables 5 and 7 |
| 80077D28 | `sound_play_at_distance` | plays sound (bank, index) with volume attenuated by squared distance c |
| 80077DA0 | `sound_attenuate` | volume b reduced for squared distance a: b * hearing_range / (distance - 700), clamped to 0..b |
| 80077E70 | `script_sound_attenuate` | script command 484: result = sound_attenuate(ARG0, ARG1) |
| 80077EA4 | `sound_set_distance_volume` | sets volume of a sound from squared distance plus d percent |
| 80077F74 | `sound_set_volume_at_point` | sets volume of a sound for world point x,y,z (distance to player) |
| 80077FF0 | `sound_set_pan_at_point` | sets pan of a sound for world point x,y,z |
| 80078044 | `sound_position_on_actor` | sets pan and distance volume (+d percent) of a sound from an actor |
| 800780B8 | `sound_update_doppler` | changes pitch of a sound from the change of the actor distance (0x19C vs 0x1A0): doppler effect |
| 80078204 | `sound_play_on_actor` | positions sound (bank b, index c) on the actor and plays it |
| 80078260 | `sound_play_footstep` | plays a step/surface sound: flags low 4 bits = surface kind, bits 8+ = variant (1 based); actor NULL = player |
| 80078480 | `dialog_try_play` | random chance to play one of count voice clips (never repeats until all used), centred or at a world point; returns index or -1 |
| 80078824 | `voice_grunt_play` | random chance to play a grunt sound from a bank, stops the current positional dialog first |
| 800789D4 | `sound_play_random_at_point` | random chance to play one of n sounds at a world point |
| 80078B90 | `random_pick_unused` | random index 0..n-1 whose bit is not set in *mask nor in c; clears the mask when all are used |
| 80078C70 | `script_play_sound` | script command 657 |
| 80078CA4 | `script_play_sound_with_volume` | script command 630 |
| 80078CDC | `script_play_sound_with_volume_and_pan` | script command 629 |
| 80078D1C | `script_fade_sound_volume` | script command 513 |
| 80078D64 | `script_get_sound_volume` | script command 628 |
| 80078DA8 | `script_stop_sound` | script command 627 |
| 80078DD8 | `script_play_stream` | script command 631: play XA clip ARG1 of file ARG0 |
| 80078E14 | `script_set_category_volumes` | script command 658: effects, music, dialog volume |
| 80078E5C | `script_change_music_track` | script command 635 |
| 80078E84 | `script_get_music_variable` | script command 643 |
| 80078EB0 | `script_set_music_variable` | script command 642 |
| 80078EE0 | `script_set_music_danger` | script command 641 |
| 80078F08 | `script_get_music_danger` | not in the table; result = danger level of the music |
| 80078F2C | `script_get_music_layer_count` | script command 637 |
| 80078F58 | `script_set_music_layer` | script commands 638 and 640 |
| 80078FD4 | `script_get_music_layer` | script command 639: ARG2 selects channel / low / high |
| 800790A4 | `music_start_or_fade_in` | starts the loaded music or, if it already plays, fades it in |
| 80079138 | `script_start_music` | script command 653 |
| 80079158 | `script_stop_music` | script command 652 |
| 80079184 | `script_play_stream_alias` | script command 651: same as 631 |
| 800791C0 | `script_slide_sound_pitch` | script command 519 |
| 80079208 | `script_get_sound_pitch` | script command 518 |
| 8007924C | `script_get_enemy_sound_bank` | script command 650 |
| 80079270 | `script_get_ambient_sound_bank` | script command 649 |
| 80079294 | `script_get_main_sound_bank` | script command 648 |
| 800792B8 | `script_reverb_on` | script command 633 |
| 800792D8 | `script_reverb_off` | script command 632 |
| 800792F8 | `script_set_reverb` | script command 634: type, depth |
| 80079328 | `script_get_category_volume` | script command 644 |
| 80079364 | `level_sound_find` | index of name in level_sound_table, -1 if missing |
| 800793E0 | `loaded_bank_find_free` | free slot in loaded_banks[8] or -1 |
| 80079418 | `loaded_bank_find` | slot in loaded_banks[8] of the bank with id a or -1 |
| 80079460 | `sound_bank_file_name` | builds "&lt;four id characters>&lt;extension>" in buf |
| 800794B0 | `dialog_finished` | callback at the end of a centred voice clip: clears dialog_is_centred, raises event 0x29 with 0 on the player |
| 800794E8 | `dialog_set_verbosity` | sets how often the hero talks (0 = never, 10 = most) and derives the two waiting times |
| 80079538 | `script_set_verbosity` | script command 494 |
| 80079560 | `script_get_verbosity` | script command 493 |
| 80079574 | `sound_play_volume_sample` | plays a random bl01 sound as a sample when the effects volume is changed in the menu |
| 800795C4 | `sound_play_menu_sample` | plays a random SHLL sound (front end sample) |
| 80079614 | `sound_bank_largest_header` | size of the largest am*/en* .VH file (pool item size for bank headers) |
| 80079770 | `music_largest_header` | size of the largest music .VH file |
| 80079810 | `script_load_level_sounds` | script command 517 |
| 80079834 | `script_request_and_play_music` | script command 516 |
| 80079858 | `script_request_music_only` | script command 515 |
| 8007987C | `script_stop_all_voices` | script command 514 |
| 8007989C | `anim_range_find` | finds the AnimRange record with 8-bit animation id in animation set i |
| 80079934 | `anim_range_first_frame` | 12-bit first value of an anim range (callers subtract 1), -1 if missing |
| 80079974 | `anim_range_last_frame` | 12-bit second value of an anim range (callers subtract 1), -1 if missing |
| 800799B0 | `anim_range_add` | appends an AnimRange {id, first, last} to animation set i (CHARDEF script) |
| 80079ABC | `anim_hit_reaction_add` | appends a hit reaction record (4 x s16) to animation set i and returns it to be filled |
| 80079B80 | `anim_sound_add` | appends a frame sound {frame a, sound b} to animation set i; a = -1 replaces the first one |

### bground.c

| Address | Name | Meaning |
|---|---|---|
| 800671CC | `background_request` | request the sky model of a background by name or id |
| 8006732C | `command_set_background` | unused command 691 |
| 80067388 | `background_id_from_name` | index of a background name in D_800BFB2C |
| 80067408 | `command_set_clear_color` | unused command 537: PS1 clear colour of both draw buffers |
| 80067458 | `command_set_background_color` | unused command 489: current and target background colour, all levels |
| 80067504 | `command_set_view_distance` | unused command 488: view distance of the game and all levels |
| 80067564 | `texture_name_find` | find a level texture slot by name |
| 800675D0 | `texture_name_acquire` | find or allocate a texture slot by name and count the use |
| 800676A4 | `texture_name_release` | drop one use of a texture slot |

### boot.c

| Address | Name | Meaning |
|---|---|---|
| 8009C3AC | `executable_chain` | PS1: loads and starts another program (FRONTEND) |
| 8009C4A0 | `executable_load` | PS1: loads an executable file |
| 8009C5FC | `disc_read_sectors` | PS1: raw CD read with retry |
| 8009C7AC | `hardware_reset` | PS1: resets the hardware before chaining |
| 8009C808 | `game_shutdown` | stops sound, pad, callbacks and the CD before leaving the game |
| 8009C8C8 | `boot_stub_1` | PS1: empty |
| 8009C8D4 | `screen_fade_out` | fades the screen to black in 35 frames |
| 8009CAA8 | `boot_stub_2` | PS1: empty |

### cardai.c

| Address | Name | Meaning |
|---|---|---|
| 8009DBC8 | `card_screen_run` | runs the modal memory card screen until it is left; a0 0 = load, 1 = save; returns 1 if saved |
| 8009DE00 | `card_screen_navigate` | up/down/cross/triangle handling for exit, autosave and format buttons |
| 8009E078 | `card_screen_init_boxes` | prepares the rectangles of the screen |
| 8009E250 | `card_state_exit` | state 13: first call restarts, second call leaves the screen |
| 8009E298 | `card_stub` | empty |
| 8009E2A0 | `card_set_save_data` | stores save location, data pointer and size for the next save |
| 8009E2B8 | `card_state_detect` | state 0: looks for a card |
| 8009E340 | `card_state_access` | state 1: reads the card and chooses the next state |
| 8009E458 | `card_scan_files` | reads titles of all files and finds the Blasto save |
| 8009E6A4 | `card_convert_title` | title of a file as ASCII, or "Japanese Game" / "Unknown Game Type" |
| 8009E82C | `card_state_no_card` | state 2: no memory card in slot |
| 8009E9A0 | `card_state_choose` | state 3: goes to load, save, format or error state |
| 8009EAB4 | `card_state_full` | state 7: card is full |
| 8009EBE4 | `card_state_file_list` | state 9: list of files for deleting |
| 8009F3B4 | `card_state_delete` | state 8: delete file? |
| 8009F538 | `card_state_confirm_delete` | state 19: are you sure, then deletes |
| 8009F7A0 | `card_remove_save_record` | removes one save record from the file and writes it back, or deletes the file |
| 8009F8B4 | `card_state_unformatted` | state 4: offers to format the card |
| 8009FB2C | `card_state_formatted` | state 5: card is formatted |
| 8009FC3C | `card_state_format_failed` | state 6: cannot format card |
| 8009FD00 | `card_state_overwrite` | state 11: overwrite save X with Y? |
| 8009FE68 | `card_state_confirm_overwrite` | state 12: are you sure, then saves |
| 800A0080 | `card_state_done` | state 17: save or load completed |
| 800A018C | `card_state_load_stub` | state 14: empty (loading is done in the front end) |
| 800A0194 | `card_state_18_stub` | state 18: empty |
| 800A019C | `card_state_save` | state 15: save here? checks free space and an existing save |
| 800A0614 | `save_checksum_check` | sum of (byte + index) equals the header: sets and returns the valid flag |
| 800A0688 | `card_state_bad_data` | state 16: data is bad, cannot load |
| 800A0788 | `card_was_removed` | every 20 frames checks the card, 1 = removed |

### cd.c

| Address | Name | Meaning |
|---|---|---|
| 80051340 | `cd_init` | PS1: CdInit |
| 80051360 | `cd_open_file` | PS1: finds a disc file and returns a file record |
| 800513F0 | `cd_is_idle` | 1 if no file read is queued |
| 800513FC | `cd_find_file_sector` | PS1: first sector of a disc file, 0 if missing |
| 80051440 | `cd_wait_for_loads` | blocks until all file reads and deferred calls are finished |
| 80051488 | `cd_queue_advance` | removes the finished read and moves the one with the highest priority to the front |
| 80051628 | `cd_queue_retry` | PS1: restarts the current read after a disc error |
| 800516DC | `cd_queue_update` | PS1: drives the read queue (seek, read, callbacks); called many times per frame |
| 80051A1C | `cd_queue_add` | appends a read request |
| 80051B88 | `file_read_async` | reads size bytes at offset of an open file and calls fn(buffer, argument) |
| 80051E0C | `cd_on_sectors_read` | PS1: read callback of the buffered three-step read |
| 800520AC | `cd_on_direct_read` | PS1: read callback of the direct read |
| 80052188 | `cd_start_read` | PS1: starts the read of the current request |
| 800524A0 | `cd_on_seek_done` | PS1: seek finished |
| 80052520 | `cd_on_setloc_done` | PS1: position set, starts the seek |
| 800525E4 | `cd_start_seek` | PS1: positions the drive for the current request |
| 800526D0 | `file_load_part_async` | loads the first c bytes of a named file and calls fn(buffer, b) |
| 80052780 | `file_load_async` | loads a whole named file and calls cb(buffer, b) |
| 800528C8 | `cd_stub` | empty |
| 800528D0 | `cd_queue_cancel` | drops all requests not started yet, calling their cancel functions |
| 80052980 | `script_cd_ready` | script command 636: result = 1 |
| 80052990 | `level_file_path` | "LEVEL1\&lt;extension>\&lt;name>.&lt;extension>" in a static buffer |
| 800529D8 | `deferred_call_add` | registers function a(b, c) to run at the next deferred_calls_run |
| 80052A38 | `deferred_call_remove` | frees a deferred call slot |
| 80052A40 | `deferred_calls_run` | runs the registered functions once, returns how many ran |
| 80052BB8 | `deferred_calls_count` | number of registered functions |
| 80052BF8 | `debug_printf` | empty in the release |
| 80052C10 | `file_size` | size of a named file, 0 if missing |
| 80052C6C | `cd_has_buffered_request` | 1 if a queued read already has its buffer |

### cdload.c

| Address | Name | Meaning |
|---|---|---|
| 80052CAC | `object_is_alive` | 1 if the pointer is the game state or still in the actor, level, group or two other object lists |
| 80052DB4 | `model_load_finish` | deferred: gives loaded model data to its owner function and raises event 1 on the owner |
| 80052F70 | `model_load_callback` | file-loaded callback: queues model_load_finish |
| 80052FC8 | `model_load_request` | starts loading file name for object a; calls c(data, b) later; owner 0x13 = load tag |
| 80053198 | `script_tree_change_pause` | adds or removes one pause count for a script instance, its siblings and children |
| 80053230 | `script_pause_own_scripts` | script command 610: changes pause count of the scripts of this object |
| 8005326C | `actor_tree_find` | searches target in an actor tree |
| 800532DC | `script_print_self` | debug command, prints nothing in the release |
| 800532FC | `script_find_self_in_tree` | script command 106: result = this actor if it is in the root tree, else 0 |
| 80053334 | `script_is_detached` | script command 105: result = 1 if this actor is not in the root tree |
| 80053370 | `script_get_entry_byte12` | script commands 431 and 433: byte 0x12 of entry ARG0 of the table at 0x60 |
| 800533A8 | `script_get_entry_byte13` | script command 432 |
| 800533E0 | `script_get_entry_byte10` | script command 430 |
| 80053418 | `script_get_entry_byte11` | script command 429 |
| 80053450 | `script_get_entry_flags_high` | script command 428: bits 20..23 of word 0x0C |
| 80053490 | `script_get_entry_flags_low` | script command 427: bits 0..9 of word 0x0C |
| 800534CC | `script_get_entry_flags_middle` | script command 426: bits 10..19 of word 0x0C |
| 8005350C | `script_get_entry_word18` | script command 425: s16 at 0x18 |

### cdstream.c

| Address | Name | Meaning |
|---|---|---|
| 80097D90 | `stream_open` | PS1: takes over the CD for XA playback |
| 80097E00 | `stream_close` | PS1: stops XA playback and gives the CD back |
| 80097E5C | `stream_start_clip` | starts XA (sector, channel) or queues it behind the playing clip when a2 is set |
| 80097F38 | `stream_pause` | PS1: pauses the clip |
| 80097F70 | `stream_resume` | PS1: continues a paused clip |
| 80097F9C | `stream_stop` | stops the clip, volume 0, clears the queue |
| 80097FE0 | `stream_is_playing` | 1 while a clip plays |
| 80097FEC | `stream_is_open` | 1 while the CD is in streaming mode |
| 80097FF8 | `stream_get_position` | sectors played since the clip start (steps of 32) |
| 80098004 | `cd_time_to_sector` | PS1: minute/second/frame to sector |
| 80098084 | `cd_sector_to_time` | PS1: sector to minute/second/frame |
| 8009815C | `stream_queue_clear` | empties the ring of queued clips |
| 80098190 | `stream_on_sector` | PS1: data ready callback: position, end of clip, next clip |
| 8009836C | `stream_send_position` | PS1: sends a CD command with a position and resets the clip position |
| 800983BC | `cutscene_cue_reached` | raises global event 0x1002D for all cues at this position, waits for the next cue; at the end fades the music in |
| 8009858C | `script_play_cutscene` | script command 647 |
| 80098784 | `script_set_cutscene_actor` | script command 512 |
| 800987AC | `script_get_cutscene_actor` | script command 511 |

### display.c

| Address | Name | Meaning |
|---|---|---|
| 800400EC | `vram_clear_area` | PS1: fills a VRAM rectangle |
| 80040168 | `display_init` | sets up both draw and display environments for width x height |
| 800402E8 | `display_set_mode` | changes the resolution of both buffers |
| 8004040C | `display_swap_and_draw` | waits for the GPU, shows the finished buffer and draws the ordering table |
| 800404DC | `display_swap_loading` | the same for the loading screen |
| 800405AC | `vector_to_actor_space` | rotates a vector by the rotation of an actor |

### draw.c

| Address | Name | Meaning |
|---|---|---|
| 8003EE40 | `vblank_callback` | counts vblanks; while loading animates the Blasto sprites of the loading screen |
| 8003F114 | `actor_draw_tree` | draws an actor, its children and siblings: matrices, visibility, lights, animated or static model |
| 8003F728 | `actor_create` | takes an actor from the pool, links it, loads the model by name and sets all defaults |
| 8003FBF8 | `actor_remove` | mode 0 marks, 1 finishes the removal (sounds, effects, placement, event 0x2B, memory), 2 marks with siblings |
| 80040038 | `actor_attach_shadow` | asks for a ground shadow (field CC = 0x29A) |
| 800400C0 | `command_attach_shadow` | command 35 |

### drawblf.c

| Address | Name | Meaning |
|---|---|---|
| 80062540 | `message_send` | adds a message (sender, type, arguments) to an object, then raises event 0 on it |
| 8006776C | `level_textures_acquire` | get texture slots for all textures of a level |
| 80067804 | `level_textures_release` | release the texture slots of a level |
| 80067880 | `load_priority_highest` | priority callback, always 1000000 |
| 8006788C | `level_header_parse` | parse the BLF header: grid, cells, objects, markers, links, textures; computes the level offset |
| 80067F78 | `level_header_callback` | PS1: CD read callback, queues level_header_parse |
| 80067FC4 | `level_load` | open a BLF file and request header, items, sounds and music of a level |
| 8006833C | `level_sizes_set` | set the header size of each level (64 values, D_801F7300) |
| 80068368 | `cell_load_request_free` | free a cell load request |
| 800683B0 | `cell_load_priority` | load priority of a cell from the distance to the player |
| 800684DC | `cell_block_load_priority` | load priority of a 2x2 block of cells |
| 800685F8 | `cell_load_finish` | store a loaded cell in its cache slot and set the cell state |
| 8006885C | `cell_load_callback` | PS1: CD read callback, queues cell_load_finish |
| 8006888C | `cell_is_empty` | 1 when the cell is outside of the grid or has no data |
| 80068910 | `cell_request_load` | request one cell from the disc |
| 80068AE4 | `cell_block_first_missing` | first cell of a 2x2 block that is not loaded |
| 80068BC4 | `cell_block_last_missing` | last cell of a 2x2 block that is not loaded |
| 80068C98 | `cell_block_read_size` | bytes to read for the missing cells of a block |
| 80068DB8 | `cell_block_full_size` | bytes of the whole block with textures |
| 80068E78 | `cell_block_count_missing` | number of cells in a block that are not loaded |
| 80068F54 | `cell_block_load_finish` | split a loaded block into its cells and fill the cache slots |
| 800694E0 | `cell_block_load_callback` | PS1: CD read callback, queues cell_block_load_finish |
| 80069530 | `cell_block_request_load` | request a 2x2 block of cells with one read |
| 80069804 | `cell_textures_load_finish` | cell textures were read: set the cell state to textures read |
| 80069954 | `cell_textures_load_callback` | PS1: CD read callback, queues cell_textures_load_finish |
| 800699A0 | `cell_texture_load_priority` | load priority of cell textures from the distance to the player |
| 80069AC4 | `cell_request_textures` | request the missing textures of a cell |
| 80069CD8 | `cell_slot_free` | free everything of a cache slot: textures, tagged surfaces, data, upload buffer |
| 80069F2C | `cell_slot_release` | release a cache slot depending on its cell state; 0 = busy, 1 = done, 2 = was empty |
| 8006A0E4 | `background_set_color` | set the clear colour |
| 8006A110 | `cell_prepare` | make a loaded cell usable: textures, tagged surfaces with scripts, collision planes |
| 8006ADDC | `level_update_cells` | per frame: request cells around the player (radius 5 cells), finish loads, upload textures |
| 8006B390 | `level_unload_far_cells` | unload cells that are far from the player, or all cells of a level |
| 8006B7A0 | `level_draw` | draw all visible cells of all visible levels, water included; before that it puts the eye above and behind the player in the first 20 frames, and runs the camera ten times while D_800CCD0C is set |
| 8006C9FC | `command_rebuild_water_table` | unused command 573: rebuild the water wave table from water_wave_amplitude |
| 8006CA28 | `command_set_height_clip` | unused command 606: clip level triangles outside of a height range |
| 8006CA4C | `command_disable_height_clip` | unused command 605 |
| 8006CA64 | `cell_slot_get` | cache slot of a cell if that cell is loaded there |
| 8006CB70 | `command_set_level_visible` | command 490 |
| 8006CC20 | `cell_draw_triangles_height_clipped` | draw gouraud triangles of a cell cut at the height range |
| 8006DEA8 | `cell_draw_textured_triangles_height_clipped` | draw textured triangles of a cell cut at the height range |

### effectcmd.c

| Address | Name | Meaning |
|---|---|---|
| 80081E8C | `cmd_set_part_color` | Script 31: colour of a part |
| 80081EDC | `cmd_set_part_color_trail` | Script 30: colours parts x-8..x, each halved per step (running light) |
| 8008200C | `cmd_get_part_color` | Script 29: reads the colour of a part |
| 800821B0 | `cmd_get_part_center` | Script 27: average centre of all polygons of a part in the world |
| 800824A4 | `cmd_get_part_polygon_center` | Script 25: centre of the n-th polygon of a part |
| 80082698 | `cmd_set_part_solid` | Script 26: clears or sets the "not solid" flag of a part |
| 80082728 | `cmd_get_part_polygon_normal` | Script 24: unit normal of the n-th polygon of a part |

### effects.c

| Address | Name | Meaning |
|---|---|---|
| 80082BD4 | `actor_set_velocity_to_point` | Velocity towards a point with given speed; result = frames needed, 0 = already there |
| 80082EC0 | `cmd_move_to_path_point` | Script 76: velocity to the n-th path point of the object's model |
| 80082F64 | `cmd_move_to_position` | Script 55: velocity to a position |
| 80082FD0 | `cmd_get_level_value` | Script 545: reads a value shared in the level part |
| 80083000 | `cmd_set_level_value` | Script 544: writes a value shared in the level part |
| 80083030 | `tagged_polygons_wave` | Moves the corners of a part up/down and sideways by sines (liquid surface) |
| 80083364 | `actor_get_floor_polygon` | Polygon under the actor when it stands, else a dummy with surface kind 14 |
| 800833A8 | `player_apply_floor_force` | Adds conveyor/current velocity (CONDIRX/Y/Z) and "splosh" splashes to the player |
| 8008361C | `cmd_animate_liquid_surface` | Script 14: orange colour, flicker of texture and waves of a part (SURF) |
| 800836EC | `cmd_get_constant_250000` | Unused script command: result = 250000 |
| 80083700 | `emitter_destroy` | Frees the slot, texture reference and particles of an emitter |
| 80083758 | `emitters_clear` | Frees all emitters |
| 800837D0 | `particle_fade_color` | Subtracts (or adds) a step from the particle colour with clamping and writes it |
| 80083890 | `emitter_resolve_texture` | Finds the texture, computes frame size and random frame per particle; gives up after 61 tries |
| 80083C00 | `color_vary` | value * (1 + shade * 40 / 4096) clamped to 0..255 |
| 80083C44 | `emitter_create` | Creates an emitter of a type with up to 32 particles at a position; returns handle 1..32 or 0 |
| 80084424 | `emitter_set_pos` | Moves an emitter |
| 800844A0 | `emitter_set_frames_left` | Sets how many frames the emitter still lives |
| 800844E4 | `emitter_set_color` | New base colour with random shade for all particles |
| 80084658 | `particle_begin_quad` | PS1: builds the textured quad of a particle: colour, blend, uv |
| 80084794 | `emitters_update_and_draw` | Per frame: moves, respawns and draws all particles in screen space |
| 800853B4 | `cmd_create_emitter` | Script 596 |
| 8008541C | `cmd_set_emitter_color` | Script 594 |
| 8008545C | `cmd_set_emitter_view_distance` | Script 595: distance from the camera at which the emitter ends |
| 80085498 | `cmd_set_emitter_pos` | Script 500 |
| 800854E4 | `cmd_set_emitter_frames_left` | Script 499 |
| 80085514 | `cmd_get_buttons` | Script 495: result = buttons held now |
| 80085534 | `rigid_model_free` | Frees an unused rigid model, its mesh and texture references |
| 80085774 | `rigid_model_load` | Registers a loaded BLO mesh as a model: copies it, resolves textures, fixes polygons |
| 80085AE4 | `actor_draw_rigid_mesh` | Draws an actor's rigid mesh, whole or clipped between two heights |
| 80085CE4 | `cmd_tint_mesh` | Script 85: sets one colour and/or semi transparency on all polygons of the mesh |
| 80085E34 | `cmd_shatter_mesh` | Script 84: one step of breaking the mesh into triangles; result 1 = all are on the floor |
| 80086430 | `actor_free_own_mesh` | Frees the actor's private mesh copy |
| 80086474 | `cmd_free_own_mesh` | Script 83 |
| 8008649C | `actor_ride_platform` | Adds movement and turning of the platform the actor stands on |
| 8008674C | `cmd_get_mesh_unknown_b0` | Script 71 (unused): value 0xB0 of the mesh |
| 80086798 | `matrix_direction_angles` | Pitch and heading of a vector turned by a matrix |
| 8008684C | `direction_to_angles` | Pitch and heading of a direction vector |
| 800868B4 | `matrix_forward_angles` | Angles of the matrix' z axis |
| 800868FC | `matrix_down_angles` | Angles of the matrix' y axis |
| 80086944 | `camera_bearing_degrees` | Angle 0..360 of a world point around the camera, for sound pan |
| 80086A70 | `cmd_get_camera_bearing` | Script 550 (unused) |
| 80086AAC | `camera_get_right_vector` | x and z of the camera's right direction, cached per frame |
| 80086B9C | `project_triangle` | PS1: projects 3 points, returns nearest or last depth |
| 80086C34 | `project_fourth_point` | PS1: projects the 4th point of a quad |
| 80086C54 | `quad_set_texture_rect` | PS1: uv of a textured quad from its first corner and size |
| 80086C98 | `project_textured_quad` | PS1: projects 4 points into a POLY_FT4, returns depth |
| 80086D5C | `project_gouraud_quad` | PS1: projects 4 points into a POLY_G4, returns depth |
| 80086E20 | `project_textured_triangle` | PS1: projects 3 points into a POLY_FT3, returns depth |
| 80086EC4 | `vector_length_squared` | x*x + y*y + z*z |
| 80086F00 | `vector_length` | Integer length |
| 80086F54 | `cmd_vector_length` | Script 498 (unused) |
| 80086F9C | `vector_normalize` | Unit vector (0x1000 = 1, coarse), returns the old length |
| 80087050 | `vector_set_length` | Scales a vector to a length in place, returns the old length |
| 80087128 | `vector_subtract` | c = b - a |
| 80087168 | `vector_towards` | c = direction from a to b with given length |
| 800871A8 | `project_world_point` | World position + offset -> screen x/y, returns depth/2 |
| 800872C4 | `cmd_sine` | Script 562: sine, 0x1000 = 1 |
| 800872F0 | `cmd_sine_low` | Script 474 (unused): sine - 0x800 |
| 80087320 | `cmd_face_velocity` | Script 54: heading from the velocity |
| 80087360 | `cmd_distance_squared_to_player` | Script 486 |
| 800873D8 | `cmd_vector_set_length` | Script 497 (unused) |
| 800874DC | `cmd_square_root` | Script 485 (unused) |
| 80087508 | `billboard_get` | Handle -> billboard or 0; only bits 0-5 are checked, not the generation |
| 80087584 | `billboard_set_depth_bias` | How far it is pulled towards the camera |
| 800875E0 | `billboards_clear` | Frees all billboards and screen sprites |
| 800876B8 | `billboard_write_uv` | PS1: uv of the current animation frame |
| 80087750 | `billboard_change_flags` | Sets or clears flag bits of one billboard |
| 800877C4 | `billboard_set_hidden` | Hides (1) or shows (0) one billboard |
| 800877F0 | `billboards_change_flags` | Same for four handles packed in a word |
| 80087894 | `billboards_set_hidden` | Hides or shows four packed handles |
| 800878C0 | `billboards_destroy` | Ends four packed handles |
| 800878E8 | `billboard_destroy` | Ends one billboard (slot is free 2 frames later) |
| 80087910 | `billboard_set_corner` | World position of one of 4 corners: makes it a fixed quad (shadow) |
| 800879C8 | `billboard_get_pos` | Pointer to its position |
| 800879F0 | `billboard_set_pos` | Moves it and returns to camera-facing mode |
| 80087A58 | `billboard_get_size` | Billboard get size |
| 80087A90 | `billboard_set_size` | Size; width and height = size * factors of the type |
| 80087B2C | `billboard_is_ended` | Not 0 when it is ending or does not exist |
| 80087B64 | `billboard_write_faded_color` | Colour darkened by rate * age / 128 |
| 80087C0C | `billboard_write_color` | Copies the colour to the primitive |
| 80087C30 | `billboard_store_color` | Writes r, g, b |
| 80087C40 | `billboard_get_color` | Billboard get color |
| 80087CB0 | `billboard_set_color` | Billboard set color |
| 80087D14 | `billboard_mark_used` | Sets the bit of a slot |
| 80087D58 | `billboard_set_animation_stopped` | 1 = stops the frame animation and fading |
| 80087DBC | `cmd_stop_billboard_animation` | Script 591 |
| 80087DEC | `billboard_begin_quad` | PS1: allocates the textured quad |
| 80087E74 | `billboard_resolve_texture` | Finds the texture and frame size; ends or hides the billboard after 61 failed frames |
| 8008810C | `billboard_create` | Creates a camera-facing sprite of a type; returns handle (slot+1  |
| 80088318 | `add_blend_mode` | PS1: adds a draw mode packet |
| 800883E4 | `billboard_mark_free` | Clears the bit of a slot |
| 80088430 | `screen_sprite_free` | Unlinks and frees a screen sprite and its texture reference |
| 800884C8 | `screen_sprites_draw` | Draws all screen sprites (rotation, frames, blending) |
| 80088B58 | `billboards_update_and_draw` | Per frame: screen sprites, player health bar, then animation, fading and drawing of all billboards |
| 80089640 | `cmd_set_billboard_color` | Script 593 |
| 8008968C | `cmd_get_billboard_color` | Script 588 (unused) |
| 8008977C | `cmd_destroy_billboards` | Script 587: four packed handles |
| 800897A4 | `cmd_destroy_billboard` | Script 586: one handle |
| 800897CC | `cmd_set_billboard_hidden` | Script 585 |
| 80089808 | `cmd_set_billboards_hidden` | Script 584: four packed handles |
| 80089844 | `cmd_get_billboard_pos` | Script 583 |
| 8008992C | `cmd_set_billboard_pos` | Script 581 |
| 80089984 | `cmd_set_billboard_size` | Script 580 |
| 800899C0 | `cmd_set_billboard_depth_bias` | Script 589 |
| 800899FC | `cmd_get_billboard_size` | Script 592 |
| 80089A28 | `cmd_is_billboard_ended` | Script 590 |
| 80089A5C | `cmd_create_billboard` | Script 579 |
| 80089ACC | `cmd_draw_steam_jet` | Script 61: draws the vertical steam column (STEAM1) from the object down to 0x3FC for one frame |
| 8008A014 | `screen_sprite_create` | New screen sprite with a texture name shorter than 12, neutral colour |
| 8008A0D0 | `screen_sprite_destroy` | Frees it when not 0 |
| 8008A0F4 | `screen_sprites_clear` | Frees all |
| 8008A138 | `cmd_show_lives` | Script 578: 1 creates the BLASTO face, 2 draws "X n" for this frame, 0 removes it |
| 8008A268 | `cmd_create_screen_sprite` | Script 577 (unused) |
| 8008A290 | `cmd_create_vortex_sprite` | Script 576: VORTEX sprite, rotated |
| 8008A2D0 | `cmd_place_vortex_sprite` | Script 574: centres a square sprite on the screen with angle and colour |
| 8008A360 | `cmd_destroy_screen_sprite` | Script 575 |
| 8008A388 | `cmd_draw_screen_color` | Script 483: fills the screen with a colour for one frame |
| 8008A478 | `actor_water_ripples` | Bubbles and smoke at the water surface above the actor |
| 8008A550 | `actor_state_effects` | Smoke, steam or ripples every 8 frames by player status number |
| 8008A760 | `actor_update_shadow` | Creates, places on the floor, sizes and hides the shadow billboard |
| 8008A908 | `hud_draw_bar` | Draws a mirrored bar of n (0..20) segments with shadow; returns 1 = HUD hidden |
| 8008AEC0 | `hud_update_player_health` | Player health bar: shows for 70 frames after a change, green or by level |
| 8008B0C4 | `hud_update_boss_health` | Boss health bar at the top, red to blue |
| 8008B27C | `cmd_show_boss_health` | Script 582 |
| 8008B2AC | `hud_draw_air_bar` | Air (breath) bar, smoothed by 100 a frame |
| 8008B324 | `hud_draw_jetpack_fuel` | Fuel bar |
| 8008B3D8 | `cmd_show_air_bar` | Script 60 |
| 8008B404 | `cmd_set_game_unknown_120` | Script 465 (unused) |
| 8008B424 | `lock_on_count` | Number of locked targets 0..3 |
| 8008B460 | `lock_on_clear` | Lock on clear |
| 8008B484 | `lock_on_is_free` | 1 when the actor is not locked yet |
| 8008B4BC | `heavy_effects_tick` | Counts down the two reservations |
| 8008B4F8 | `weapon_state_reset` | Clears queued shots, double tap and locks |
| 8008B548 | `heavy_effect_reserve` | Takes one of two slots for n frames; 0 = both busy, use the cheap effect |
| 8008B584 | `player_weapons_reset` | New game/life: pistol, full health, no special weapon, runs pwrdown and addgun |
| 8008B684 | `cmd_remove_special_weapon` | Script 561 |
| 8008B6E4 | `powerup_spawn` | Creates an actor with script powerup: weapon, ammo, flags |
| 8008B76C | `heavy_effects_update` | heavy_effects_tick unless paused |
| 8008B7A4 | `player_weapons_drop` | On death: the special weapon with its ammo becomes a pickup, back to the pistol |
| 8008B8B8 | `weapon_get_damage` | Damage of a weapon number |
| 8008B8EC | `billboard_create_pistol_flash` | Billboard in the colour of charge + pistol level |
| 8008B988 | `texture_set_claim` | Claims the 3 textures of a set globally or for an actor |
| 8008BA34 | `cmd_claim_shot_textures` | Script 66 |
| 8008BAC8 | `weapon_claim_textures` | Textures of a weapon number |
| 8008BB14 | `weapon_stop_charge_effects` | Removes the charge glow and stops the charge sound |
| 8008BB7C | `weapon_fire` | Uses ammo, starts reload, handles running out; returns the shot code or 0 |
| 8008BECC | `hud_draw_ammo` | Draws the ammo number while its timer runs |
| 8008BFAC | `actor_blow_off_joint` | Hides a joint and makes red smoke there |
| 8008C050 | `player_shoot` | Spawns the player's shot with the arm put in the firing pose for the calculation |
| 8008C100 | `play_impact_sound` | Impact sound with random pitch |
| 8008C1D0 | `shot_hit_player` | Effects, death scripts and voice when a shot hits the player |
| 8008C6C4 | `play_enemy_hit_sound` | Own or default hit sound |
| 8008C7F0 | `actor_start_frozen` | Runs script frozen, long version if a heavy effect slot is free |
| 8008C864 | `shot_hit_actor` | Effects when a shot hits an enemy: head shot, burning, freezing, sounds, comments |
| 8008CD6C | `flame_stream_allocate` | Free flame stream number 0..31 |
| 8008CDB0 | `lock_on_draw_marker` | Draws the four-part marker over a target |
| 8008D12C | `lock_on_draw_all` | Markers of all targets, drops removed ones |
| 8008D1FC | `lock_on_acquire` | Every 5 frames locks the nearest target in front (heat seeker) |
| 8008D3B4 | `weapon_read_triggers` | Buttons -> 0x10/0x20/0x40 special pressed/held/released, 1/2/4 pistol pressed/held/released |
| 8008D53C | `weapon_update` | Player fire control: charging, reload, double tap; returns the shot code to spawn |
| 8008DB64 | `actor_get_head_shot_height` | Head height when this charged shot kills, else 0 |
| 8008DBC8 | `actor_get_head_shot` | (argument &lt;&lt; 8)  |
| 8008DC60 | `weapon_find_aim_target` | Nearest target inside the aiming cone with height; writes the velocity |
| 8008DED0 | `find_nearest_target` | Nearest actor of a class: mode 0 in a cone, 1 anywhere, 2 in a cone and not locked |
| 8008E060 | `shot_boost` | Adds speed by charge and an own glow billboard |
| 8008E118 | `play_underwater_shot_sound` | Plays 0x38 when fired under water |
| 8008E160 | `shot_spawn` | Creates a shot actor of any type: position, aim, inaccuracy, wall check, glow, light, sound |
| 8008FAAC | `mount_drop_egg` | Chicken ridden by the player drops an exploding egg, one at a time |
| 8008FB78 | `shot_draw_bolt` | Draws a laser bolt and its fading tail |
| 80090448 | `weapon_update_pistol_glow` | Size and colour of the three charge billboards by charge and pistol level |
| 80090A3C | `flame_fill_gap` | Adds a billboard between two flames of one stream |
| 80090C8C | `draw_energy_ribbon` | Twisting ribbon between two screen points |
| 800910FC | `actor_project` | Projects the actor position + offset to the screen |
| 8009111C | `weapon_project_point` | PS1: projects a point in the space of the gun |
| 80091198 | `draw_ribbon_to_player` | Energy ribbon from an actor to the player |

### effects2.c

| Address | Name | Meaning |
|---|---|---|
| 80091244 | `shot_update_effects` | Per-frame glow, trail and markers by shot type |
| 8009191C | `weapon_interrupt` | Stops charging and clears locks (pause, cutscene) |
| 8009197C | `weapon_update_special_glow` | Glow at the gun while a special weapon charges |
| 80091A7C | `player_update_weapon_effects` | All gun effects of the player each frame |
| 80091FF4 | `weapon_claim_textures_alias` | Calls weapon_claim_textures |
| 80092018 | `nuke_hit_all_enemies` | Kills or damages all enemies; visible ones run nukeash |
| 80092290 | `shot_explode` | Effects and sounds when a shot ends, tells a hit tagged object |
| 800927A0 | `give_laser_upgrade` | Drops an endless-cycle rapid gun and runs showLaz (cheat) |
| 800927F8 | `map_point_to_cell` | Object coordinates -> grid cell of the map |

### effectsel.c

| Address | Name | Meaning |
|---|---|---|
| 80082A10 | `cmd_use_bonus_switch` | Script 548: special effects by number: nuke, extra health, casper, big head, slow..., give weapons |

### effprim.c

| Address | Name | Meaning |
|---|---|---|
| 80080D58 | `tagged_object_find` | Finds a tagged object by tag number, id, actor and level (0 = any level) |
| 80080DD0 | `tagged_object_create` | Creates a tagged object, starts script [tag name, TAGGED] on it, links it to the level cell or actor |
| 80080F54 | `cmd_start_attached_sound` | Script 21: starts or finds a looping sound with an id on the object |
| 80080FB0 | `cmd_get_attached_sound` | Script 18: sound number of the attached sound with this id |
| 80080FF8 | `cmd_play_sound_at` | Script 22: plays a sound with volume and pan of a world position |
| 800810AC | `cmd_stop_attached_sound` | Script 20: stops and removes an attached sound |
| 800810F4 | `cmd_move_attached_sound` | Script 19: sets volume and pan of an attached sound from a world position |
| 800811A8 | `tagged_object_destroy` | Frees billboards, scripts, sounds, polygons and textures of a tagged object and unlinks it |
| 80081358 | `tagged_object_add_polygon` | Adds a polygon of a level cell or model to a tagged object, remembers rest corners and uv |
| 800815DC | `tagged_object_claim_texture` | Takes a reference on a texture by name and stores it in the object for release |
| 80081678 | `cmd_claim_texture` | Script 23: claims a texture for this tagged object |
| 800816AC | `tagged_polygon_remove` | Unlinks and frees one tagged polygon; destroys the object when it was the last one |
| 800817E8 | `tagged_polygon_update_texture` | Recomputes uv, page and palette of a textured polygon with scroll and scale |
| 80081BF0 | `tagged_polygons_scroll_texture` | Applies texture scroll/scale to all textured polygons of a part, returns the count |
| 80081CF0 | `cmd_scroll_part_texture` | Script 28: scroll/scale the texture of a part |
| 80081D58 | `tagged_polygons_set_color` | Sets the colour of all corners of the polygons of a part |

### exception.c

| Address | Name | Meaning |
|---|---|---|
| 8003B7E8 | `exception_handler` | PS1: shows registers after a CPU exception |

### filename.c

| Address | Name | Meaning |
|---|---|---|
| 80050BAC | `file_open` | opens a file by path, inside the LFS archive or on the CD |
| 80050D18 | `file_load_head_temp` | loads the first bytes of a file into the temporary buffer |
| 80050DCC | `file_load_to` | loads a file to a given address |
| 80050E50 | `file_load_temp` | loads a file into the temporary buffer; name 0 frees the buffer |
| 80050F08 | `file_load` | loads a file into new heap memory |
| 80050FE4 | `file_async_done` | callback that marks an asynchronous load as finished |
| 80050FF8 | `file_load_async_named` | starts loading a file and calls a function when done |
| 800510E4 | `file_copy_done` | callback after an unaligned read: moves the data to its place |
| 80051130 | `file_copy_aligned` | copies the wanted part out of the sector buffer |
| 80051168 | `file_read_sync` | reads offset,size of an open file and waits |
| 800512E8 | `file_close` | closes a file handle and returns it to the pool |

### geometry.c

| Address | Name | Meaning |
|---|---|---|
| 8005D930 | `command_clear_level_flag` | command 240 |
| 8005D998 | `command_clear_surface_level_flag` | command 16 |
| 8005DA00 | `command_apply_character_defaults` | command 249 |
| 8005DA28 | `actor_apply_character_defaults` | copy size, drag, gravity, health and damage from the character table; radius from the height |
| 8005DBEC | `command_copy_waypoints_to_script` | unused command 233: copy the waypoint bytes of the actor to an address |
| 8005DC28 | `command_push_turn_target` | command 235 |
| 8005DCA0 | `command_pop_turn_target` | command 234 |
| 8005DD0C | `command_set_player_yaw` | command 239 |
| 8005DD34 | `command_set_turn_divisor` | command 238 |
| 8005DD54 | `command_set_look_divisor` | command 237 |
| 8005DD74 | `command_set_second_look_divisor` | unused command 236 |
| 8005DD94 | `command_transform_bone_point` | command 226 |
| 8005DEE0 | `command_wait_signal` | not in the command table: wait until a child script gives the signal (flags bit 1) |
| 8005DF08 | `command_turn_to_player` | command 232 |
| 8005DF2C | `command_turn_to_actor` | command 231 |
| 8005DF4C | `command_turn_to_point` | command 230 |
| 8005DF94 | `command_turn_to_yaw` | command 229 |
| 8005DFE8 | `command_turn_to_home` | command 228 |
| 8005E018 | `command_turn_to_waypoint` | command 227 |
| 8005E0B0 | `command_set_look_bone` | command 219 |
| 8005E0D0 | `command_set_second_look_bone` | command 218 |
| 8005E0F0 | `command_set_third_bone` | unused command 217: actor 300 |
| 8005E110 | `command_set_fourth_bone` | unused command 216: actor 304 |
| 8005E130 | `command_look_at_player` | command 225 |
| 8005E154 | `command_look_at_point` | unused command 224 |
| 8005E19C | `command_look_at_yaw` | command 223 |
| 8005E1C4 | `command_second_look_at_player` | command 222 |
| 8005E1E8 | `command_second_look_at_point` | unused command 221 |
| 8005E230 | `command_second_look_at_yaw` | unused command 220 |
| 8005E258 | `command_approach` | command 214 |
| 8005E2C4 | `command_turn_angle_toward` | command 213 |
| 8005E348 | `command_get_player_distance_squared` | command 212 |
| 8005E368 | `command_home_distance_squared_to_point` | command 211 |
| 8005E3F8 | `command_distance_squared_to_waypoint` | command 210 |
| 8005E454 | `command_distance_squared_to_point` | command 209 |
| 8005E4E4 | `command_distance_squared_to_actor` | command 208 |
| 8005E51C | `command_get_waypoint_id` | commands 183 and 207 |
| 8005E548 | `command_set_own_waypoint_id` | unused commands 182 and 206 |
| 8005E578 | `command_get_waypoint_id_of` | command 613 |
| 8005E5DC | `command_set_waypoint_id` | command 612 |
| 8005E648 | `command_get_waypoint_x` | command 205 |
| 8005E694 | `command_get_waypoint_y` | command 204 |
| 8005E6E0 | `command_get_waypoint_z` | command 203 |
| 8005E72C | `command_get_waypoint_value` | command 181 |
| 8005E778 | `command_angle_to` | command 202 |
| 8005E800 | `command_vector_to_angles` | command 201 |
| 8005EB84 | `command_swap` | command 200 |
| 8005EC08 | `command_find_actor_by_model_prefix` | command 539 |
| 8005EC9C | `command_find_next_waypoint_with_action` | command 198 |
| 8005EDF0 | `command_find_waypoint_with_action` | command 199 |
| 8005EE74 | `actor_player_distance_squared` | squared distance from an actor to the player; adds the pos of all parents |
| 8005EF64 | `actor_home_distance_squared` | squared distance from an actor to its home_pos |
| 8005EF8C | `actor_waypoint_distance_squared` | squared distance from an actor to one of its waypoints |
| 8005EFD4 | `actor_find_near` | first actor of a list with a collision_kind in the mask and inside a squared distance |
| 8005F074 | `command_remove_if_far_from_player` | unused command 197: remove self when more than 3000 away on every axis |
| 8005F16C | `command_remove_self_with_respawn` | command 163 |
| 8005F1D0 | `command_remove_self` | command 162 |
| 8005F1FC | `command_spawn_actor` | command 161 |
| 8005F288 | `actor_spawn` | create an actor by model and script name at the pos and rotation of its creator |
| 8005F388 | `command_move_and_collide` | command 159 |
| 8005F3BC | `command_move_and_collide_with_callback` | unused command 158: callback func_8004B634 |
| 8005F3F4 | `command_call_80041CCC` | unused command 157: ? calls func_80041CCC(self, a, b, c, d) |
| 8005F440 | `command_interpolate_vector` | command 156 |
| 8005F568 | `vector_rotate` | rotate a vector by pitch, yaw, roll with an optional scale |
| 8005F600 | `command_rotate_vector` | command 155 |
| 8005F854 | `command_angle_from_player` | unused command 152 |
| 8005F8A0 | `command_get_player_x` | command 151 |
| 8005F8C8 | `command_get_player_y` | command 150 |
| 8005F8F0 | `command_get_player_z` | command 149 |
| 8005F918 | `command_get_player_yaw` | command 148 |
| 8005F940 | `command_set_semi_transparent` | unused command 422: linked actor (54) |
| 8005F97C | `command_do_nothing` | unused command 147 |
| 8005F990 | `command_wait_use_anim_set` | command 146 |
| 8005F9DC | `command_wait_anim_finished` | command 145 |
| 8005FB08 | `command_wait_anim_started` | command 144 |
| 8005FB30 | `command_wait_player_near` | unused command 143: test every 4 frames until the player is inside a squared distance |
| 8005FC64 | `command_wait_near_home` | unused command 142: test every 4 frames until home is inside a squared distance |
| 8005FCD0 | `command_wait_near_waypoint` | command 141 |
| 8005FD68 | `command_get_far_distance` | command 139 |
| 8005FD78 | `command_push_anim` | command 138 |
| 8005FDA8 | `command_pop_anim` | command 137 |
| 8005FDE0 | `command_add_velocity_along` | command 136 |
| 8005FE3C | `command_set_anim` | command 134 |
| 8005FEA8 | `command_set_anim_now` | command 133 |
| 8005FF14 | `command_restart_anim` | command 132 |
| 8005FF80 | `command_restart_anim_now` | unused command 131 |
| 8005FFEC | `command_play_anim_step` | unused command 135: step through a whole anim |
| 80060078 | `command_play_anim_frames` | command 130 |
| 800600CC | `command_play_anim_step_overlay` | unused command 129: step through a whole anim on the overlay frame |
| 8006015C | `command_play_anim_frames_overlay` | unused command 128: step through a frame range on the overlay frame |
| 800601B4 | `command_angle_of` | unused command 127: angle of (dx, dz) |
| 800601E8 | `command_angle_from_point` | command 126 |
| 80060230 | `command_push_toward_point` | command 125 |
| 800603EC | `command_vector_length` | unused command 124: length of (x, y) |
| 8006043C | `command_ring_difference` | command 123 |
| 800604C0 | `command_drop_projectile_on_frames` | unused command 122: spawn a fixed actor below self when the anim frame is a or b |
| 8006054C | `command_get_last_anim_frame` | command 112 |

### gp.c

| Address | Name | Meaning |
|---|---|---|
| 8007CC08 | `gp_restore` | PS1: restore the gp register |
| 8007CC18 | `gp_save` | PS1: save the gp register |

### heap.c

| Address | Name | Meaning |
|---|---|---|
| 8009B398 | `heap_stub_1` | PS1: empty |
| 8009B3A0 | `debug_break` | PS1: empty breakpoint function |
| 8009B3A8 | `heap_init` | gives a memory area to the heap |
| 8009B400 | `heap_stub_2` | PS1: empty |
| 8009B408 | `heap_merge_free` | joins neighbouring free blocks |
| 8009B540 | `heap_free_total` | sum of the free memory |
| 8009B56C | `heap_largest_free` | size of the largest free block |
| 8009B5AC | `heap_second_largest_free` | size of the second largest free block |
| 8009B604 | `heap_release_block` | puts a block back into the free list |
| 8009B950 | `heap_allocate_block` | takes a block, from the smallest fitting or the largest free block |
| 8009BC28 | `memory_copy` | copies bytes (destination, source, size) |
| 8009BD24 | `heap_stub_3` | PS1: empty |
| 8009BD2C | `heap_allocate` | allocates (size, from_largest, clear) |
| 8009BD9C | `heap_free` | frees memory, 0 is allowed |
| 8009BDC0 | `heap_allocate_array` | allocates count * size cleared bytes |
| 8009BDEC | `heap_reallocate` | changes the size of a block, copies the data |
| 8009BEA4 | `error_fatal` | shows a message and stops |
| 8009BF14 | `message_print` | debug: prints a message |
| 8009BFAC | `heap_move_block_up` | moves a block into the free block behind it |
| 8009C24C | `heap_compact_pointer` | moves a block to a better place and corrects up to 4 pointers to it |
| 8009C3A4 | `heap_stub_4` | PS1: empty |

### levgrid.c

| Address | Name | Meaning |
|---|---|---|
| 800535FC | `symbol_acquire` | find or add a model/script name in the symbol table and count the use; returns its index |
| 80053700 | `symbol_find` | index of a name in the symbol table, or not found |
| 800537A0 | `symbol_release` | drop one use of a symbol |
| 80053834 | `placement_remove` | unlink a placement record from its level list and free it |
| 8005391C | `actor_destroy_with_placement` | remove an actor and its placement record for good |
| 8005398C | `level_grid_reset` | clear symbol table and placement counters |
| 800539B8 | `placement_actor_removed` | actor of a placement is gone: clear the link, count down; a killed one also loses its params (not BABE/CAGE) |
| 80053AA0 | `asset_load_finish` | build a model from a loaded BOF/BLO file, mark the asset ready and raise model_loaded on the requester |
| 80053BF0 | `asset_load_callback` | PS1: CD read callback, queues asset_load_finish |
| 80053C3C | `level_object_load_finish` | build a static model that is stored inside the level file |
| 80053E4C | `level_object_load_callback` | PS1: CD read callback, queues level_object_load_finish |
| 80053E98 | `placement_update_activation_distance` | set the spawn distance: sight of the character, else 7000; parameter 1F overrides both |
| 80053F34 | `placement_spawn_actor` | create the actor of a placement: model, script, pos, yaw, params, waypoints, flags, radius |
| 800542FC | `placement_load_priority` | priority of a model load request from the distance between player and placement |
| 80054390 | `placement_try_spawn` | request the model or spawn the actor; not within 1000 units of the player unless it is a pickup (PU*) |
| 80054904 | `placement_list_create` | allocate an empty PlacementList for a level |
| 800549A8 | `placement_list_free` | free a PlacementList |
| 80054A08 | `asset_get_state` | load state of a named asset (0 none, 1 loading, 2 ready, 3 failed) |
| 80054A9C | `asset_find` | find an asset record by name |
| 80054B18 | `asset_get_kind` | kind of a named asset (0 animated BOF, 1 static BLO) |
| 80054BAC | `asset_register` | add an asset by name with kind and load priority |
| 80054EB0 | `asset_unregister` | remove an asset by name and kind |
| 80054F94 | `asset_mark_static_unloaded` | set the load state of the static asset of a model to 0 (called when the model is freed) |
| 8005504C | `asset_mark_animated_unloaded` | set the load state of the animated asset of a model to 0 (called when the model is freed) |
| 800550F8 | `level_object_find_index` | 1-based index of a model name in the static objects of the level, 0 = none |
| 800551A8 | `placement_find_by_model` | find a placement in a level by its model name |
| 80055234 | `level_create_object_placements` | create one placement for each static object stored in the level |
| 80055538 | `level_register_object_models` | register the static objects of a level as assets |
| 800555D0 | `level_load_items_and_wait` | load the NMC item file and wait until it is parsed |
| 80055698 | `placement_find_box_below` | find a BOX* placement standing right above the given placement (within 50 in x/z, 2000 in y) |
| 80055888 | `level_id_from_name` | index of a level name in D_800BFB50 |
| 80055908 | `level_begin_state` | start of a level: level_id = next_level, clear the per-level state |
| 80055978 | `waypoint_get` | read waypoint number n of a level as x, y, z, value in world space |
| 80055A3C | `asset_reset_range` | reset the assets from an index on; mode 1 also builds them from the archive part already in memory and keeps them loaded |
| 80055BD4 | `command_set_respawn_delay` | command 79 |
| 80055C40 | `command_set_respawn_delay_alias` | unused command 78 |
| 80055C60 | `command_placement_memory_set` | unused command: store a script value in the placement (parameter E + n) |
| 80055CB0 | `command_placement_memory_get` | unused command: read a script value from the placement |
| 80055CFC | `actor_remove_with_respawn` | remove an actor and set the respawn delay of its placement (-1 = never) |
| 80055D60 | `character_find_cached` | character id by model name, with a small cache |
| 80055E20 | `placement_parse` | read one item of the NMC file into a Placement; skips five fixed items in DESRTANT and BABE16 in FORT7 |
| 80056410 | `level_count_objectives` | count enemies and babes of a level into the GameState counters |
| 800566B8 | `level_unregister_object_models` | unregister the static objects of a level |
| 80056738 | `level_parse_items` | parse the tags of an NMC file: placements, start, colours, flags, water and view settings |
| 80057530 | `level_items_callback` | PS1: CD read callback of the NMC file |
| 8005757C | `level_load_items` | request the NMC item file of a level |
| 800576C4 | `command_set_next_load_priority` | command 473 |
| 800576DC | `command_request_model` | command 611 |
| 80057800 | `level_find_with_object` | find the loaded level that contains a static object with this name |
| 800578C8 | `level_remove_placements` | remove all placements of a level with their actors; takes the player off a mount that goes away |
| 800579C4 | `is_separator_char` | true for every character that is not a letter, digit or underscore |
| 80057A08 | `skip_separators` | advance a text pointer over separators |
| 80057A44 | `level_links_load` | load levels.lk: pairs of neighbour levels with kind and radius |
| 80057D08 | `placement_set_pos` | set pos of a placement (parameters 0, 1, 2) |
| 80057D9C | `placement_get_param` | value of a parameter, 0 when it is not stored |
| 80057E38 | `placement_set_param` | store a parameter; the packed array grows when needed |
| 80057FB4 | `placement_clear_params` | remove all parameters |
| 80058024 | `level_stream_placements` | per frame: walk the placements, spawn those near the player, detect all enemies dead |
| 800588EC | `command_get_placement_param` | unused command: read a placement parameter of an actor |
| 80058944 | `command_set_placement_param` | unused command: write a placement parameter of an actor |
| 800589CC | `actor_contact_triangle` | triangle the actor touches: 1 ground, 2 wall, 3 ledge, 4 floor below |
| 80058A8C | `level_triangle_from_key` | resolve a stored triangle key (cell + offset, or object pointer) to a triangle |
| 80058B94 | `collision_slot_bounds` | bounds test of a cell slot; always returns 1 |
| 80058B9C | `actor_bounds` | bounding box min/max of an actor in world space |
| 80058C2C | `actor_swept_bounds` | bounding box of an actor over its movement in this frame |
| 80058D3C | `collision_lists_build` | per frame: collect the actors that can collide into two lists |
| 80058E7C | `actors_store_previous_pos` | per frame: moved_last_frame = pos - previous_pos, then previous_pos = pos, for all actors |
| 80058EF8 | `actor_box_collide` | test two actors as boxes, push them apart, set contact flags and raise touched events |
| 80059444 | `actor_collide_slots` | test an actor against the 16 special collision slots D_801F44B0 |
| 80059524 | `actor_collide_actors` | test an actor against the player list (kind bit 1 set) or the full collision list |
| 800595F4 | `triangle_prepare_collision` | compute the plane distance and the floor/wall bits of a triangle at load |
| 80059824 | `collision_collect_objects` | collect up to 32 actors with static models near a pos |
| 8005999C | `segment_plane_distances` | signed distances of both segment ends to the plane of a triangle |
| 80059A3C | `level_cast_segment` | cast a segment through level cells and objects; returns the first hit, can raise touched events |
| 8005A940 | `segment_triangle_intersect` | segment against triangle: plane test, then inside test on the dominant axis |
| 8005AD00 | `object_cast_segment` | cast a segment against the triangles of one static model actor (rotation and scale applied) |
| 8005B46C | `objects_cast_segment` | cast a segment against all collected objects and keep the nearest hit |
| 8005B520 | `vector_add_rotated_forward` | add a forward vector of a length, turned by pitch, yaw, roll, to a pos |
| 8005B5C4 | `collision_raise_events` | raise touched events on the tagged surface or object that was hit |
| 8005B63C | `vector_add_rotated` | add a vector turned by pitch, yaw, roll to a pos |
| 8005B710 | `actor_move` | actor_move_and_collide with the default callback |
| 8005B73C | `actor_move_and_collide` | move an actor by its velocity: gravity, drag, floor, wall, ledge and actor collision, contact flags |
| 8005D530 | `command_kill_player` | command 704 |
| 8005D564 | `command_set_flag_800100AC` | command 703 |
| 8005D578 | `command_reset_player_trail` | command 702 |
| 8005D598 | `command_signal_parent_script` | command 522 |
| 8005D5C8 | `command_get_surface_type` | command 246 |
| 8005D634 | `command_set_level_flag` | command 241 |
| 8005D6A0 | `command_copy_camera_transform` | command 248 |
| 8005D714 | `command_set_surface_level_flag` | command 17 |
| 8005D780 | `command_remove_actors_without_flag` | command 521 |
| 8005D828 | `actors_remove_by_flag` | remove all actors in a tree whose required_flag equals a number (recursive) |
| 8005D8A4 | `command_remove_actors_with_flag` | unused command 699 |

### lfs.c

| Address | Name | Meaning |
|---|---|---|
| 800987D8 | `lfs_open` | load the directory of the DAT archive and open the archive file |
| 80098820 | `lfs_find_in_directory` | find a name in one directory of the archive |
| 8009888C | `string_to_upper` | upper-case copy of a string |
| 800988E4 | `lfs_find` | find a file by path; returns its entry and keeps the end offset in D_800CD6D4 |
| 800989D0 | `lfs_file_offset` | offset of a file in the archive |
| 80098AA8 | `lfs_file_size` | size of a file, 0 when it does not exist |
| 80098B8C | `lfs_next_file_path` | path of the file that follows in the archive |
| 80098C70 | `path_extension` | pointer to the extension of a path |
| 80098CD0 | `path_base_name` | file name of a path without folders and extension |
| 80098DC4 | `text_next_line` | advance to the next line of a prepared text |
| 80098E3C | `text_prepare_lines` | replace line ends in a text buffer by zeros and make it upper case |

### main.c

| Address | Name | Meaning |
|---|---|---|
| 80037C1C | `screen_clear_black` | clears both display buffers to black |
| 80037CA4 | `draw_feedback_tint` | draws the previous picture over the screen with one of the preset tint colors (debug key) |
| 800380C8 | `game_preload_assets` | preloads file directories, the ANT and BARB lists, the script modules and the Blasto model |
| 800385A0 | `disc_search_file` | PS1: CD directory search |
| 800385C0 | `main_stub_1` | PS1: empty |
| 800385C8 | `draw_sprite_named` | draws a TIM by name at x,y with width,height |
| 80038780 | `loading_screen_draw_image` | draws the loading picture in both buffers |
| 80038984 | `loading_screen_show` | picks one of the pictures LOADIN1-8, shows it and starts the loading animation |
| 80038A18 | `level_process_unload_request` | unloads the level in GameState.2E4 when it is safe, then sets it to -1 |
| 80038ADC | `game_init` | initialises display, pad, VRAM, pools, sound, preloads, runs the global scripts, creates camera and player |
| 80038E14 | `game_main` | see D_mainloop.txt: init; per level: load; per frame: atmosphere, portals, streaming, camera+pad, HUD, scripts, draw, collision+update, swap |
| 80039E48 | `level_remove_everything` | leaving a level: removes all actors except player and camera, effects, sounds and every loaded level |
| 80039FA8 | `actors_forget_level` | clears every actor reference to a level that is about to be freed (48, 118-120, 138-140, D8) |
| 8003A018 | `level_unload` | first call marks the level as unloading (state 2), 10 frames later frees its memory |
| 8003A424 | `level_find_by_id` | returns the loaded level with this level id |
| 8003A460 | `level_find_by_name` | returns the loaded level with this name |
| 8003A4E0 | `level_apply_start_info` | places the player at the start point and copies sky, background and draw distance of the level |
| 8003A5F0 | `level_update_atmosphere` | eases draw distance, background color and sky brightness toward their targets, changes the sky |
| 8003AA70 | `level_create` | allocates a level instance, opens its file and starts loading |
| 8003AC8C | `camera_build_view_matrix` | from frame 20 also reads the pad and raises pad events; then builds the view matrix from the camera actor |
| 8003AE68 | `level_update_portals` | loads the neighbour level inside a portal radius, unloads the farther one beyond radius+0x400 |
| 8003B468 | `pad_raise_events` | raises the button events on all objects, see EVENT lines in D_globals.tsv |
| 8003B598 | `main_stub_2` | PS1: empty |
| 8003B5A0 | `level_find_by_serial` | returns the loaded level with this load serial number |
| 8003B5DC | `level_is_valid` | 1 if the pointer is in the list of loaded levels |
| 8003B648 | `pools_create` | creates all fixed size object pools (actors 20, files 6, emitters 24, levels 2, ...) |
| 8003B798 | `sound_pools_create` | creates the pools for loop sounds and held textures |

### maps.c

| Address | Name | Meaning |
|---|---|---|
| 80092920 | `map_draw_hidden_cells` | cover the parts of the map picture that the player has not visited |
| 80092AD0 | `map_set_draw_page` | PS1: set the drawing mode for the map picture |
| 80092B98 | `map_reveal_section` | mark the cells of one of nine map sections as revealed (sections 6-8 cover the full height) |
| 80092D44 | `command_reveal_map_section` | command 15 |
| 80092D94 | `map_set_tile_quad` | fill the quad of one map picture tile |
| 80092DF0 | `map_screen_run` | map screen: load the picture, draw map, player marker and hidden cells, handle the pad |
| 80093A8C | `weapon_effects_reset` | ? reset weapon, HUD and effect variables D_800CD432..D_800CD522 at level start |
| 80093AD0 | `command_fire_projectile` | command 95 |
| 80093B10 | `command_set_projectiles_muted` | command 102 |
| 80093B28 | `command_fire_projectile_at_offset` | command 94 |
| 80093BAC | `command_fire_projectile_from_bone_offset` | command 65 |
| 80093C10 | `command_explode_projectile` | command 99 |
| 80093C38 | `command_update_projectile_trail` | command 98 |

### memcard.c

| Address | Name | Meaning |
|---|---|---|
| 8009CAB0 | `card_open_events` | PS1: opens and enables the memory card events |
| 8009CC44 | `card_close_events` | PS1: stops the card driver and closes the events |
| 8009CD34 | `card_wait_software_event` | PS1: waits: 0 done, 1 error, 2 timeout, 3 new card |
| 8009CDA8 | `card_clear_software_events` | PS1: clears pending software card events |
| 8009CDF0 | `card_wait_hardware_event` | PS1: waits: 0 done, 1 error, 2 timeout, 3 new card |
| 8009CE64 | `card_clear_hardware_events` | PS1: clears pending hardware card events |
| 8009CEAC | `card_read_slot_state` | PS1: checks one slot and reads its directory into card_directory and card_slots |
| 8009D060 | `card_check_format` | PS1: 1 ok, -4 not formatted, -2 no card, -5 error |
| 8009D1AC | `card_load_directory` | PS1: makes the driver load the card directory |
| 8009D2B4 | `card_free_blocks` | PS1: number of free blocks (15 - used) |
| 8009D3C4 | `card_format` | PS1: formats a card, 1 = ok |
| 8009D408 | `card_status` | PS1: 1 present, -2 missing, -3 new card |
| 8009D484 | `card_status_other` | PS1: same as card_status, returns s32 |
| 8009D500 | `card_acknowledge_new` | PS1: clears the new card state |
| 8009D538 | `card_list_files` | PS1: lists files, returns their number and the free blocks |
| 8009D674 | `card_read_title` | PS1: reads the first 0x200 bytes (title and icon) of a file |
| 8009D6A0 | `card_delete_file` | PS1: deletes a file, 1 = ok, -5 error |
| 8009D708 | `card_erase_raw` | PS1: overwrites the first or all frames of a card with 0xFF (test code) |
| 8009D80C | `card_read_file` | PS1: reads a file with three tries, 1 = ok |
| 8009D914 | `card_write_file` | PS1: creates or overwrites a file with three tries, 1 = ok, -12 card full |
| 8009DB0C | `card_copy_icon` | copies picture and palette of the save icon (BLOGO.TIM) into the title frame |
| 8009DB70 | `save_location_index` | index in save_locations of a level id, -1 if the level has no save point |

### menu.c

| Address | Name | Meaning |
|---|---|---|
| 800A27C4 | `menu_draw_background` | dark rounded colour gradient panel of height h behind the menu |
| 800A2A04 | `level_title_update` | shows level name and hint lines for 150 frames after entering a level, or starts the game over script |
| 800A2C3C | `lava_background_draw` | draws the animated LAVA texture plane of the level (parameters 0x136..0x142) |
| 800A2F0C | `menu_stub_a` | empty |
| 800A2F14 | `screen_overlay_draw` | darkens the whole picture (0x174, subtracted) and the colour tint under water (0x144..0x14C) |
| 800A3440 | `calibration_draw_cross` | draws a four-armed cross of gradient triangles at c with arm lengths d |
| 800A3618 | `controller_calibration_update` | analog stick calibration screen: four extremes and centre, stores them in the boot parameters |
| 800A3CA8 | `pause_menu_update` | pause menu: open/close, pages, item editing, drawing, statistics, applies sound settings |
| 800A4F2C | `hud_frame_update` | per frame: under water state, overlays, pause menu, advances game_time while not paused |
| 800A515C | `script_draw_text` | script command 469 |
| 800A5258 | `draw_world_frozen` | draws the world one more frame without game logic (behind memory card screens) |
| 800A53C0 | `menu_stub_b` | empty |
| 800A53C8 | `menu_stub_c` | empty |
| 800A53D0 | `script_draw_babe_count` | script command 532 |
| 800A54D0 | `script_get_babe_count` | script command 531 |
| 800A5588 | `save_restore_level_tags` | copies the saved 512 tag bits of a level into LevelInstance 0x50 |
| 800A567C | `save_restore_level_map` | copies the saved explored-map bits of a level into LevelInstance 0x54 |
| 800A5778 | `save_store_level_state` | stores tags, explored map and killed/collected item bits of a level in the save tables |
| 800A5BB4 | `save_game_write` | builds the save block and opens the memory card save screen |
| 800A6110 | `save_find_loaded` | returns the save block at 0x80010100 if magic, version 8 and size are right |
| 800A617C | `save_game_restore` | restores the game state from the loaded save block after a restart |
| 800A656C | `save_restore_early_flags` | restores only the flags needed before the player model is loaded (nude Blasto, BABES mode) |
| 800A65D8 | `script_save_game` | script command 538 |
| 800A65EC | `button_map_build` | builds the lookup tables for remapped buttons and stick configuration |

### music.c

| Address | Name | Meaning |
|---|---|---|
| 80096AE8 | `music_marker_handler` | handles a marker (NRPN data) of a playing sequence: variables, conditions, jumps, macros, layer muting by danger level; access -1 resets |
| 80097BDC | `music_set_variable` | sets music variable idx (0..7) to val clamped to 0..127 |
| 80097C1C | `music_get_variable` | returns music variable i |
| 80097C30 | `music_set_danger` | sets the danger level (0..127) that selects music layers |
| 80097C54 | `music_get_danger` | returns the danger level |
| 80097C60 | `music_reset_channel_mutes` | clears the first 16 channel mute masks |
| 80097C84 | `music_set_base_volume` | stores volume and pan used when a marker starts another sequence |
| 80097C94 | `music_reset_markers` | resets all marker state (calls the handler with access -1) |
| 80097CBC | `music_get_layer` | reads channel, low and high danger limit of layer i in layer set slot |
| 80097D18 | `music_set_layer` | writes channel, low and high danger limit of layer i in layer set slot |
| 80097D68 | `music_get_layer_count` | number of layers in layer set i |

### objdraw.c

| Address | Name | Meaning |
|---|---|---|
| 80093C60 | `draw_flame_quad` | draws one flame quad with the 4-frame animated texture |
| 80093E64 | `draw_jet_flame` | draws a flame of a given size as two crossed quads, texture "JET" |
| 80093FF8 | `draw_jetpack_flames` | command 67: both jetpack flames sized by thrust, and the fuel gauge |
| 800941AC | `draw_jet_flame_command` | command 64: draw_jet_flame with script arguments |

### objects.c

| Address | Name | Meaning |
|---|---|---|
| 8003B92C | `player_reset_collision` | clears the hit polygons, hit cells and hit actors of the player |
| 8003B9D4 | `memory_compact` | moves heap blocks together and corrects the pointers of models, levels and cells; force = regardless of need |
| 8003C388 | `command_unload_unused_models` | command 487 |
| 8003C3A8 | `models_unload_unused` | frees models with use count 0 not used for 450 ticks (90 when the flag is set) |
| 8003C4EC | `tim_parse` | fills TIM_IMAGE pointers from TIM data and returns the next TIM |
| 8003C574 | `tim_open` | sets the current TIM data pointer |
| 8003C580 | `tim_read` | reads the next TIM of the current data |
| 8003C5DC | `primitive_init_mask` | PS1: sets up a mask bit primitive |
| 8003C608 | `draw_mask_bits` | PS1: draws the mask bit rectangles for this frame |
| 8003C710 | `vram_tile_to_xy` | VRAM quad tree index to VRAM position |
| 8003C79C | `pool_create` | allocates a pool of count elements and links the free list |
| 8003C85C | `pool_take` | takes a cleared element, 0 if the pool is empty |
| 8003C8CC | `pool_give_back` | returns an element to the pool |
| 8003C968 | `pool_destroy` | frees the pool |
| 8003CA10 | `loop_sound_remove` | stops one looping sound and unlinks it |
| 8003CAF4 | `loop_sounds_remove_all` | removes every looping sound of an owner list |
| 8003CB50 | `loop_sound_start` | starts a looping sound (bank, tone, loop id) in an owner list, returns the node or 0 |
| 8003CC3C | `loop_sounds_mute_all` | silences all looping sounds (pause) |
| 8003CCA4 | `command_mute_loop_sounds` | unused command: loop_sounds_mute_all |
| 8003CCC4 | `loop_sounds_unmute_all` | restores all looping sounds after a pause |
| 8003CD00 | `command_unmute_loop_sounds` | unused command: loop_sounds_unmute_all |
| 8003CD20 | `command_start_loop_sound` | command 57 |
| 8003CD78 | `command_set_loop_sound_id` | unused command: gives a looping sound of the actor another loop id |
| 8003CDC4 | `command_stop_all_loop_sounds` | command 45 |
| 8003CDE8 | `command_stop_loop_sound` | command 56 |
| 8003CE28 | `command_start_level_loop_sound` | unused command: as 57 on the level list (field 58) |
| 8003CE80 | `command_stop_level_loop_sound` | unused command: as 56 on the level list |
| 8003CEC0 | `command_play_sound` | command 58 |
| 8003CF2C | `command_get_loop_sound` | command 47 |
| 8003CF70 | `command_get_level_loop_sound` | unused command: as 47 on the level list |
| 8003CFB4 | `command_get_loop_sound_pitch` | unused command: pitch offset of a looping sound of the actor |
| 8003CFFC | `command_get_loop_sound_volume` | unused command: volume offset of a looping sound of the actor |
| 8003D044 | `command_set_loop_sound_pitch` | command 42 |
| 8003D090 | `command_set_loop_sound_volume` | command 41 |
| 8003D0DC | `command_get_level_loop_sound_pitch` | unused command: pitch offset, level list |
| 8003D124 | `command_get_level_loop_sound_volume` | unused command: volume offset, level list |
| 8003D16C | `command_set_level_loop_sound_pitch` | unused command: sets the pitch offset at once, level list |
| 8003D1FC | `command_set_level_loop_sound_volume` | unused command: sets the volume offset in percent at once, level list |
| 8003D2B8 | `held_textures_release` | releases all textures an actor keeps loaded |
| 8003D328 | `actor_hold_texture` | loads a texture and keeps it until the actor is removed |
| 8003D3C0 | `command_hold_texture` | command 59 |
| 8003D3F0 | `textures_debug_print` | debug: prints the texture list |
| 8003D4BC | `objects_stub_1` | PS1: empty |
| 8003D4C4 | `objects_stub_2` | PS1: empty |
| 8003D4CC | `vram_free` | gives a texture area back to the VRAM quad tree |

### pad.c

| Address | Name | Meaning |
|---|---|---|
| 80060580 | `command_is_model_named` | command 196 |
| 800605F8 | `command_set_babe_saved` | command 195 |
| 80060638 | `command_get_babe_saved` | command 194 |
| 80060664 | `command_enable_behavior_update` | command 193 |
| 80060684 | `command_disable_behavior_update` | unused command: removes the generic update callback |
| 800606B4 | `command_replace_behavior_flags` | command 191 |
| 800606D4 | `command_set_behavior_flags` | command 190 |
| 8006070C | `command_clear_behavior_flags` | command 189 |
| 80060738 | `command_reset_respawn_points` | command 170 |
| 8006075C | `command_set_body_size` | command 168 |
| 800607A4 | `command_set_body_offset` | unused command: sets the collision box center offset 20C-210 |
| 800607EC | `command_set_velocity_retain` | command 166 |
| 80060834 | `command_set_gravity` | command 165 |
| 80060860 | `command_set_collision_mask` | unused command: sets field 168 |
| 80060884 | `command_get_self` | command 180 |
| 800608A0 | `command_anim_bank_select` | unused command: anim_bank_select(kind, index) |
| 800608D4 | `command_anim_bank_set_lock` | unused command: writes the lock state of a bank |
| 80060908 | `command_anim_bank_get_lock` | unused command: reads the lock state of a bank |
| 80060934 | `command_lock_anim_bank` | command 176 |
| 80060960 | `command_unlock_anim_bank` | command 175 |
| 8006098C | `command_select_anim_bank` | command 174 |
| 800609C0 | `command_anim_bank_reset` | unused command: anim_bank_reset of this actor |
| 800609EC | `command_anim_bank_use` | unused command: anim_bank_use(kind, index) for this actor |
| 80060A28 | `command_select_movement_anim_bank` | unused command: picks the player bank from movement mode 4 swim, 3 jetpack, carrying, normal |
| 80060AB8 | `command_no_operation_115` | command 115, does nothing |
| 80060AC0 | `command_no_operation_114` | command 114, does nothing |
| 80060AC8 | `command_no_operation_pad_1` | unused command, does nothing |
| 80060AD0 | `command_no_operation_pad_2` | unused command, does nothing |
| 80060AD8 | `command_no_operation_pad_3` | unused command, does nothing |
| 80060AE0 | `command_no_operation_pad_4` | unused command, does nothing |
| 80060AE8 | `command_no_operation_113` | command 113, does nothing |
| 80060AF0 | `actor_set_tint` | sets the tint color and the semi transparent bit (field 280) |
| 80060B2C | `command_set_tint` | command 188 |
| 80060B78 | `camera_set_offsets` | sets wanted pitch, yaw, height, distance (4A4-4B0) |
| 80060B98 | `camera_reset_offsets` | wanted offsets back to the defaults 494-4A0 |
| 80060BD4 | `camera_set_defaults` | sets the default offsets, and the wanted ones when they equal the old defaults |
| 80060C6C | `command_camera_set_offsets` | command 187 |
| 80060CC8 | `command_camera_reset_offsets` | command 186 |
| 80060CE8 | `camera_set_speeds` | sets the four camera speeds 4B4-4C0 |
| 80060D08 | `camera_reset_speeds` | camera speeds back to 0x400, 0xC00, 0x400, 0x100 |
| 80060D30 | `command_camera_set_speeds` | command 185 |
| 80060D70 | `command_camera_reset_speeds` | command 184 |
| 80060D90 | `command_camera_take_over` | command 121 |
| 80060DD8 | `command_camera_release` | command 120 |
| 80060E0C | `camera_release` | camera to follow mode 1: takes the position of the scripted camera, target = player, camera.54 = 0 |
| 80060EB0 | `command_return_zero` | unused command: result 0 |
| 80060EBC | `command_no_operation_109` | command 109, does nothing |
| 80060EC4 | `actor_damage` | lowers the health, raises event 5 (hurt) or 2 (killed) with the attacker |
| 80060F48 | `command_damage_self` | command 108 |
| 80060FA8 | `mouse_set_buffers` | PS1: sets the two mouse data buffers |
| 80060FB8 | `mouse_set_limits` | PS1: sets the limits of the mouse pointer |
| 80060FD0 | `mouse_set_position` | PS1: sets the mouse pointer position |
| 80060FF4 | `mouse_get_position` | PS1: reads the mouse pointer position |
| 8006109C | `mouse_update` | PS1: moves the mouse pointer by the received deltas |
| 80061190 | `pad_pressed` | buttons of the mask newly pressed on a port |
| 800611D0 | `pad_released` | buttons of the mask newly released on a port |
| 80061210 | `pad_key_released` | 1 if the mask was released this frame (D_800CDE5C now, D_800CDD80 before) |
| 8006123C | `pad_key_pressed` | 1 if the mask was pressed this frame (D_800CDE5C now, D_800CDD80 before) |
| 80061268 | `pad_stub_1` | PS1: empty |
| 80061270 | `pad_set_flag` | sets D_800CDC7C |
| 8006127C | `pad_init` | starts the pad driver and clears the pad state |
| 800613E0 | `pad_get_type` | 0 none, 1 mouse, 2 digital pad, 3 analog pad |
| 80061448 | `stick_apply_deadzone` | centers a stick axis, dead zone 40, range -127..127 |
| 80061578 | `pad_read` | reads buttons and sticks of a port into the game state |
| 800618E0 | `pad_update` | once per frame: demo input or pad, button remap, mirrored controls, inverted y, stick to d-pad in menus |
| 80061D84 | `pad_stub_2` | PS1: empty |
| 80061D8C | `pad_stub_3` | PS1: empty |
| 80061D94 | `pad_stub_4` | PS1: empty |
| 80061D9C | `demo_load` | loads the recorded input of the demo for this level |
| 80061E04 | `demo_next_input` | next button word of the recorded demo |
| 80061E6C | `module_store_code` | stores a loaded script module and links it |
| 80061F10 | `module_stub_1` | PS1: empty |
| 80061F18 | `module_free_code` | frees the code of a script module |
| 80061F70 | `module_add_reference` | use count of a script module +1 |
| 80061F94 | `module_release` | use count of a script module -1, frees it at 0 |
| 80061FF8 | `module_find_script` | finds a script by name inside a module |
| 80062078 | `module_loaded_callback` | called when the file of a script module has arrived |
| 800620D4 | `module_read_callback` | first step after the read: keeps the data address, queues module_loaded_callback |

### pathkern.c

| Address | Name | Meaning |
|---|---|---|
| 80062114 | `module_request_item` | find or start loading a script module item; returns the item, whose loaded bit the caller tests |
| 80062210 | `module_free_item` | frees one item of a module file |
| 80062294 | `module_find_file` | finds a loaded .GP file by name |
| 800622F0 | `module_register_file` | reads the directory of a .GP file, links its COMMON item |
| 80062474 | `module_unload_file` | frees a .GP file with all its items unless it is in use |
| 80062520 | `module_file_loaded` | callback of the disc: registers a loaded .GP file |
| 80062610 | `message_oldest` | last node of the message list = the oldest message |
| 80062648 | `message_free` | unlinks and frees a message |
| 800626B0 | `shared_value_add` | stores a named number in the first free of 220 slots; levels 8/9 count as 7, 0E/15/17/18 as 11 (hex) |
| 80062758 | `shared_value_free` | marks a slot free |
| 8006276C | `shared_value_find` | finds a named number by name, level and number |
| 80062834 | `stack_push` | pushes a value and the address of its variable (or 0) on a script stack (blocks of 8) |
| 80062904 | `stack_pop` | pops a value; 0 when the stack is empty |
| 80062988 | `stack_peek` | value at index -1 (top), -2, ... |
| 800629E4 | `stack_slot` | address behind entry -1, -2, ...: the variable an argument came from, otherwise the entry itself |
| 80062A54 | `script_free` | removes a script, its children (recursively) and its triggers |
| 80062C04 | `script_create` | new script at the end of the global list, first in the list of its owner or parent |
| 80062D60 | `script_start_by_name` | starts the script (name, kind) on an object |
| 80062DDC | `script_push_args` | pushes n arguments from an array on a script's value stack |
| 80062E50 | `script_push_args_va` | the same with C variable arguments |
| 80062E80 | `scripts_run_all` | one pass over all scripts: runs each until it yields, frees those with the stop flag |
| 80062F0C | `script_find_by_name` | searches a script list and its children by the name set with command 686 |
| 80062F9C | `entry_find_by_name` | finds a script entry by name in all loaded modules |
| 8006308C | `entry_find` | finds a script entry by name and kind |
| 800631AC | `entry_find_by_key` | same with the first 4 characters of the name as a number |
| 800632C4 | `trigger_free` | unlinks and frees a trigger |
| 80063440 | `trigger_fire` | starts the script of a trigger; removes the trigger unless it is kept |
| 80063528 | `event_raise_args` | raises an event with arguments: fires all matching triggers of the object, or of the global list for numbers above FFFF |
| 800635FC | `event_raise_array` | same with an argument array |
| 8006371C | `event_raise` | raises an event with one argument or none (0) |
| 80063754 | `trigger_create` | new trigger: when the event is raised, start the script |
| 80063878 | `script_owner_clear` | removes all scripts, triggers and messages of an object |
| 80063918 | `name_with_digit` | appends the first digit of a text to a name |
| 800639D8 | `script_run` | interpreter: decodes and runs commands of one script until one yields |
| 800642FC | `cmd_goto` | command 688 |
| 800643BC | `cmd_goto_if_zero` | command 675 |
| 800643E4 | `cmd_wait` | command 687 |
| 8006445C | `cmd_set_script_name` | command 686 |
| 80064484 | `trigger_create_from_args` | body of commands 684 and 509 |
| 800645A0 | `cmd_on_event` | command 684 |
| 800645C0 | `cmd_on_event_local` | command 509 |
| 800645E0 | `cmd_return` | command 683 |
| 80064664 | `cmd_stop_parent` | command 682 |
| 80064694 | `cmd_push` | command 681 |
| 800646C0 | `cmd_pop` | command 680 |
| 80064718 | `cmd_call` | command 679 |
| 80064764 | `cmd_stop_script` | command 677 |
| 800647C0 | `script_spawn_from_args` | body of the spawn commands 667-672 |
| 800648F0 | `cmd_spawn_child` | commands 671, 672 |
| 80064914 | `cmd_spawn_sibling` | commands 669, 670 |
| 80064938 | `cmd_spawn` | commands 667, 668 |
| 8006495C | `cmd_take_signal` | command 666 |
| 8006498C | `cmd_signal_script` | command 665 |
| 800649D8 | `cmd_wait_signal` | command 664 |
| 80064A0C | `cmd_with` | command 663 |
| 80064A58 | `cmd_end_with` | command 662 |
| 80064AAC | `cmd_send_message` | command 661 |
| 80064B30 | `message_broadcast` | sends a message to all actors of a tree whose collision interval field 1A4 matches |
| 80064BC4 | `cmd_send_message_to_kind` | command 104 |
| 80064C3C | `cmd_wait_message` | command 660 |
| 80064C60 | `cmd_receive_message` | command 659 |
| 80064D9C | `cmd_loop` | unused command: decrements the top of the call stack and jumps |
| 80064DE8 | `cmd_set_tint` | command 111: vertex colours of the actor |
| 80064EBC | `actor_spawn_child` | creates an actor attached to the current object and starts its script |
| 80064FB8 | `cmd_spawn_attached_actor` | command 160 |
| 80064FEC | `cmd_set_47a` | command 107 |
| 8006500C | `cmd_attach_to_bone` | command 110 |
| 80065080 | `cmd_random` | command 607 |
| 800650F4 | `array_create` | array of numbers for scripts |
| 80065154 | `array_free` |  |
| 800651B8 | `array_find` |  |
| 800651F0 | `cmd_array_create` | command 604 |
| 80065220 | `cmd_array_free` | command 603 |
| 80065258 | `cmd_array_get` | command 602 |
| 800652FC | `cmd_array_set` | command 601 |
| 8006537C | `shared_value_create_from_args` | body of the create commands, raises event 1002C |
| 800653E8 | `shared_value_set_from_args` | body of the set commands, raises event 1002C |
| 80065458 | `shared_value_get_from_args` | body of the get commands |
| 800654E0 | `shared_value_delete_from_args` | body of the delete commands |
| 800656DC | `scripts_pause` | pause count + 1 for a list of scripts and their children, except the running one |
| 80065744 | `scripts_resume` | pause count - 1, not below 0 |
| 800657C0 | `triggers_pause` | pause count + 1 except for one event number; argument 1 also sets the disabled flag |
| 8006581C | `triggers_resume` | clears the disabled flag, pause count - 1 |
| 80065AC4 | `cmd_remove_trigger` | command 599 |
| 80065C18 | `triggers_remove_except` | removes all triggers but those of one event |
| 80065CCC | `cmd_stop_other_scripts` | command 597 |
| 80065D14 | `cmd_set_pad_vibration` | command 570 |
| 80065E90 | `cmd_get_game` | command 567 |
| 80065EF8 | `cmd_find_actor_by_model` | command 556 |
| 80065F84 | `cmd_raise_event` | command 555 |
| 80066228 | `cmd_hurt_player` | unused by scripts |
| 80066300 | `cmd_detach_from_parent` | command 81 |
| 8006651C | `group_find` | by name and number |
| 8006659C | `group_free` | raises event 2 instead when the group is persistent |
| 8006665C | `group_join` | joins or creates a named group, starts the script (name, COMMON) of a new group |
| 800667A0 | `group_leave` | removes a member; the last one frees the group |
| 80066900 | `game_over_start` | starts the scripts maksku1 on the player and drawmen on the game |
| 80066AF0 | `cmd_load_module_item` | command 482 |
| 80066B9C | `cmd_unload_module_item` | command 481 |
| 80066D34 | `sky_quad_setup` | PS1: sky quad |
| 80066E14 | `sky_draw` | tiles of the sky from camera yaw and pitch |
| 800670F0 | `sky_loaded` | callback of the disc |
| 80067180 | `sky_load_request` |  |

### render3d.c

| Address | Name | Meaning |
|---|---|---|
| 8004DAAC | `textures_upload` | upload the textures of a model or cell and patch the texture coordinates of its polygons |
| 8004DE64 | `model_free` | free a model, its textures and its list entry |
| 8004DF88 | `animated_model_create` | create a Model from a loaded BOF file |
| 8004E1AC | `model_set_semi_transparent` | switch all polygons of a model to semi transparent or back |
| 8004E24C | `actor_make_tinted_polygons` | copy the polygons of an actor mixed with a colour (amount / 256), optional semi transparency |
| 8004E4F4 | `actor_draw_shadow` | draw the model from above into a small texture and lay it on the floor triangles |
| 8004EDD0 | `bone_rotation_x` | decode the x rotation of a packed bone frame |
| 8004EDEC | `bone_rotation_y` | decode the y rotation of a packed bone frame |
| 8004EE08 | `bone_rotation_z` | decode the z rotation of a packed bone frame |
| 8004EE24 | `bone_offset_x` | x offset of a bone from the frame or the fixed node value |
| 8004EE60 | `bone_offset_y` | y offset of a bone from the frame or the fixed node value |
| 8004EEA0 | `bone_offset_z` | z offset of a bone from the frame or the fixed node value |
| 8004EEDC | `skeleton_pose` | recursive: blend two frames, apply look rotations and bone scale, build matrices, transform or find a bone |
| 8004FD0C | `actor_bone_matrix` | world matrix of a bone; bone &lt;= 0 gives the actor matrix |
| 8004FE88 | `actor_draw_animated` | pose and draw an animated model with lights, tint and attached actors |
| 8005045C | `actor_build_static_copy` | freeze the current pose into a flat mesh (actor 74) |
| 80050AEC | `command_make_static_copy` | command 86 |
| 80050B44 | `file_get_size` | size of an open file handle (offset 44) |
| 80050B50 | `data_file_copy_handle` | PS1: copy the CD handle of the DAT archive |

### scriptops.c

| Address | Name | Meaning |
|---|---|---|
| 8006F2F4 | `water_height_at` | height of the water surface over x, z: the first triangle of the cell's water; 0xFFFFFF without water |
| 8006F5A8 | `wave_tables_init` | sine tables of the water surface for an amplitude |

### sound.c

| Address | Name | Meaning |
|---|---|---|
| 80072BDC | `sound_bank_play` | plays entry id of a bank: one-shot, tracked voice, sequence or group; volume/pan -1 = default, -2 = keep; returns entry or -1 |
| 800730C8 | `stream_play_from_file` | plays XA clip a (15 channels per block) of a sound file with volume b, pan c; returns 1 if started or queued |
| 800732F4 | `stream_play_from_file_with_callback` | same and calls f when the clip has ended |
| 80073360 | `stream_play` | plays XA clip a of the sound file with this id; d = 1 lets the next clip queue behind it |
| 800733F8 | `stream_play_with_callback` | stream_play that calls f when the clip has ended |
| 80073464 | `sound_play` | plays sound a of bank id with volume b and pan c (-1 = default, -2 = keep); returns entry or -1 |
| 800734D8 | `music_start` | starts entry idx of a bank as the current music and resets the marker state |
| 80073670 | `music_start_by_bank_id` | music_start for a bank found by id |
| 800736D4 | `music_set_paused` | pauses or resumes all playing sequences of the music |
| 800738D0 | `music_stop` | stops all sequences of the music, no current music afterwards |
| 800739A8 | `music_refresh_volume` | sends the current music volume to all sequences; volume 0 pauses |
| 80073B0C | `music_fade_volume` | fades the music to vol (-1 default, -3 to 0 then stop) in speed frames; mode 3 rescales a running fade |
| 80073EAC | `sound_bank_fade_volume` | fades the volume of a bank entry (vol -1 default, -3 to 0 then stop), c = frames |
| 800744B0 | `sound_fade_volume` | sound_bank_fade_volume for a bank found by id |
| 8007452C | `sound_bank_get_volume` | volume of a bank entry: b -1 = default, -2 = current |
| 80074638 | `sound_get_volume` | sound_bank_get_volume for a bank found by id |
| 80074698 | `sound_set_paused` | silences (1) or restores (0) all tracked voices while the game is paused |
| 80074808 | `sound_bank_slide_pan` | slides the pan (degrees) of a bank entry to b in direction c, d = frames |
| 80074C68 | `sound_slide_pan` | sound_bank_slide_pan for a bank found by id |
| 80074CE4 | `sound_bank_slide_pitch` | slides the note of a bank entry to b (-1 = default), c = frames, d = 3 rescales a running slide |
| 8007514C | `sound_slide_pitch` | sound_bank_slide_pitch for a bank found by id |
| 800751C8 | `sound_bank_get_pitch` | note of a bank entry: mode -1 = default, -2 = current |
| 800752C4 | `sound_get_pitch` | sound_bank_get_pitch for a bank found by id |
| 80075324 | `sound_bank_stop` | stops the voices or the sequence of a bank entry |
| 80075468 | `sound_stop` | sound_bank_stop for a bank found by id |
| 800754A4 | `reverb_enable` | turns the reverb on with the stored depth |
| 800754D4 | `reverb_disable` | sets the reverb depth to 0 |
| 80075500 | `reverb_set` | sets reverb type (-1 = off) and depth |
| 800755B8 | `sound_bank_find` | loaded bank with this four-character id or 0 |
| 80075600 | `sound_bank_find_by_slot` | loaded bank with this VAB slot number or 0 |
| 80075648 | `sound_bank_find_free_slot` | free bank slot 0..15 or -1 |
| 80075680 | `music_sequence_find` | open sequence with this id or 0 |
| 800756CC | `music_sequence_find_free_slot` | free sequence slot 0..5 or -1 |
| 80075704 | `music_sequence_slot_of_handle` | slot of the open sequence with this library handle |
| 8007574C | `stream_file_find_free_slot` | free slot 0..5 in the XA file table or -1 |
| 80075784 | `stream_file_find` | registered XA file with this id (0x6D646C67 mdlg dialog, 0x63616E64 cand cutscenes) or 0 |
| 800757C4 | `sound_apply_voice_volume` | sets left/right volume of all voices of a playing entry |
| 800758C0 | `voice_compute_volume` | left/right voice volume from bank, program and tone volumes and pans |
| 80075B5C | `voice_mask_nth` | number of the n-th set bit of a 24-bit voice mask |
| 80075BAC | `sound_compute_left_right` | volume and pan in degrees (0 front, 90 right, 180 behind) to left/right with the category volume idx |
| 80075E40 | `angle_difference_in_direction` | signed way in degrees from arg1 to arg2 going in direction arg0 |
| 80075EB0 | `sound_fade_get_or_create` | fade record for (type, bank, entry), created if missing |
| 8007600C | `sound_fade_find` | fade record for (type, bank, entry) or 0 |
| 800760D0 | `sound_fade_allocate` | free record out of 8 or 0 |
| 80076138 | `sound_fade_remove` | unlinks a fade record and returns the next one |
| 80076194 | `sound_fade_finish` | jumps to the targets of all fades of a bank entry and removes them |
| 8007627C | `sound_system_start` | calls sound_system_init with streaming enabled |
| 8007629C | `level_sounds_load` | unloads banks the new sound table entry does not use and starts loading the missing ones |
| 80076698 | `level_sounds_load_by_name` | level_sounds_load for a level name |

### soundcmd.c

| Address | Name | Meaning |
|---|---|---|
| 80098ED4 | `dialog_player_hurt` | hero is hurt: damage type a (0xC burn/hazard, 0x65 ...), b = health left; dead: death line, else ouch line or grunt |
| 800991C0 | `script_player_hurt_voice` | script command 646 |
| 800991F8 | `dialog_long_fall` | falling scream lines 0x10B..0x110 (player state 0x19), sets fall_line_played |
| 8009927C | `dialog_item_pickup` | line for a picked up item (1,2,3,4,5,7 weapons, 19 health, 20 life, 22 god mode, 23 casper) |
| 800995C4 | `script_first_teleport_line` | script command 508: line 0x4B once per game |
| 80099640 | `script_enemy_voice` | script command 625: dialog_enemy_event(ARG0, this actor) |
| 80099670 | `dialog_enemy_event` | hero line about enemy o: a>=0 kill by that damage type, -2 no effect, -3/-4 enemy cry when hit, -5 taunt; depends on model name |
| 80099DF8 | `dialog_ledge_climb` | effort line (5 clips) when the player grabs or climbs a ledge |
| 80099EA4 | `dialog_babe_comment` | hero comment about a babe: 1 = 8 clips, 2 = 14 clips (babe saved); returns index + 1 |
| 80099F84 | `script_babe_comment` | script command 507 |
| 80099FAC | `script_babe_voice` | script command 506: babe speaks at a point |
| 8009A0D0 | `script_play_beam_grunt` | script command 626: random grunt of bank bd01 at a point at most every 45 frames |
| 8009A178 | `dialog_rapid_fire` | called for each shot: after 11 quick shots with no enemy near a line about wasting ammunition (every 10 minutes) |
| 8009A2D4 | `script_tiny_boss_voice` | script command 505 |
| 8009A3B0 | `script_crystal_boss_voice` | script command 504 |
| 8009A430 | `script_ant_wizard_voice` | script command 503 |
| 8009A4B0 | `dialog_play_event_line` | plays the line for story event id if the player faces angle within 61 degrees; returns -1 when it could not play |
| 8009B274 | `script_play_event_line` | script command 510 |
| 8009B2A8 | `dialog_play_volume_sample` | plays a sample clip after the dialog volume was changed in the menu |
| 8009B328 | `dialog_play_card_line` | plays voice clip card_screen_lines[i] (no caller seen here) |

### soundsys.c

| Address | Name | Meaning |
|---|---|---|
| 80070C18 | `sound_system_init` | starts the sound library, clears banks, sequences and fades, all category volumes 127, stereo; flag = streaming allowed |
| 80070DB8 | `cd_volume_reset` | cancels a CD volume fade and sets it to maximum |
| 80070E18 | `cd_volume_fade_out` | fades the CD/XA volume to 0 in v frames, 0 = at once |
| 80070F40 | `sound_set_stereo` | 1 = stereo, 0 = mono |
| 80070F84 | `sound_get_stereo` | returns the stereo setting |
| 80070F90 | `sound_bank_open` | opens a bank and transfers its whole body |
| 80070FB0 | `sound_bank_transfer_part` | transfers the next part of a bank body to SPU memory |
| 80071038 | `sound_bank_open_partial` | opens a bank header and transfers the first part (size 0 = everything) |
| 800712D0 | `sound_bank_transfer_poll` | registers the bank when its transfer is complete |
| 8007132C | `sound_bank_set_transfer_callback` | function and two arguments to call after the bank transfer |
| 80071340 | `stream_file_register` | adds an XA file description to the table and looks up its disc sector |
| 800713AC | `stream_set_position_callback` | function to call when the clip reaches position b (-1 = end), c = extra argument |
| 800713C0 | `music_sequence_open` | opens a loaded sequence file with its bank and installs the marker handler; 1 = ok |
| 800714F0 | `sound_bank_mark_unlinked` | clears bit 31 so that sound_banks_link processes the bank again |
| 80071508 | `sound_banks_link` | resolves references between banks and to sequences, then sets the reverb (type, depth) |
| 80071A7C | `sound_unload_all` | stops everything and closes all banks and sequences |
| 80071CDC | `sound_bank_close` | stops all sounds of a bank and closes it |
| 80071DC0 | `music_sequence_close` | stops and closes a sequence and removes it from the table |
| 80071F8C | `sound_update` | once per frame: steps all fades, bank transfer callback, stream position callback |
| 8007295C | `sound_system_shutdown` | reverb off, unload everything, stop the library |
| 800729C8 | `sound_get_category_volume` | volume 0..127 of category 0 effects, 1 music, 2 dialog |
| 800729E0 | `sound_set_category_volume` | sets a category volume and refreshes playing sounds |

### text.c

| Address | Name | Meaning |
|---|---|---|
| 800A07E0 | `card_save_write` | card screen state 10: builds title, icon and save header and writes the file; next state 0x11 / 7 / 1 |
| 800A0C7C | `card_fill_save_header` | fills one slot record (name, size, checksum, magic) and copies the save data |
| 800A0D50 | `card_select_port` | switches between card slot 1 and 2 with the shoulder buttons |
| 800A0E5C | `card_screen_flip` | draws world and tint behind the card screen and flips the display buffers |
| 800A1180 | `text_init` | resets the text system: maximum of a0 primitives, optional own primitive buffer a1 |
| 800A11CC | `font_load` | loads a font texture (TIM) and fills page, palette and origin of the font record |
| 800A14A0 | `text_begin_frame` | resets the primitive counter and swaps the text buffer |
| 800A14BC | `text_set_color` | sets the text colour, -1,-1,-1 = default colour of the font |
| 800A1528 | `text_set_style` | font, proportional, scale (0x1000 = 1), semi-transparent, blend mode, draw layer; -1 keeps a value |
| 800A15E8 | `font_line_height` | height of a text line at the current scale |
| 800A163C | `text_width` | width of a string in pixels at the current scale (skips % and ~ codes) |
| 800A180C | `text_draw_char` | draws one character |
| 800A1838 | `text_draw_alias` | calls text_printf without changes |
| 800A1858 | `text_set_immediate` | 1 = draw at once instead of into the ordering table |
| 800A1864 | `text_printf` | printf-style text at x,y; %j = waving height of alternate letters; each letter gets a grey shadow |
| 800A23B0 | `text_draw_centered` | draws string a2 centred at x = a0, y = a1 with wave height a3 |
| 800A2430 | `text_from_sjis` | converts a Shift-JIS card title to ASCII; 0 if nothing was readable |
| 800A250C | `char_from_sjis` | converts one Shift-JIS code to ASCII, 0xFF unknown |
| 800A25D8 | `text_to_sjis` | converts an ASCII string to Shift-JIS for the card title |
| 800A2654 | `char_to_sjis` | converts one ASCII character to Shift-JIS |
| 800A2760 | `level_title_find` | title text block (several zero-terminated lines) of a level id or 0 |

### texture.c

| Address | Name | Meaning |
|---|---|---|
| 8003D648 | `vram_allocate` | finds free VRAM for a texture of width x height in the quad tree |
| 8003DAE0 | `vram_init` | clears the VRAM quad tree and the palette map |
| 8003DBF0 | `texture_stub_1` | PS1: empty |
| 8003DBF8 | `palette_allocate_256` | PS1: reserves a 256 color CLUT row |
| 8003DC64 | `palette_free_256` | PS1: frees a 256 color CLUT row |
| 8003DCBC | `palette_free_16` | PS1: frees a 16 color CLUT |
| 8003DCDC | `palette_allocate_16` | PS1: reserves a 16 color CLUT |
| 8003DD68 | `polygon_init_pair` | sets primitive type and semi transparency in the copies for both draw buffers |
| 8003DEC4 | `model_find` | returns a loaded model by name |
| 8003DF9C | `vertex_find` | index of the vertex with the same coordinates in a model vertex list, -1 none |
| 8003E018 | `vertex_copy_accumulate` | copies a vertex, counts it and adds its absolute coordinates to running sums |
| 8003E09C | `actor_mark_removed_tree` | marks an actor and all its children as being removed |
| 8003E0F8 | `texture_find` | returns a loaded texture by name |
| 8003E158 | `texture_stub_2` | PS1: empty |
| 8003E160 | `lights_set_for_actor` | sets light directions and colors: the three game lights or the own light of the actor |
| 8003E3A8 | `actor_update_loop_sounds` | updates volume, pan and pitch of the looping sounds of an actor from its distance; ends timed ones |
| 8003E538 | `texture_create` | adds a texture node and starts the asynchronous load |
| 8003E638 | `texture_release` | lowers the use count, at 0 frees VRAM and node |
| 8003E738 | `texture_acquire` | returns the texture of this name with use count +1, loads it when needed |
| 8003E808 | `texture_loaded_callback` | marks a texture as loaded and waiting for upload |
| 8003E838 | `texture_upload_tim` | allocates VRAM and palette, uploads the TIM, returns the packed texture info |
| 8003EB94 | `texture_process_uploads` | once per frame: uploads all textures whose file has arrived |
| 8003ECC0 | `texture_get_info` | packed texture info if the texture is ready, else 0 |
| 8003ED40 | `command_no_operation_texture` | unused command, does nothing |
| 8003ED60 | `actor_model_name_number` | number inside the model name of an actor (0 none, 2 without model) |
| 8003EDE4 | `loop_sound_find` | finds a looping sound by loop id in an owner list |
| 8003EE14 | `clear_flag_ccc88` | clears D_800CCC88 |
| 8003EE30 | `texture_stub_3` | PS1: empty |
| 8003EE38 | `texture_stub_4` | PS1: empty |

## Globals

| Address | Name | Type | Meaning |
|---|---|---|---|
| D_800100AC | `unknown_flag_800100AC` | s32 | ? set by command 703 |
| D_800100B2 | `option_invert_y` | s16 | inverted y for swimming and jetpack; survives program change |
| D_800100B4 | `finish_code` | s32 | 2/3 = game finished, passed to FRONTEND |
| D_800100B8 | `option_flags` | u32 | cheat and option bits, 0x8000 inverts water tint, 0x2000 weapon option |
| D_800BFB2C | `sky_names` | char*[] | BLACK SPORT1 SPORT2 SPORT3 DESERT SPIRE CITY |
| D_800BFB50 | `level_names` | char*[50] | 0 SPORT1 1 SPORT2 2 SPORT3 3 BABES 7 DESERT1 8 DESRTANT 9 DESRTSWM 12 CITY1 14 CITY3 15 SPIRE1 17 FORT1 21 FORT5 ... |
| D_800BFC1C | `script_module_names` | char*[] | PATHS DYLAN MENU DAVE MATT CHARDEF LEVELS BUZZ |
| D_800BFC50 | `pad_event_map` | PadMap[] | button mask to event code |
| D_800BFCD4 | `triangle_strides` | s32[20] | bytes per level triangle by type: 1 = 44, 3 = 56, 17 = 56 |
| D_800BFD24 | `polygon_codes` | u8[4][20] | PS1 primitive code by type |
| D_800BFDA4 | `camera_focus_freeze_frames` | s32[3] | frames the focus stays still, tuning table |
| D_800BFDB4 | `polygon_type_sizes` | s32[20] | bytes per polygon for each of the 20 types |
| D_800BFE04 | `polygon_color_offsets` | s32[20] | offset of the first colour by type |
| D_800BFE54 | `collision_strides` | s16[40] | bytes per triangle and per marker: 36,32,44,32,48,32,56,32 ... |
| D_800C1554 | `loaded_banks` | ptr:SoundBank[8] | banks of the current level |
| D_800C1574 | `music_load_state` | s32[14] | [0] loading, [1] track being loaded, [5] change requested, [6] requested track |
| D_800C1584 | `music_start_when_loaded` | s32 |  |
| D_800C1590 | `level_sounds_loading` | s32 |  |
| D_800C1594 | `level_sounds_requested` | s32 | index being loaded |
| D_800C15A4 | `level_sounds_pending` | s32 | another request waits (index in D_800C15A8) |
| D_800C15AC | `level_sound_table` | LevelSound[22] | sound banks and music per level name, ends with "NULL" |
| D_800C1CB0 | `character_definitions` | CharacterDef[80] | filled by chardef scripts, stride 0x64 |
| D_800C1CC4 | `anim_sets` | AnimSet[66] | 0x64 bytes each |
| D_800C3BF0 | `anim_carry_remap` | s32[] | player animation used while carrying a babe, by animation id |
| D_800C3C30 | `movement_mode_anim_sets` | s32[6] | anim set per movement mode: 0 0 0 2 3 0 |
| D_800C3C50 | `emitter_defs` | EmitterDef[29] | 0x1C bytes: 0 bubbles, 1 plasma sparks, 2 red smoke, 3-4 green smoke, 5 plasma steam, 6-8 white debris, 9-11 smoke puffs, 12-13 splats, 14 flame sparks, 15 green rising smoke, 16 ice, 17-19,21,22 monster bits, 20, 23-25 smoke columns, 26 surface bubbles, 27 surface smoke, 28 feathers |
| D_800C3F7C | `billboard_defs` | BillboardDef[40] | 0x14 bytes: 0 PUFF, 1 EXP_16, 2 FIREBALL, 3-5,27 FLARE, 6,8 CHARGE, 7,9 CHARGING, 10 PLASMA, 11,29 BLSTPLAS, 12 NUKE, 13 RINGS, 14 FLASH, 15 ZAP, 16 NUFIRE, 17 NFLASH, 18 JET, 19 JETPUFF, 20 STEAM1, 21 STEAM2, 22 FIREGLOW, 23 TRANSP, 24 CLONE, 25 FORCE, 26 NUKE2, 28 EXP_16BW, 30-31 LITNING, 32 BUBBLE, 33-38 monster bits, 39 SHADOW |
| D_800C429C | `pistol_colors` | u8[5][4] | r,g,b by charge + level: red, yellow, blue, white |
| D_800C42AC | `weapon_definitions` | ptr:WeaponDefinition | 32 records of 28 hex bytes: ammo, delay, damage, flags, sounds |
| D_800C47AC | `effect_texture_sets` | ptr:char | 7 sets of 3 texture names |
| D_800C4804 | `weapon_model_names` | ptr:char | index = weapon id - 2: RAPID FLAME HEAT INSTA FREEZE NUKE1 MEGA |
| D_800C4820 | `weapon_captions` | ptr:char | by weapon id 2-8: ATOMDICER, KRISPI 500, LOKENBURN, XENOMATIK, CHILCO 350, NUKE-O-MATIK, FISSION |
| D_800C4844 | `music_channel_mutes` | s32[32] |  |
| D_800C4944 | `cutscene_clips` | s16[9][2] | XA clip per cutscene: 0,1,2,6,3,5,8,7,9 |
| D_800C4968 | `grunt_sounds` | s16[6] | 4,1,2,3,5,0 in bank bd01 |
| D_800C4974 | `clips_ouch_healthy` | s16[5] | 0x18-0x1C, health above 4000 |
| D_800C4980 | `clips_death` | s16[5] | 0x1D-0x21 |
| D_800C498C | `clips_long_fall` | s16[6] | 0x10B-0x110 |
| D_800C4998 | `clips_pickup_special` | s16[8] | 0x24-0x2B, weapons 2, 4, 7 |
| D_800C49A8 | `clips_pickup_weapon_3` | s16[6] | 0x2C-0x31 |
| D_800C49B4 | `clips_pickup_laser` | s16[7] | 0x32-0x38 |
| D_800C49C4 | `clips_pickup_health` | s16[5] | 0x39-0x3D |
| D_800C49D0 | `clips_pickup_casper` | s16[5] | 0x45-0x49 |
| D_800C49DC | `clips_kill_many` | s16[10] | 2 or more enemies near; excluded clips per enemy class in D_800C49EC |
| D_800C4A04 | `clips_kill_last` | s16[10] | fewer than 2 enemies near; excluded clips in D_800C4A14 |
| D_800C4A2C | `clips_no_effect` | s16[11] | 0x5F-0x67, 0x106, 0x108 |
| D_800C4A44 | `clips_cry_pear` | s16[17] | enemy cries of PEAR*, SCUBALD, HOVE* |
| D_800C4A68 | `clips_cry_ebg` | s16[7] | EBG* |
| D_800C4A78 | `clips_cry_elite` | s16[11] | ELIT* |
| D_800C4A90 | `clips_cry_arab` | s16[11] | ARAB* |
| D_800C4AA8 | `clips_climb` | s16[5] | 0x6C-0x70 |
| D_800C4AB4 | `clips_babe_comment_1` | s16[8] | 0x71-0x78 |
| D_800C4AC4 | `clips_babe_saved` | s16[14] | 0x79-0x86 |
| D_800C4AE0 | `clips_babe_voice` | s16[19] | 0-0x12 |
| D_800C4B08 | `grunts_beam` | s16[6] | 7-12 in bank bd01 |
| D_800C4B7C | `clips_volume_sample` | s16[5] | 103, 262, 84, 48, 101 |
| D_800C4BA4 | `save_locations` | {char[16] name, u8 level}[13] | 17 bytes each: SPACE PORT 1=0, 2=1, 3=2, DUNES=7, CAVES=8, DEPTHS=9, ALIENVILLE=12, SPIRE MAZE=15, FORTRESS=17, RUINS 1=23, SEWERS=14, RUINS 2=24, THRONE=21 |
| D_800C4C94 | `card_states` | func[21] | states of the memory card screen |
| D_800C4EF8 | `level_titles` | {s32 id, str}[14] | levels 0,1,2,7,8,9,12,14,15,17,23,24,6,21; lines separated by zero bytes |
| D_800C4F94 | `menu_pause_items` | MenuItem[4] |  |
| D_800C5058 | `menu_options_items` | MenuItem[5] |  |
| D_800C50E4 | `menu_sound_items` | MenuItem[7] |  |
| D_800C51A8 | `menu_quit_items` | MenuItem[3] |  |
| D_800CCA98 | `entry_portal` | ptr:Portal | portal the player came through |
| D_800CCC70 | `texture_list` | ptr:Texture | loaded textures |
| D_800CCC74 | `model_list` | ref:Model | loaded models |
| D_800CCC80 | `held_texture_pool` | Pool | 25 of 0xC |
| D_800CCC84 | `loop_sound_pool` | Pool | 10 of 0x30 |
| D_800CCC90 | `loop_sound_list` | ptr:LoopSound | all looping sounds |
| D_800CCCC4 | `draw_buffer_index` | s32 | 0/1 buffer drawn to |
| D_800CCCC8 | `camera_shake` | s32 | earthquake strength, added to the eye height every other frame |
| D_800CCCCC | `player_hazard_sound_timer` | s32 | frames until the next burning sound |
| D_800CCCD0 | `player_previous_movement_mode` | s32 | to notice changes of GameState 90 |
| D_800CCCD4 | `player_swim_frames` | s32 | time in water |
| D_800CCCD8 | `player_can_act` | s32 | 1 = may use or hit (standing on ground) |
| D_800CCCDC | `player_walking` | s32 | R1 held or stick pushed only a little |
| D_800CCCE0 | `player_previous_anim` | s32 | anim of the last frame |
| D_800CCCE4 | `player_quicksand_depth` | s32 | how deep the player sank, FFFFFF = swallowed |
| D_800CCCEC | `player_hazard_type` | s32 | 1 burning floor 2 lava wall 3 deadly surface 4 killed by enemy |
| D_800CCCF0 | `player_burning_frames` | s32 | burning goes on for this time after leaving the surface |
| D_800CCCF4 | `player_airborne` | s32 | 1 = in the air without ground control |
| D_800CCCF8 | `player_takeoff_yaw` | s32 | yaw at the start of a jump |
| D_800CCCFC | `player_takeoff_speed` | s32 | speed at the start of a jump |
| D_800CCD00 | `player_fall_start_y` | s32 | height where the fall began, for fall damage |
| D_800CCD04 | `jetpack_wanted` | s32 | 1 = switch the jetpack on when its anims are loaded |
| D_800CCD08 | `player_exit_anim` | s32 | death or level exit animation is running |
| D_800CCD0C | `seamless_loading` | s32 | the player was just set back (80040DA0): nothing moves until what he now needs is loaded, at most 451 frames |
| D_800CCD10 | `player_off_ground_frames` | s32 | frames without floor contact |
| D_800CCD14 | `player_in_air` | s32 | jump or fall is running |
| D_800CCD18 | `used_face` | ptr:Face | usable face in front of the player |
| D_800CCD1C | `used_face_level` | ref:Level | level of used_face |
| D_800CCD20 | `used_face_cell_x` | s32 | cell of used_face |
| D_800CCD24 | `used_face_cell_z` | s32 | cell of used_face |
| D_800CCD2C | `idle_variation` | s32 | variant of idle set 11 to load next |
| D_800CCD34 | `camera_start_heading` | s32 | yaw of the start point, used until the camera follows |
| D_800CCD38 | `player_body_yaw` | s32 | direction of the body, turned to the wanted yaw |
| D_800CCD3C | `player_body_yaw_previous` | s32 | body yaw of the last frame |
| D_800CCD40 | `player_turn_idle_frames` | s32 | frames without turning |
| D_800CCD44 | `player_turning_in_place` | s32 | 1 while turn anims 17, 18 run |
| D_800CCD48 | `player_frames_since_hurt` | s32 | since the hurt anim |
| D_800CCD4C | `ledge_shuffle_anim` | s32 | 23 or 24 while moving along a ledge |
| D_800CCD58 | `saved_camera_mode` | s32 | camera mode to return to after free look |
| D_800CCD5C | `updated_actor_count` | s32 | actors updated this frame |
| D_800CCD74 | `player_death_delay` | s32 | frames until the death anim starts |
| D_800CCD9C | `player_hurt_cooldown_until` | s32 | no new touch damage before this time |
| D_800CCDB0 | `player_last_free_x` | s32 | ? last position not blocked |
| D_800CCDB4 | `player_last_free_z` | s32 | ? last position not blocked |
| D_800CCDBC | `aim_jitter` | s32 | random angle error of confused enemies, -0x200..0x1FF, renewed now and then |
| D_800CCDCC | `player_last_surface` | s32 | surface type of the last frame |
| D_800CCDD0 | `last_anim_sound` | s32 | avoids playing the same footstep twice |
| D_800CCE08 | `file_request_pool` | Pool | 12 of 0x18 |
| D_800CCE0C | `asset_loads_pending` | s32 | asset loads pending |
| D_800CCE34 | `file_requests` | ref:FileRequest | read queue |
| D_800CCE6C | `load_tag` | s32 | 1..255 |
| D_800CCE88 | `start_position_index` | s32 | which of the three starts of a level is used |
| D_800CCE8C | `active_placement_count` | s32 | actors spawned from placements that are not level objects |
| D_800CCF60 | `next_load_priority` | s32 | set by command 473, used once by request_model |
| D_800CCF98 | `floor_level` | ref:Level | level of the floor under the mover |
| D_800CCFA0 | `updating_actor` | ref:Actor | actor being moved or updated now |
| D_800CCFA4 | `player_level_id` | s32 | level id where the player stood last; a change raises events 2 and 3 |
| D_800CCFC4 | `controls_mirrored` | s32 | mirror mode: left and right swapped |
| D_800CCFC8 | `pad_locked` | s32 | input lock |
| D_800CCFCC | `save_requested` | s32 | save game after this frame |
| D_800CD02C | `background_loaded_id` | s32 | 0 = none (BLACK) |
| D_800CD030 | `background_loading` | s32 | 1 while a sky model is read |
| D_800CD044 | `cell_textures_waiting` | s32 | cells with data but without textures, all levels |
| D_800CD048 | `cell_loads_active` | s32 | ? running cell reads |
| D_800CD074 | `cell_texture_loads_active` | s32 | running texture reads |
| D_800CD078 | `cells_loaded` | s32 | cells with data in memory |
| D_800CD0C0 | `stereo` | s16 |  |
| D_800CD0C2 | `cd_volume` | s16 |  |
| D_800CD0C4 | `music_entries` | ptr:SoundEntry | entries of the bank of the current music, 0 = none |
| D_800CD0C8 | `current_music_bank` | ref:SoundBank |  |
| D_800CD0CC | `current_music_entry` | s16 |  |
| D_800CD0D0 | `music_paused` | s32 |  |
| D_800CD0D8 | `sounds_paused` | s16 |  |
| D_800CD0F0 | `sound_fades` | ref:SoundFade | running fades; pool of 8 at D_801F9B18 |
| D_800CD0F4 | `reverb_type` | s16 |  |
| D_800CD0F6 | `reverb_depth` | s16 |  |
| D_800CD0F8 | `reverb_is_on` | s16 |  |
| D_800CD108 | `stream_volume` | s16 | volume of the last clip (played at 60 %) |
| D_800CD10A | `stream_pan` | s16 |  |
| D_800CD10C | `stream_callback` | func |  |
| D_800CD110 | `stream_can_queue` | s32 | the playing clip lets the next one queue |
| D_800CD11C | `music_danger_smooth` | s32 | danger 0..100 that falls slowly |
| D_800CD124 | `music_not_started` | s32 | 1 = loaded but not started |
| D_800CD128 | `music_is_faded_out` | s32 |  |
| D_800CD12C | `near_enemy_count` | s32 | living enemies within danger_distance_max |
| D_800CD130 | `near_tiny` | s32 | 1 = a TINY* boss is near |
| D_800CD134 | `near_other_target_count` | s32 | actors of type 8, 0x40, 0x400 nearby |
| D_800CD138 | `grunt_last_frame` | s32 |  |
| D_800CD13C | `dialog_last_frame` | s32 | frame of the last line |
| D_800CD140 | `voice_interval_min` | s32 | tuning: 180 ticks between spoken lines, set from voice_frequency |
| D_800CD144 | `voice_interval_decay` | s32 | tuning: 600 ticks, after it the chance to speak changes |
| D_800CD148 | `voice_frequency` | s32 | option 0..10, default 10; 0 = hero does not talk |
| D_800CD150 | `dialog_is_centred` | s32 | 1 = hero is speaking |
| D_800CD15C | `music_track_pending` | s32 | track to load after the banks |
| D_800CD160 | `level_sounds_pending_after_music` | s32 |  |
| D_800CD164 | `level_sound_index` | s32 | current index in level_sound_table, -1 none |
| D_800CD168 | `music_track_index` | s32 | current music index, -1 none |
| D_800CD1AE | `player_step_surface` | s16 | as Actor 0x48C |
| D_800CD1B8 | `anim_data_used` | s32 |  |
| D_800CD220 | `emitter_pool` | Pool | 24 of 0xC0 |
| D_800CD224 | `emitter_node_pool` | Pool | 80 of 0x4C |
| D_800CD228 | `tagged_objects` | ptr:TaggedObject | first tagged object |
| D_800CD2E0 | `emitters_used` | u32 | one bit per emitter slot (32) |
| D_800CD2E4 | `rigid_model_pool` | ptr:Pool | rigid model pool |
| D_800CD2FC | `screen_sprites` | ptr:ScreenSprite | first screen sprite |
| D_800CD300 | `lives_sprite` | ptr:ScreenSprite | BLASTO face of the lives counter |
| D_800CD3DC | `billboards_used_low` | u32 | slots 0..31 |
| D_800CD3E0 | `billboards_used_high` | u32 | slots 32..61 |
| D_800CD3E4 | `lives_moved_up` | s32 | player had the jetpack when the counter was made |
| D_800CD400 | `health_display_timer` | s32 | frames the health meter stays visible, set to 46 hex |
| D_800CD404 | `health_bar_always` | s32 | 1 = never hides |
| D_800CD410 | `displayed_health` | s32 | tuning: 6000, value of the health bar that follows health |
| D_800CD414 | `boss_bar_frame` | s32 | boss bar frame |
| D_800CD418 | `boss_health_seen` | s32 | boss health seen |
| D_800CD41C | `boss_bar_timer` | s32 | 75 frames |
| D_800CD420 | `health_bar_color` | u32 | tuning: 0x801E1E |
| D_800CD424 | `shown_air` | s32 | shown air |
| D_800CD42C | `shown_fuel` | s32 | shown fuel |
| D_800CD430 | `player_big_health` | s16 | 1 = maximum health is 8000 instead of 6000 dec |
| D_800CD432 | `current_weapon` | s16 | 0 or 1 = blaster, else weapon id |
| D_800CD434 | `blaster_level` | s16 | 0..2 |
| D_800CD436 | `ammo` | s16 | shots left of current_weapon |
| D_800CD438 | `weapon_banner_blink` | s32 | blink counter of the banner |
| D_800CD51A | `weapon_fire_flag` | s16 | ? flag of weapon_give, near the fire timers 51C and 51E |
| D_800CD51C | `pistol_charge` | s16 | >0 charge frames, &lt;0 reload |
| D_800CD51E | `special_charge` | s16 | same for the special weapon |
| D_800CD520 | `pistol_shot_queued` | s16 | pressed during reload |
| D_800CD522 | `special_shot_queued` | s16 | special shot queued |
| D_800CD524 | `projectiles_muted` | s16 | not 0 = no fire sound |
| D_800CD526 | `heavy_effect_timers` | u16 | two byte timers |
| D_800CD528 | `flame_stream` | s16 | stream number of the current flame burst |
| D_800CD52C | `weapon_update_frame` | s32 | last frame weapon_update ran |
| D_800CD530 | `unknown_530` | s32 | only cleared |
| D_800CD534 | `double_tap_active` | s32 | 1 = flame/freeze bomb is charging |
| D_800CD538 | `special_press_frame` | s32 | frame of the last press; second press within 6 frames = double tap |
| D_800CD53C | `double_tap_frame` | s32 | next one is possible after 31 frames |
| D_800CD540 | `ammo_display_timer` | s16 | frames the ammo meter stays visible |
| D_800CD542 | `pending_health` | s16 | health collected but not yet applied |
| D_800CD544 | `map_section_to_reveal` | s32 | section + 1 for the map screen, 0 = none |
| D_800CD548 | `recent_shot_index` | s32 | recent shot index |
| D_800CD5B4 | `lock_frame` | s32 | last frame of lock-on |
| D_800CD5B8 | `lock_timer` | s32 | 0..5 |
| D_800CD5BC | `trigger_state` | s32 | last result of weapon_read_triggers |
| D_800CD5C0 | `last_flame_frame` | s32 | last flame frame |
| D_800CD5C4 | `shot_counter` | s32 | rapid: sparks each 8th shot; flame: smoke each 6th |
| D_800CD5E8 | `flame_frame` | s32 | flame frame |
| D_800CD5EC | `ribbon_frame` | s32 | ribbon frame |
| D_800CD5F0 | `ribbon_length` | s32 | grows 0..25 |
| D_800CD69C | `music_danger` | s32 | 0..127 |
| D_800CD6A8 | `stream_position` | s32 | sectors |
| D_800CD6AC | `stream_mode_open` | s32 |  |
| D_800CD6B0 | `stream_playing` | s32 |  |
| D_800CD6C4 | `cutscene_playing` | s32 | no other voice lines |
| D_800CD6D4 | `archive_file_end` | s32 | end offset of the file found last |
| D_800CD6DC | `dialog_death_line_playing` | s32 | blocks further hurt lines |
| D_800CD6E0 | `dialog_blocked_until` | s32 | frame |
| D_800CD6F0 | `ouch_last_frame` | s32 |  |
| D_800CD6F8 | `fall_line_played` | s32 |  |
| D_800CD710 | `clips_pickup_rescue` | s16[3] | 0x3E-0x40, health below 1500 |
| D_800CD71C | `clips_pickup_life` | s16[4] | 0x41-0x44, extra life and god mode |
| D_800CD740 | `clips_kill_type_3` | s16[4] | 0x68-0x6B |
| D_800CD75C | `clips_taunt` | s16[3] | ?0xCF-0xD1, reason -5, used by script BLAS667, each clip once |
| D_800CD7E4 | `clips_babe_voice_short` | s16[3] | 0x15-0x17 |
| D_800CD7F8 | `clips_wasting_ammo` | s16[2] | 0x87, 0x88 |
| D_800CD988 | `fonts` | ptr:Font[1] | BFNTSMSM |
| D_800CD98C | `current_font` | ref:Font |  |
| D_800CD990 | `text_proportional` | s16 |  |
| D_800CD992 | `text_semi_transparent` | s16 |  |
| D_800CD994 | `text_blend_mode` | s16 |  |
| D_800CD9A8 | `text_immediate` | s32 |  |
| D_800CD9E8 | `menu_repeat_delay` | s32 |  |
| D_800CDA0C | `menu_cursor` | s32 |  |
| D_800CDA70 | `player_death_timeout` | s32 | frames in the death state, exit at 120 dec |
| D_800CDA7C | `player_landed_once` | s32 | 0 until the first landing in the level |
| D_800CDAC8 | `category_volumes` | s16[3] | effects, music, dialog 0..127 |
| D_800CDAF0 | `camera_right_x` | s32 | with D_800CDAF4 (z) and D_800CDAF8 (frame it is valid for) |
| D_800CDB10 | `music_variables` | u8[8] | set by scripts and markers |
| D_800CDB70 | `card_mode` | u8 | 0 load, 1 save |
| D_800CDBA8 | `card_check_countdown` | s8 | every 20 frames |
| D_800CDBC0 | `text_scale` | fx | 0x1000 = 1 |
| D_800CDBD4 | `text_layer` | s32 | ordering table index |
| D_800CDBD8 | `title_timer` | s32 | 150 frames |
| D_800CDBDC | `menu_root_page` | s32 | 0 or 2 |
| D_800CDBF0 | `card_slots` | CardSlot[2] |  |
| D_800CDC08 | `pad_previous_buttons` | s32[2] | buttons per port last frame |
| D_800CDC18 | `draw_buffer_index_copy` | s32 | same, used by the primitives |
| D_800CDC24 | `ray_hit_cell_x` | s32 | cell of the last hit |
| D_800CDC28 | `ray_hit_cell_z` | s32 | cell of the last hit |
| D_800CDC2C | `file_pool` | Pool | 6 of 0x60 |
| D_800CDC30 | `height_clip_min` | s32 | level triangles are cut to this height range; equal values = off |
| D_800CDC34 | `height_clip_max` | s32 | height clip max |
| D_800CDC38 | `hit_object` | ref:Actor | object of the last hit, 0 = level |
| D_800CDC40 | `player_start_x` | s32 | start position of the player |
| D_800CDC44 | `player_start_z` | s32 | start position of the player |
| D_800CDC4C | `pad_lock` | s32 | -1 at init, input lock mask |
| D_800CDC58 | `stream_files` | ptr:StreamFile[2] | XA\MAINDIAG.XH and XA\CANNED.XH |
| D_800CDC64 | `script_object` | ptr:u8 | object the running script works on, points at object + 0x10 |
| D_800CDC6C | `level_list` | ref:Level | loaded levels (at most 2), next at 14 |
| D_800CDC78 | `jetpack_height` | s32 | height reached by the jetpack |
| D_800CDC8C | `edge_guard_active` | s32 | 1 = player_stop_at_edge is used now |
| D_800CDC94 | `cell_cache_pool` | Pool | 2 caches of 100 cells |
| D_800CDC9C | `game_state` | ptr:GameState | the game object, 0x4E8 bytes, fields in D_fields.tsv |
| D_800CDCA0 | `archive_file` | s32 | open DAT file |
| D_800CDCB0 | `music_bank` | ref:SoundBank | bank of the current music |
| D_800CDCB8 | `demo_data` | ptr:s16 | recorded input |
| D_800CDCC4 | `ordering_table` | ptr:u32 | current ordering table |
| D_800CDCEC | `asset_count` | s32 | asset count |
| D_800CDCF8 | `heap_free_list` | ptr:HeapBlock | free blocks {next, size} |
| D_800CDD0C | `texture_pool` | Pool | 20 of 0x34 |
| D_800CDD20 | `vblank_count` | s32 | vblanks since the last swap; frame rate limited to 2 per frame = 30 fps |
| D_800CDD24 | `music_sequence` | ref:MusicSequence |  |
| D_800CDD30 | `collision_actor_count` | s32 | entries in D_801F3BE8 |
| D_800CDD38 | `triangle_hint` | ptr:LevelTriangle | triangle tested first |
| D_800CDD40 | `camera_wanted_rot` | vec3s16 | rotation of the view before smoothing |
| D_800CDD58 | `camera_wanted_arm_rot` | vec3s16 | rotation of the camera arm before smoothing |
| D_800CDD64 | `moving_player` | s32 | 1 while the player is moved |
| D_800CDD74 | `item_file_version` | s32 | version tag of the NMC file |
| D_800CDD7C | `soft_floor_depth` | s32 | ? depth in water or soft floor |
| D_800CDD84 | `off_level_flag` | s32 | 0x40 when there is no loaded cell under the mover |
| D_800CDD88 | `nearby_object_count` | s32 | entries in D_801F4310 |
| D_800CDD98 | `primitive_pointer` | ptr:u8 | next free primitive memory |
| D_800CDDB4 | `calibration_step` | s32 | low byte 1 left, 2 right, 3 down, 4 up, 5 centre (order as D_800C4F6C); 0x100 = started |
| D_800CDDDC | `side_dodge_speed` | s32 | sideways speed of a dodge |
| D_800CDDE8 | `highest_level` | s32 |  |
| D_800CDDEC | `demo_mode` | s32 | 1 = recorded input is played |
| D_800CDDF0 | `stick_left_x` | s32 | D_800CDDF8 left y, D_800CDDF4 right x, D_800CDDFC right y |
| D_800CDE00 | `player_collision_actor_count` | s32 | entries in D_801F4688 |
| D_800CDE04 | `ray_hit_level` | ref:Level | level of the last collision ray hit |
| D_800CDE08 | `text_color` | u8[3] |  |
| D_800CDE2C | `archive_directory` | ptr:LfsEntry | directory of the DAT file |
| D_800CDE3C | `cutscene_cue_index` | s32 | entry being filled |
| D_800CDE4C | `actor_pool` | Pool | 20 actors of 0x490 |
| D_800CDE78 | `gravity_start_frame` | s32 | ? frame from which gravity acts again |
| D_800CDE80 | `pad_buttons` | s32[2] | buttons per port this frame |
| D_800CDE88 | `cutscene_cue` | ptr:CutsceneCue | table being filled or next cue |
| D_800CDE94 | `stream_callback_position` | s32 | -1 = at the end |
| D_800CDEA4 | `clear_color` | u8[3] | bytes CDEA4 red, CDEA5 green, CDEA6 blue |
| D_800CDEC8 | `restore_player_flags` | s32 | ? bit 1 = take player pos from the save (D_801F9B08) and yaw (D_800CDC72) |
| D_800CDEE8 | `jetpack_dodge_state` | s32 | side dodge with L2/R2 while flying |
| D_800CDEFC | `script_argument_count` | s32 | number of arguments of the running command |
| D_800CDF04 | `level_pool` | Pool | 2 levels of 0x130 |
| D_800CDF1C | `menu_page` | s32 | 0 pause, 1 sound, 2 continue, 3 quit, 4 memory card, 5 options |
| D_800CE048 | `player_carried_motion` | vec3s32 | ? movement of the platform under the player |
| D_800CE108 | `music_layer_sets` | MusicLayerSet[16] |  |
| D_800D0D70 | `recent_shot_frames` | s32[4] | limits the pistol to 4 shots in 15 frames |
| D_800D11E0 | `texture_slots` | TextureSlot[190] | level textures shared by all loaded levels |
| D_800D2F98 | `flame_stream_ages` | u8[32] | 0 free; 0x80 = updated this frame |
| D_800D2FD8 | `billboards` | Billboard[62] | 0x48 bytes each; handle low 6 bits = slot + 1 |
| D_800D4148 | `light_direction_matrix` | MATRIX | three light directions |
| D_800D4168 | `camera_focus` | vec3s32 | smoothed point the camera looks at |
| D_801F20A0 | `camera_wanted_offset` | vec3s32 | offset from the focus before smoothing |
| D_801F28E0 | `anim_ranges` | AnimRange[] | animation ranges and body parts of all characters |
| D_801F3948 | `stick_center` | s32[4] |  |
| D_801F3958 | `anim_bank_priority` | table | priority of the banks |
| D_801F3968 | `card_directory` | CardFile[] | 40 bytes each, size 0xAAAAA ends |
| D_801F3BE8 | `collision_actors` | ref:Actor[63] | all actors that can collide, rebuilt per frame |
| D_801F3CE8 | `deferred_calls` | DeferredCall[32] |  |
| D_801F4060 | `stick_limits` | s32[2][4] |  |
| D_801F4088 | `palette_map` | table | PS1: used CLUT rows |
| D_801F4130 | `anim_banks` | AnimBank[] | frame banks of Blasto, by bank kind |
| D_801F4210 | `floor_normal` | vec3s32 | normal of the floor under the mover |
| D_801F4214 | `floor_normal_y` | s32 | normal of the last floor contact |
| D_801F4220 | `stick_remap_table` | u16[7] |  |
| D_801F4230 | `saved_level_index` | SaveSlot[50] | per level id: start in D_801F4A80 (s16), placement count (s16), start in D_801F5D88 (s16) |
| D_801F4310 | `nearby_objects` | ref:Actor[32] | static model actors near the mover, tested by rays |
| D_801F4390 | `push_out` | vec3s32 | correction from the last collision |
| D_801F43A0 | `face_trigger_arguments` | s32[5] | id, x, y, z, actor for a face trigger |
| D_801F43C8 | `vram_tree` | table | PS1: VRAM quad tree |
| D_801F44A0 | `camera_pos_factor_horizontal` | s32 | blend for x, z |
| D_801F44A4 | `camera_pos_factor_vertical` | s32 | blend for y |
| D_801F44B0 | `collision_slots` | CollisionSlot[16] | extra collision objects with flags; ? meaning of the flags |
| D_801F4660 | `camera_offset_factor` | s32 | blend for the offset |
| D_801F4688 | `player_collision_actors` | ref:Actor[] | actors tested by those with collision_kind bit 1 (player) |
| D_801F4788 | `view_matrix` | MATRIX | world to camera |
| D_801F4858 | `lock_targets` | ref:Actor[3] | heat seeker targets, newest first |
| D_801F486C | `face_below_normal_y` | s32 | normal of the face found by the floor ray, below 2BC = too steep |
| D_801F4878 | `flame_stream_pos` | VECTOR[32] | last flame position of each stream |
| D_801F4A80 | `saved_killed_placement_bits` | u32[] | one bit per placement that was killed |
| D_801F4DA0 | `emitters` | Emitter[32] | 0x2C bytes each; handle n = slot n-1 (D_801F4D74 + n) |
| D_801F5328 | `cutscene_cues_0` | CutsceneCue[] | others: D_801F5628, D_800D0D80, D_801F1A10, D_801F9840, D_801F44E0, D_800CD6C8, D_800CD6CC, D_800CD6D0 |
| D_801F5930 | `stream_file_table` | ptr:StreamFile[6] |  |
| D_801F5970 | `music_sequences` | ptr:MusicSequence[6] |  |
| D_801F5D88 | `saved_level_flag_bits` | u32[] | 512 level flags as bits for each visited level |
| D_801F6148 | `persistent_variables` | SavedVariable[220] |  |
| D_801F6F08 | `pad_button_remap` | table | button assignment chosen in the options |
| D_801F7260 | `player_unstick_history` | PositionHistory[7] | ? last good player positions, used when he is stuck |
| D_801F72F0 | `camera_rot_factor` | s32 | blend for camera_rot this frame |
| D_801F7300 | `level_header_sizes` | s32[64] | bytes of the BLF header by level id |
| D_801F7400 | `assets` | Asset[300] | names of all models with kind, load state and priority |
| D_801F8210 | `saved_map_revealed_bits` | u8[] | revealed map cells of visited levels |
| D_801F85D8 | `light_color_matrix` | MATRIX | three light colors |
| D_801F8600 | `camera_arm_factor` | s32 | blend for the arm this frame |
| D_801F8630 | `saved_map_index` | Rec4[50] | per level id: start in D_801F8210 (s16) and byte count (s16) |
| D_801F86B0 | `swept_bounds_min` | vec3s32 | box of the movement of this frame |
| D_801F86C0 | `swept_bounds_max` | vec3s32 | swept bounds max |
| D_801F8868 | `sound_banks` | ptr:SoundBank[16] | open banks by slot |
| D_801F8AD8 | `ripple_table` | s8[256] | cosine / 32 for water ripples |
| D_801F9A80 | `cutscene_actors` | ref:Actor[12] | slots of commands 511, 512 |
| D_801F9AB0 | `music_macros` | MusicMacro[4] |  |
| D_801FB4F8 | `camera_locked_view` | s32[4] | pitch, yaw, height, distance of camera mode 7 |
| D_801FBE88 | `portals` | Portal[50] | links between levels |
| D_801FC408 | `jetpack_tilt` | s32 | ? lean of player and camera while flying |
| D_801FC458 | `symbols` | Symbol[160] | names of models and scripts used by placements |

## Records

Records besides those of `src/game/state/` (offsets in hex). The same record may be described twice where two source files see different parts of it.

### AnimBank

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | s32 | `frames_offset` | position of the frames in the file; table D_801F4130, 16 bytes |
| 04 | s32 | `character_id` | character definition with the ranges |
| 08 | s32 | `loaded_index` | -1 none, bitwise not = loading |
| 0C | s32 | `locked` | 1 = must not be replaced |

### AnimRange

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | u32 | `range` | bits 0-7 id, 8-19 first frame, 20-31 last frame (1-based); table D_801F28E0; the same table holds body parts: 4 s16 {health, value1, value2, color} |

### AnimRange

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u32 | `packed` | bits 0-7 animation id, 8-19 first frame + 1, 20-31 last frame + 1 |

### AnimSet

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 44 | u32 | `range_first_and_sound_count` | bits 16-26 first AnimRange, bits 27-31 number of frame sounds |
| 48 | u32 | `hit_reaction_first` | bits 16-26 |
| 4C | u32 | `sound_first_and_counts` | bits 0-10 first frame sound, 11-16 range count, 17-20 hit reaction count |

### AnimSound

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `frame` | anim frame that plays the sound |
| 2 | s16 | `sound` | >= 100: footstep, 100/200 = foot, low bits = surface type |

### AnimSound

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `frame` |  |
| 2 | s16 | `sound` | >= 0x100: step sound variant * 256, else entry of the enemy bank |

### AnimatedModelData

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 10 | s32 | `frame_size` | bytes per anim frame |
| 18 | s32[20] | `polygon_counts` | count per polygon type (types see D_800BFDB4) |
| 90 | s32 | `polygons_offset` | from the start of the data |
| 94 | s32 | `vertices_offset` | from the start of the data |
| 98 | s32 | `frames_offset` | from the start of the data |
| 9C | s32 | `nodes_offset` | from the start of the data |

### AnimatedModelFile

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `magic` | 0xBADCAFE (BOF file) |
| 8 | s32 | `frame_count` | last frame is count - 1 |
| C | s32 | `version` | 0x103 |
| 10 | s32 | `frame_size` | bytes per animation frame |
| 14 | s32 | `file_size` | file size |
| 18 | s32[20] | `polygon_counts` | per primitive type |
| 68 | s32 | `texture_count` | texture count |
| 6C | s32 | `textures_offset` | textures offset |
| 90 | s32 | `polygons_offset` | polygons offset |
| 94 | s32 | `vertices_offset` | vertices offset |
| 98 | s32 | `frames_offset` | frames offset |
| 9C | s32 | `skeleton_offset` | skeleton offset |

### Asset

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | name8 | `name` | array D_801F7400, max 0x12C |
| 8 | u8 | `kind` | 0 animated model (BOF), 1 static model (BLO) |
| 9 | u8 | `load_state` | 0 none, 1 loading, 2 ready, 3 failed |
| A | u8 | `keep_loaded` | keep loaded |
| B | u8 | `priority` | default 0x80 |

### AttachedSound

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ref:AttachedSound | `next` | next |
| 18 | s32 | `bank` | four characters |
| 1C | s16 | `sound` | sound/voice number returned by commands 18, 21 (read as s32 there) |
| 24 | s32 | `frames_left` | ? set to 5 + weapon.loop_time by enemy shots |

### Billboard

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32[3] | `pos` | world position, or offset in the owner's space |
| C | s32 | `flags` | 1 end, 2 free the slot, 8 fading in/out phase 2, 0x10 fade phase 1, 0x80 far fade, 0x100 animation stopped, 0x200 uses corners instead of pos, 0x400 hidden, 0x800 waiting for the texture, 0x2000 last frame reached |
| 10 | s16 | `age` | frames in the current fade phase / tries to get the texture (u16 in the drawing code) |
| 12 | s16 | `angle` | 256 = full turn |
| 14 | s16 | `size` | size given by billboard_set_size (low half of the word) |
| 16 | s10 | `depth_bias` | bits 16-25: moved this much towards the camera (command 589) |
| 17 | u6 | `generation` | bits 26-31: 0..3, goes in handle bits 6-7 |
| 18 | s16 | `frame_width` | texels |
| 1A | s16 | `frame_height` | frame height |
| 1C | u8 | `type` | index in the billboard table |
| 1D | u8 | `texture_u` | texture u |
| 1E | u8 | `texture_v` | texture v |
| 1F | u8 | `row` | animation frame |
| 20 | u8 | `column` | column |
| 21 | u8 | `red` | 0x80 = neutral |
| 22 | u8 | `green` | green |
| 23 | u8 | `blue` | blue |
| 24 | ref:Actor | `owner` | not 0 = drawn in the owner's space with its matrix (0x80), hidden with it |
| 28 | SVECTOR[4] | `corners` | relative to the camera at the time of setting; the pad fields hold the values below |
| 2E | u16 | `texture_page` | PS1: |
| 36 | u16 | `clut` | PS1: |
| 3E | s16 | `width` | half width = table width factor * size |
| 46 | s16 | `height` | half height = table height factor * size |

### BillboardDef

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u8 | `columns` | animation frames per row |
| 1 | u8 | `rows` | rows |
| 2 | u8 | `width_factor` | width factor |
| 3 | u8 | `height_factor` | height factor |
| 4 | s16 | `fade_rate` | brightness lost per frame of age (/128); also 0x29A |
| 6 | s16 | `fade_frames` | fade frames |
| 8 | s16 | `frame_delay` | game frames per picture, 0 = every frame |
| A | s16 | `spin` | angle step (flag 0x40) or shift of screen x (flag 0x400) |
| C | ptr:char | `texture_name` | texture name |
| 10 | s32 | `flags` | 1 semi transparent, 2 stands on pos, 4 hangs from pos, 8 diamond, 0x10 ends after the animation/fade, 0x20 pulses, 0x40 spins, 0x100 fades at the end, 0x200 plays once, 0x400 turns with screen x, 0x800 starts fading, 0x1000 subtractive (shadow) |

### BlfCellRecord

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `file_offset` | 0x60 byte record per cell, follows the header in the file |
| 4 | s16[20] | `all_primitive_counts` | ? second count array per primitive type, markers included |
| 2C | s16[20] | `primitive_counts` | per primitive type |
| 54 | u16 | `texture_count` | texture count |

### BlfLinkPoint

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `x` | x |
| 4 | s32 | `y` | y |
| 8 | s32 | `z` | z |
| C | s32 | `link_id` | index into link_points of the level (100..149) |

### BloHeader

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | vec3s32 | `size` | size x y z |
| 1C | s32[20] | `polygon_counts` | number of polygons per type |
| 70 | s32 | `data_offset` | from file start |
| 74 | s32 | `polygons_offset` | from file start |
| 94 | name8 | `name` | object name |

### BofHeader

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 10 | s32 | `bytes_per_frame` | size of one animation frame |
| 90 | s32 | `polygons_offset` | from file start |
| 98 | s32 | `frames_offset` | from file start |
| 9C | s32 | `nodes_offset` | nodes of 28 bytes, first u16 = offset inside a frame |

### BootParams

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 18 | s32 | `music_volume` | fixed address 0x80010000, 0xC0 bytes, shared by the executables |
| 1C | s32 | `effects_volume` |  |
| 20 | s32 | `dialog_volume` |  |
| 24 | s32 | `verbosity` | 0..10 |
| 28 | s32 | `stereo` |  |
| 2C | s32 | `autosave` | saves without questions |
| 30 | u8[12] | `button_map` | 8 entries used |
| 60 | s32 | `save_is_loaded` |  |
| 64 | s32 | `chosen_location` | index in save_locations or -1 |
| 68 | s32[8] | `stick_limits` | per stick min x, max x, min y, max y |
| 88 | s32[4] | `stick_center` |  |
| AC | s16 | `front_end_option` | ? |
| AE | s16 | `bonus_game` | ?not 0 = no RETURN TO HUB handling |
| B0 | s16 | `babes_mode` | run BABES.EXE |
| B2 | s16 | `stick_configuration` | 0 or 1 |
| B4 | s16 | `exit_reason` | 2 game won, 3 won with nude Blasto |
| B6 | s16 | `hub_unlocked` | RETURN TO HUB in the pause menu |
| B8 | s32 | `cheat_flags` | 0x40, 0x80 max health, 0x2000 all weapons, 0x8000 inverted water tint ... |

### CardSlot

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s8 | `presence` | 1 card, -2 none, -3 new |
| 1 | s8 | `free_blocks` |  |
| 2 | s8 | `status` | 1 ok, -2 removed, -3 new, -4 not formatted, -5 error |
| 3 | u8 | `file_count` |  |

### CellInfo

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `file_offset` | file offset |
| 4 | s32 | `data_size` | 0x60 = empty cell; bytes to read = data_size + 12 * textures |
| 8 | u8 | `texture_count` | texture count |

### CellSlot

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ptr:void | `data` | loaded cell; primitives start at data + 0x60 |
| 4 | s32 | `data_word_0` | ? copied from data + 0 |
| 8 | s16 | `triangle_count` | type 1 (gouraud) |
| A | s16 | `textured_triangle_count` | type 3 |
| C | s16 | `water_triangle_count` | type 17 |
| E | s16 | `marker_count` | type 1 markers (invisible collision / trigger triangles) |
| 10 | s16 | `textured_marker_count` | type 3 |
| 12 | s16 | `water_marker_count` | type 17 |
| 14 | s32 | `texture_count` | texture count |
| 18 | s32 | `texture_file_position` | from data + 0x58 |
| 1C | s32 | `data_word_5C` | ? from data + 0x5C |
| 20 | s32 | `texture_directory_offset` | texture directory offset |
| 24 | s16 | `cell_x` | -1 = slot is empty |
| 28 | s16 | `cell_z` | cell z |
| 2C | ptr:TaggedSurface | `tagged_surfaces` | created from triangles with a tag kind |
| 30 | ptr:TaggedTriangle | `tagged_triangles` | tagged triangles |

### CellTexture

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `width` | width |
| 2 | s16 | `height` | height |
| 4 | s16 | `bits_per_pixel` | 4 or 8 |
| 6 | s16 | `texture_index` | level texture index |
| 8 | s32 | `offset` | image data offset |

### CharacterData

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | name8 | `name` | table D_800C1CB0, 0x64 each, filled by the CHARDEF script |
| 14 | s32 | `sound_id1` | ? used by the sound distance code |
| 24 | s32 | `sound_id2` | ? |
| 28 | s16[8] | `step_frames` | anim frames with a foot step |
| 38 | s16 | `width` | width |
| 3A | s16 | `height` | height |
| 3C | s16 | `depth` | depth |
| 40 | s16 | `drag_x` | drag x |
| 42 | s16 | `drag_y` | drag y |
| 44 | s16 | `drag_z` | drag z |
| 4C | s16 | `health` | health |
| 4E | s16 | `damage` | damage |
| 52 | s16 | `sight` | activation distance |
| 54 | s16 | `hearing` | hearing |
| 56 | s16 | `touch` | touch |
| 58 | u32 | `anim_info` | bits 27+ = anim count |
| 59 | u8 | `gravity` | gravity |
| 5C | s32 | `arc` | ? |
| 60 | s32 | `anim_table_start` | low 11 bits |

### CharacterDef

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | name8 | `name` | table D_800C1CB0, stride 0x64 |
| 08 | s32[8] | `weapons` | 2 entries {x, y, z, kind}: muzzle offset and shot kind |
| 28 | s16[8] | `attack_frames` | frames where a shot leaves; >=1000 = second weapon |
| 38 | s16[3] | `size` | collision box |
| 40 | s16[3] | `velocity_retain` | 512,4096,512 |
| 48 | s16 | `anim_speed` | 0x100 = 1 frame per frame |
| 4A | s16 | `blend_speed` | 0x55 |
| 4C | s16 | `health` | start health |
| 4E | s16 | `touch_damage` | damage by contact |
| 50 | s16 | `shot_damage` | damage of a shot |
| 52 | s16 | `active_range` | 7000; farther away the actor despawns |
| 54 | s16 | `view_range` | 15000 |
| 56 | s16 | `touch_range` | 3000 |
| 58 | u8 | `shot_spread` | random spread of enemy shots, 100 when 0 (effects.c 5583); command 445 |
| 59 | u8 | `gravity` | 12 |
| 5A | u16 | `anim_bits` | first animation index and count (5 bits) |
| 5C | s16 | `view_angle` | 455 = 40 degrees |
| 5E | u16 | `part_bits` | 11 bit index of the first body part |
| 60 | u16 | `sound_bits` | sound base, animation count, part count |

### CharacterDefinition

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ptr:char | `name` | inline 8-character model name; record is 64 hex bytes, table D_800C1CB0 |
| 8 | s32[4] | `muzzle` | x, y, z, weapon id |
| 18 | s32[4] | `second_muzzle` | x, y, z, weapon id |
| 28 | s16[8] | `attack_frames` | anim frame that fires, per attack; +1000 dec = second muzzle |
| 38 | s16 | `width` | copied to Actor 204 |
| 3A | s16 | `height` | copied to Actor 206 |
| 3C | s16 | `depth` | copied to Actor 208 |
| 40 | s16 | `drag_x` | copied to Actor 158 |
| 42 | s16 | `drag_y` | copied to Actor 15C |
| 44 | s16 | `drag_z` | copied to Actor 160 |
| 48 | s16 | `anim_speed` | 100 = one frame per tick |
| 4A | s16 | `blend_speed` | speed of blending in |
| 4C | s16 | `health` | copied to Actor 3E4 |
| 4E | s16 | `damage` | copied to Actor 3E6 |
| 50 | s16 | `value_50` | ? meaning unknown |
| 52 | s16 | `activation_range` | distance at which it wakes up |
| 54 | s16 | `sight_range` | for sense flag 1 |
| 56 | s16 | `near_range` | for sense flag 2 |
| 59 | u8 | `gravity` | copied to Actor 154 |
| 5B | u8 | `sound_count` | value >> 3 |
| 5C | s16 | `sight_half_angle` | view cone |
| 60 | u32 | `first_sound` | & 7FF = first entry of D_801F28E0 |

### CutsceneCue

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `position` | stream position (sectors), -101 ends the list |
| 4 | s32 | `argument` | bits 0-4 action, 5-13 value, 14-22 value, 23+ value |
| 8 | s32 | `kind` | usually 5; first argument of event 0x1002D |

### DeferredCall

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | func | `function` | 24 bytes, 32 slots at D_801F3CE8 |
| 4 | s32 | `argument_1` |  |
| 8 | s32 | `argument_2` |  |
| C | s32 | `repeat` | not 0 = run again next frame |
| 10 | s32 | `is_running` |  |
| 14 | s32 | `last_frame` |  |

### Emitter

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32[4] | `pos` | world position (16 bytes copied by emitter_set_pos) |
| 10 | s16 | `age` | frames; while waiting for the texture = number of tries (61 = give up) |
| 12 | s16 | `type` | index in the emitter table |
| 14 | ptr:Particle | `particles` | particles |
| 18 | u16 | `flags` | 4 toggles every frame, 0x20 size still to be scaled once, 0x800 waiting for the texture, 0x1000 made under water |
| 1A | s16 | `particle_count` | 1..32 |
| 1C | ptr:TextureSlot | `texture` | texture |
| 20 | u16 | `clut` | PS1: |
| 22 | u16 | `texture_page` | PS1: |
| 24 | s16 | `frame_width` | frame width |
| 26 | s16 | `frame_height` | frame height |
| 28 | s16 | `frames_left` | emitter ends at -1 (command 499) |
| 2A | s16 | `view_distance` | 12000; ends when farther from the camera on any axis |

### EmitterDef

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u8 | `duration` | life of the emitter in frames |
| 1 | u8 | `respawn_period` | a particle starts again after period/2 .. period frames; 0 = never |
| 2 | u8 | `vel_x_spread` | start velocity x = random -n..n |
| 3 | u8 | `vel_y_start` | start velocity y size, direction by flags |
| 4 | u8 | `max_vel_y` | gravity works while \|vel_y\| &lt; this |
| 5 | u8 | `width` | particle width, random 1..n |
| 6 | u8 | `height` | particle height, 0 = same as width |
| 7 | u8 | `offset_x_spread` | start offset x = random -n..n |
| 8 | u8 | `offset_y_spread` | start offset y |
| 9 | u8 | `red` | red |
| A | u8 | `green` | green |
| B | u8 | `blue` | blue |
| C | u8 | `shade_spread` | random brightness change |
| D | u8 | `start_delay` | random 0..n-1 frames before a particle starts |
| E | s8 | `gravity` | added to vel_y every frame (y down) |
| F | s8 | `drag` | vel_x goes to 0 by this per frame |
| 10 | u8 | `texture_rows` | frames in the texture vertically |
| 11 | u8 | `texture_columns` | texture columns |
| 12 | s16 | `fade_step` | colour subtracted per frame (flag 0x20) |
| 14 | s32 | `flags` | 1 additive, 2 triangle (3 corners), 4 spins, 8 random sideways walk, 0x20 fades and gets a new colour on respawn, 0x80 size follows distance, 0x100 only under water, 0x200 only above water, 0x400 up, 0x800 strongly up, else both ways |
| 18 | ptr:char | `texture_name` | texture name |

### Face

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | vec3s16 | `normal` | 1000 = 1.0 |
| 8 | vec3s16 | `vertex_a` | y at A |
| E | u16 | `flags` | low 4 bits surface type (4-6 special, 7 burning, A impassable, B wind, F deadly); 20 close camera, 100 degenerate, 200 conveyor, >>10 trigger kind |
| 10 | vec3s16 | `vertex_b` | y at 12 |
| 16 | u8 | `trigger_id` | script trigger bound to the face |
| 17 | u8 | `trigger_argument` | passed to the trigger |
| 18 | vec3s16 | `vertex_c` | y at 1A |

### FileHandle

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | char[64] | `name` | path |
| 40 | u8[24] | `cd_file` | PS1: CdlFILE |
| 5C | s32 | `archive_offset` | offset inside the LFS archive |

### FileRequest

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `id` | load tag, 1..255 |
| 4 | s32 | `step` | 2 seek, 4 seek again, 5 first sector, 6 middle, 7 last |
| 8 | ptr:File | `file` |  |
| C | s32 | `offset` |  |
| 10 | s32 | `size` |  |
| 14 | func | `on_loaded` |  |
| 18 | func | `on_begin` | not 0 result = keep, 0 = start reading |
| 1C | func | `on_cancel` |  |
| 20 | s32 | `priority` | negative values are pointers to a priority function |
| 24 | s32 | `user_data` |  |
| 28 | s32 | `state` | 0 waiting, 1 running, 2 done |
| 2C | ptr | `buffer` |  |
| 30 | ptr | `write_position` |  |
| 34 | ref:FileRequest | `next` |  |
| 3C | s32 | `direct` | reads whole sectors straight into the buffer |
| 40 | s32 | `data_offset` | start of the data in the buffer for direct reads |
| 44 | s32 | `close_when_done` |  |

### Font

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 5 | s8 | `palette_slot` | -1 = managed texture |
| 6 | u16 | `texture_page` |  |
| 8 | u16 | `palette` |  |
| A | s16 | `origin_u` |  |
| C | u8 | `origin_v` |  |
| E | s16 | `fixed_advance` |  |
| 10 | s16 | `line_height` | multiplied by scale; first glyph data |
| 12 | s16 | `space_width` |  |
| 14 | s16 | `letter_spacing` |  |
| 16 | s16 | `first_character` |  |
| 18 | s16 | `character_count` |  |
| 1A | u16 | `default_red` | then green 0x1C, blue 0x1E |
| 20 | u8[4] | `glyphs` | u, v, width, height per character |

### GridHeader

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `width` | cells along x |
| 4 | s32 | `layers` | cells along y |
| 8 | s32 | `depth` | cells along z |
| C | s32 | `origin_x` | origin x |
| 10 | s32 | `origin_y` | origin y |
| 14 | s32 | `origin_z` | origin z |
| 18 | s32 | `cell_size_x` | cell size x |
| 1C | s32 | `cell_size_y` | cell size y |
| 20 | s32 | `cell_size_z` | cell size z |
| 2C | s32 | `tag_names_offset` | file offset of 64 name8 (0x200 bytes) |
| 30 | s32 | `objects_offset` | file offset of LevelObject records |
| 34 | s32 | `object_count` | object count |
| 38 | s32 | `marker_points_offset` | ? points |
| 3C | s32 | `marker_point_count` | ? |
| 40 | s32 | `texture_count` | texture count |
| 44 | s32 | `link_points_offset` | file offset of BlfLinkPoint records |
| 48 | s32 | `link_point_count` | link point count |
| 50 | s32 | `texture_names_offset` | texture names offset |

### GroundForce

| Offset | Type | Name | Meaning |
|---|---|---|---|
| C | s32 | `value` | value of the level variables CONDIRX/CONDIRY/CONDIRZ with the polygon's id (conveyor, water current) |

### LevelCell

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ptr:u8 | `data` | loaded BLF file of one grid cell; the record is returned by 8006CA64(x, y, level) |
| 24 | s16 | `grid_x` | cell coordinates |
| 28 | s16 | `grid_z` | grid z |
| 2C | ptr:TaggedObject | `tagged_objects` | tagged objects whose polygons are in this cell |
| 30 | ptr:TaggedPolygon | `tagged_polygons` | tagged polygons |

### LevelGrid

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | vec3s32 | `cell_count` | cells in x, y, z |
| C | vec3s32 | `origin` | minimum corner |
| 18 | vec3s32 | `cell_size` | size of one cell |

### LevelItem

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ref:LevelItem | `next` |  |
| 14 | s32 | `respawn_state` | 0x7FFFFFFF = killed or collected for good (saved as one bit) |
| 18 | ref:Actor | `actor` | spawned actor |

### LevelLink

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | char[12] | `level_a` | array D_801FBE88 from levels.lk |
| C | char[12] | `level_b` | level b |
| 18 | s16 | `kind` | 1 = only from a, 2 = only from b |
| 1A | s16 | `radius` | radius |

### LevelObject

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | vec3s32 | `extent` | extent |
| 18 | s32 | `file_size` | file size |
| 80 | vec3s32 | `pos` | pos |
| 94 | name8 | `model_name` | model name |
| 9C | s32 | `file_offset` | file offset |
| A0 | name8 | `script_name` | script name |
| A8 | s32 | `radius` | from the extent, set at load; copied to actor 20A |

### LevelSound

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | char[12] | `name` | record 0x50 bytes, table D_800C15AC |
| C | id4[8] | `banks` | 0 main, 1 blasto, 2 enemies, 3 grunts, 4 ambient |
| 2C | s32 | `bank_count` |  |
| 30 | char[12] | `sequence_file` | .MMD |
| 3C | char[12] | `music_bank_file` | .VH and .VHB |
| 48 | s16 | `music_entry` | entry in the music bank |
| 4A | s16 | `reverb_type` |  |
| 4C | s16 | `reverb_depth` |  |
| 4E | s16 | `default_surface` | step sound surface when the actor has none (values 2, 4, 9, 12, 13; meaning of the numbers not verified) |

### LevelTriangle

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | vec3s16 | `normal` | shifted right by 3 at load |
| 6 | u16 | `plane_distance_and_axes` | low 2 bits: 1 = usable as floor, 2 = usable as wall; rest = plane distance |
| 8 | vec3s16 | `vertex0` | relative to a block origin aligned to 0x4000 |
| E | u16 | `flags` | low nibble surface type (5 only stops vertically, 7 and 0xF hazards, 0xE not solid); 0x10 camera passes; 0x40 marker attached to a tag; 0x100 not solid; bits 10+ tag kind |
| 10 | vec3s16 | `vertex1` | vertex1 |
| 16 | u8 | `tag_id` | tag id |
| 17 | u8 | `tag_value` | tag value |
| 18 | vec3s16 | `vertex2` | vertex2 |
| 1E | u16 | `depth_layer_and_skip` | low nibble depth layer; bits 4-7 triangles to skip on a miss |
| 20 | u8[12] | `colors` | three rgb + code words; stride 0x2C for type 1, 0x38 for types 3 and 17 |
| 2C | u16 | `uv0` | textured types only |
| 2E | u16 | `clut` | clut |
| 30 | u16 | `uv1` | uv1 |
| 32 | u16 | `texture_page` | texture page |
| 34 | u16 | `uv2` | uv2 |
| 36 | u16 | `texture_index` | texture index |

### LfsEntry

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | char[16] | `name` | name |
| 10 | s32 | `offset` | negative = index of a sub directory |
| 14 | s32 | `size` | size |

### LoopSound

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | ptr:LoopSound | `next` | list of the owner |
| 04 | ptr:LoopSound | `previous` | list of the owner |
| 08 | ptr:LoopSound | `next_global` | list D_800CCC90 |
| 0C | ptr:LoopSound | `previous_global` | list D_800CCC90 |
| 10 | s32 | `flags` | bit 0 muted |
| 18 | id4 | `bank` | sound bank id |
| 1C | s16 | `voice` | playing voice, -1 none |
| 1E | s16 | `tone` | tone inside the bank |
| 20 | s32 | `loop_id` | id chosen by the script; 0x29A uses doppler |
| 24 | s32 | `frames_left` | -1 = endless |
| 28 | s32 | `volume_offset` | command 41 |
| 2C | s32 | `pitch_offset` | command 42 |

### MapEntry

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 4 | s32 | `level_id` | 0x28 bytes each |
| 8 | fx | `scale_x` | scale x |
| C | s32 | `origin_x` | origin x |
| 10 | fx | `scale_z` | scale z |
| 14 | s32 | `origin_z` | origin z |
| 18 | s32 | `rotation` | quarter turns; bit 0 swaps the axes |

### MenuItem

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | str | `name` | 0 ends the page |
| 4 | s32 | `action` | 1 resume, 2 sound page, 3 to hub, 4 quit page, 5 store sound settings, 6 continue, 7 leave to level *value, 8 quit, 9/12 back, 11 calibrate, 14 options page |
| 8 | s32 | `type` | 1 on/off, 2 number min..max, 3 name list |
| C | ptr:s32 | `value` |  |
| 10 | s32 | `min` |  |
| 14 | s32 | `max` |  |
| 18 | ptr:str | `value_names` |  |

### MeshData

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `size_x` | (draw.c) bounding size |
| 18 | s32 | `data_size` | size of the file; minus 0x7C = bytes kept |
| 1C | s32[20] | `polygon_counts` | number of polygons per kind; [1] at 0x20 coloured triangles, [3] at 0x28 textured, [17] at 0x60 |
| 6C | s32 | `texture_count` | texture count |
| 70 | s32 | `tag_names_offset` | from the start of the data |
| 74 | s32 | `polygons_offset` | polygons offset |
| 78 | s32 | `texture_refs_offset` | 0x0C-byte records, s16 at 6 = texture number |
| 7C | s32 | `image_size` | ? bytes at the end that are not kept |
| 90 | u8 | `uses_level_textures` | 1 = textures come from the level part of the same name |
| 91 | u8 | `first_path_point` | index in Level.path_points |
| 92 | u8 | `path_point_count` | path point count |
| B0 | s32 | `unknown_b0` | returned by unused command 71 |

### MusicLayerSet

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u8 | `count` | record 0x34 bytes, table D_800CE108 |
| 1 | u8 | `variable` | 0 = danger level, else music variable n-1 |
| 2 | u8[16] | `channels` | channel number + 1 |
| 12 | u8[16] | `low_limits` | layer is audible when low &lt;= value &lt;= high |
| 22 | u8[16] | `high_limits` |  |

### MusicMacro

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `length` | record 0x14 bytes, table D_801F9AB0 |
| 4 | u8[16] | `commands` |  |

### MusicSequence

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | id4 | `id` |  |
| 4 | s16 | `is_multi` | 0 = one sequence |
| 6 | s16 | `count` |  |
| 8 | id4 | `bank_id` |  |
| C | s16 | `handle` |  |
| 10 | u8[] | `data` |  |

### PadMap

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | s32 | `mask` | button mask; table D_800BFC50 |
| 04 | s32 | `event_code` | event raised for the button |

### Particle

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u16 | `angle` | 256 = full turn |
| 8 | s16 | `angle_step` | random -32..31 |
| A | s16 | `unknown_a` | 0 |
| C | s16 | `unknown_c` | random, not used |
| 10 | s16 | `offset_x` | screen-space offset from the emitter (scaled by distance) |
| 12 | s16 | `offset_y` | offset y |
| 14 | s16 | `texture_u` | random frame |
| 16 | s16 | `texture_v` | texture v |
| 18 | s16 | `red` | red |
| 1A | s16 | `green` | green |
| 1C | s16 | `blue` | blue |
| 1E | s16 | `respawn_period` | respawn period |
| 20 | s16 | `next_respawn` | emitter age at which it starts again, 0 = never |
| 22 | s16 | `vel_x` | vel x |
| 24 | s16 | `vel_y` | vel y |
| 26 | u16 | `width` | width |
| 28 | u16 | `height` | height |
| 2A | s16 | `start_delay` | start delay |

### Placement

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ptr:Placement | `prev` | prev |
| 4 | ptr:Placement | `next` | next |
| 8 | u8 | `model_symbol` | index into D_801FC458 |
| 9 | u8 | `script_symbol` | index into D_801FC458 |
| A | u8 | `kind` | 1 countable enemy, 2 babe or cage, 3 pickup (PU*), 4 other |
| B | u8[5] | `param_mask` | bit n set = parameter n stored |
| 10 | ptr:s32[] | `params` | packed values of the parameters in the mask |
| 14 | s32 | `respawn_tick` | 0x7FFFFFFF = killed, never again |
| 18 | ref:Actor | `actor` | spawned actor |
| 1C | u16 | `activation_distance` | activation distance |
| 1E | u8 | `is_level_object` | model is a LevelObject |
| 1F | u8 | `active_count` | ? number of live actors |

### Placement

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0A | s16 | `kind` | 1 enemy, 2 babe, others items |
| 14 | s32 | `respawn_time` | 0x7FFFFFFF = gone for good |
| 18 | ref:Actor | `live_actor` | actor spawned from it |
| 1F | u8 | `live_count` | actors alive from this placement |

### Placement

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 14 | s32 | `respawn_time` | game_time at which it may spawn again, 7FFFFFFF = never |
| 1E | u8 | `wide_activation` | ? larger activation range |
| 1F | u8 | `property_key` | ? property 1F read through 80057D9C = activation distance |

### PlacementList

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `count` | count |
| 4 | ptr:Placement | `last` | walk through prev |
| 8 | s32 | `unknown_8` | ? |
| C | vec4s32[256] | `waypoints` | x, y, z, value; world minus level offset |
| 100C | u8[256] | `unknown_100C` | ? |
| 110C | s16[52] | `level_variables` | get/set commands in effects.c |
| 1174 | vec4s32[3] | `start_positions` | chosen by D_800CCE88 |
| 11A4 | s32[3] | `start_yaws` | start yaws |

### Polygon

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 3 | u8 | `code_and_size` | bit 7 = semi transparent, replaced by PS1 packet size |
| 8 | SVECTOR[3] | `vertices` | 4 x s16 each at 0x08, 0x10, 0x18; the 4th s16 of each is used for other data |
| E | u16 | `flags` | bits 0-3 surface kind (5 water, 0xB current, 0xE none), 0x100 not solid, 0x200 has a force (CONDIR), bits 10-15 tag number |
| 16 | u16 | `tag_id` | low byte tagged object id, high byte part number |
| 20 | u8[4] | `color_0` | rgb + PS1 code |
| 24 | u8[4] | `color_1` | color 1 |
| 28 | u8[4] | `color_2` | color 2 |
| 2C | u8 | `u0` | kind 3 only: 2C/2D, 30/31, 34/35 = uv of the corners |
| 2E | u16 | `clut` | PS1: |
| 32 | u16 | `texture_page` | PS1: |
| 36 | u16 | `texture` | texture number of the mesh/level |

### Pool

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | s32 | `count` | number of elements |
| 04 | s32 | `element_size` | bytes per element |
| 08 | ptr:u8 | `memory` | element memory |
| 0C | ptr:u8 | `free_list` | first free element |

### Portal

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | char[12] | `level_name_a` | table D_801FBE88[50] |
| 0C | char[12] | `level_name_b` | neighbour level |
| 18 | s16 | `kind` | ? portal kind |
| 1A | s16 | `radius` | neighbour loads inside this distance, unloads beyond radius+0x400 |

### Projectile

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 3E6 | s16 | `damage` | subtracted from the health of the target before the voice line is chosen |

### SafePosition

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | vec3s32 | `pos` | where the player stood safely |
| C | s32 | `valid` | 1 = entry usable |

### SaveFileHeader

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `size` | at file offset 0x200, 0x2C bytes; repeats the settings for the front end |
| 4 | s32 | `save_count` | always 1 |
| 8 | s32 | `version` | 9 |
| C | u8 | `last_location` |  |
| D | u8 | `location` |  |
| E | u8 | `boot_ac` |  |
| F | u8[12] | `button_map` |  |
| 1C | s16 | `music_volume` |  |
| 1E | s16 | `effects_volume` |  |
| 20 | s16 | `dialog_volume` |  |
| 22 | s16 | `verbosity` |  |
| 24 | u8 | `stick_configuration` |  |
| 25 | u8 | `autosave` |  |
| 26 | u8 | `boot_b4` |  |
| 27 | u8 | `stereo` |  |
| 28 | u32 | `magic` | 0xBABEFACE |

### SaveGame

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u32 | `magic` | 0x9276FEED |
| 4 | u32 | `version` | 8 |
| 8 | u32 | `header_size` | 0xD2C |
| C | s32 | `highest_level` | highest level id reached |
| 10 | s32 | `level` | level id at the save point |
| 14 | u8[64] | `babe_states` |  |
| 54 | SavedTags[32] | `level_tags` | per level u16 first word of item bits, u16 item count (0 = never visited), u16 first word of tag bits |
| 114 | s32[192] | `item_bits` | killed or collected level items |
| 414 | u32[240] | `tag_bits` |  |
| 7D4 | u8[968] | `explored_map` |  |
| B9C | SavedMap[32] | `level_maps` | per level u16 offset, u16 size in bytes |
| C1C | s32 | `item_words_used` |  |
| C20 | s32 | `tag_words_used` |  |
| C24 | s32 | `map_bytes_used` |  |
| C28 | vec3s32 | `player_position` | world position (level offset added) |
| C38 | vec3s16 | `player_rotation` |  |
| C40 | s32 | `variable_count` | number of records at 0xD2C |
| C48 | s32 | `health` |  |
| C4C | s32 | `health_upgraded` |  |
| C50 | u32 | `flags` | 1 in vehicle, 2 has jetpack, 4 nude Blasto, 8 BOOT 0xB0 (BABES.EXE mode), 0x10 weapon flag (D_800CD51A), 0x20 mirrored controls |
| C54 | s32 | `laser_level` | 0..2 |
| C58 | s32 | `special_weapon` |  |
| C5C | s32 | `special_ammo` |  |
| C60 | s32 | `lives` |  |
| C64 | s32 | `continues` |  |
| C68 | s32 | `health_display_always` |  |
| C6C | u8[192] | `boot_parameters` |  |
| D2C | SavedVariable[] | `variables` |  |

### SaveSlotHeader

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u32 | `magic` | 0xDEADBEEF |
| 4 | char[16] | `location_name` |  |
| 14 | s32 | `size` | data size + 0x24 |
| 18 | s32 | `checksum` | sum of (byte + index) |
| 1C | u8 | `is_valid` |  |
| 1E | u16 | `location` | index in save_locations |
| 20 | u8 | `babes_mode` | low byte of BOOT 0xB0 |
| 24 | u8[] | `data` |  |

### SavedVariable

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | char[8] | `name` | record 0x10 bytes; same as the persistent variable table D_801F6148 (220 records) |
| 8 | s16 | `number` |  |
| A | s16 | `level` | levels 8,9 count as 7 and 14,21,23,24 as 17 |
| C | s32 | `value` |  |

### ScreenSprite

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `x` | screen 512 * 240 |
| 2 | s16 | `y` | y |
| 4 | s16 | `width` | width |
| 6 | s16 | `height` | height |
| 8 | u8 | `red` | red |
| 9 | u8 | `green` | green |
| A | u8 | `blue` | blue |
| C | u16 | `depth` | draw order 0..0x7FF, 0 = front |
| E | s16 | `angle` | 0x1000 = full turn, flag 0x40 |
| 10 | s16 | `pivot_x` | pivot x |
| 12 | s16 | `pivot_y` | pivot y |
| 14 | s32 | `flags` | 1, 2, 4, 8 blend modes (quarter add, half, add, subtract), 0x10 hidden, 0x40 rotated |
| 18 | s16 | `rows` | frames in the texture |
| 1A | s16 | `columns` | columns |
| 1C | s16 | `frame` | frame |
| 20 | u8 | `u0` | part of the texture when rows*columns == 0 |
| 21 | u8 | `v0` | v0 |
| 22 | u8 | `u1` | 0 = whole width |
| 23 | u8 | `v1` | v1 |
| 24 | char[16] | `name` | texture, shorter than 12 |
| 34 | ref:ScreenSprite | `next` | list D_800CD2FC |

### Script

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 8 | ref:Script | `next_sibling` | walked by script_tree_change_pause |
| 14 | ref:Script | `child` |  |
| 32 | s16 | `pause_count` | 0 = runs |
| 40 | s32 | `result` |  |

### ScriptInstance

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 10 | ptr:ScriptInstance | `parent` | script that started this one |
| 1C | ptr:s32 | `value_stack` | value stack |
| 30 | s16 | `poll_counter` | waiting commands test every few frames |
| 40 | s32 | `result` | result |
| 48 | s32 | `flags` | bit 1 = signalled by a child script, bit 0 = ? removed or paused |
| 64 | s32 | `event_number` | ? |

### SkeletonNode

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u16 | `frame_offset` | offset of this node inside a frame |
| 2 | u16 | `vertices_offset` | vertices offset |
| 4 | u16 | `child` | child |
| 6 | u8 | `last_sibling` | 0xFF = last |
| 7 | u8 | `flags` | 1 = fixed offset stored in the node |
| 8 | s32 | `bone` | bone number |
| C | vec3s16 | `fixed_offset` | used when flags & 1 |

### SkeletonNode

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u16 | `frame_offset` | position of the bone's angles in a frame |
| 2 | u16 | `vertex_offset` | vertices of the bone |
| 4 | u16 | `child` | index of the first child |
| 6 | u8 | `end` | FF = last node on this level |
| 7 | u8 | `flags` | ? meaning unknown |
| 8 | s32 | `bone` | bone number |

### SoundBank

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | id4 | `id` |  |
| 4 | ptr:SoundEntry | `entries` | file offset until opened |
| 8 | s32 | `slot` | VAB slot 0..15, -1 = choose 8..15 |
| C | u8 | `count` | bit 31 of the word at 0x0C = already linked |

### SoundEntry

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u16 | `flags` | bits 0-4 type: 0 one-shot, 1 tracked voice (loop), 2 sequence, 7/8 reference by bank id (7 also copies volume), 9/10 reference by slot, 11 random group; bits 5-10 entry, 11-14 slot of a reference |
| 2 | u8 | `bank_slot` |  |
| 3 | u8 | `default_note` | for sequences the library handle |
| 4 | s8 | `sequence_index` | -1 = single sequence |
| 5 | u8 | `program` | sequence: repeat count, group: number of entries |
| 6 | u8 | `tone` | first tone |
| 7 | u8 | `note` | current note |
| 8 | u8 | `fine_note` | 0..127 |
| 9 | u8 | `volume` | current 0..127 |
| A | s16 | `pan` | degrees 0..359, 0 front, 90 right |
| C | u8 | `default_volume` |  |
| E | u16 | `default_pan` |  |
| 10 | s8 | `voice_count` | -1 = not playing |
| 11 | u8 | `started_note` | needed for key off |
| 12 | u8 | `category` | 0 effects, 1 music, 2 dialog |
| 14 | s32 | `voice_mask` | 24 voices; sequence: id of the sequence; reference: bank id or slot |

### SoundFade

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `type` | 0 pitch, 2 sequence pan, 3 voice pan, 4 voice volume, 9 delayed stop, 10 music volume, 11 CD volume |
| 2 | s16 | `entry` | -1 = free |
| 4 | ref:SoundBank | `bank` |  |
| 8 | s16 | `step_period` | frames per step when mode is 1 |
| A | s16 | `step` |  |
| C | s16 | `countdown` |  |
| E | s16 | `is_slow` | 1 = a step only every step_period frames |
| 10 | s16 | `target` | pitch: note &lt;&lt; 8 + fine |
| 12 | s16 | `pan_progress` | counts to 0 |
| 14 | s16 | `stop_at_end` |  |
| 18 | ref:SoundFade | `next` |  |

### StaticModelFile

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s32 | `width` | BLO file |
| 4 | s32 | `height` | height |
| 8 | s32 | `depth` | depth |
| 1C | s32[20] | `polygon_counts` | polygon counts |
| 6C | s32 | `texture_count` | texture count |
| 70 | s32 | `tag_names_offset` | tag names offset |
| 74 | s32 | `triangles_offset` | LevelTriangle records |
| 78 | s32 | `textures_offset` | textures offset |
| 90 | u8 | `uses_level_textures` | uses level textures |

### StreamFile

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | id4 | `id` | 0x6D646C67 (mdlg) dialog, 0x63616E64 (cand) cutscenes |
| 4 | char[128] | `path` |  |
| 84 | s32 | `sector` | first sector; words at 0x88 + block*4 add the start of each further block of 15 clips |

### Symbol

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | name8 | `name` | array D_801FC458, 9 bytes each, 0xA0 entries |
| 8 | u8 | `use_count` | use count |

### TaggedPolygon

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | ref:TaggedPolygon | `next` | list of the object |
| 4 | ref:TaggedPolygon | `prev` | prev |
| 8 | ref:TaggedPolygon | `next_in_cell` | next in cell |
| C | ref:TaggedPolygon | `prev_in_cell` | prev in cell |
| 10 | ref:TaggedObject | `object` | object |
| 14 | ptr:LevelCell | `cell` | cell |
| 18 | SVECTOR[3] | `rest_vertices` | original corners (0x18, 0x20, 0x28) |
| 30 | s32 | `offset_x` | world offset to add to the corners (0 for actor models) |
| 34 | s32 | `offset_y` | offset y |
| 38 | s32 | `offset_z` | offset z |
| 40 | u8[6] | `texture_offsets` | u,v of the 3 corners inside the texture |
| 46 | u8 | `part` | part number scripts use (0..255) |
| 47 | u8 | `kind` | polygon kind: 1 gouraud triangle, 3 textured gouraud triangle, 0x14 none |
| 48 | ptr:Polygon | `polygon` | polygon |

### Texture

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 00 | ptr:Texture | `next` | list D_800CCC70 |
| 04 | ptr:Texture | `previous` | list D_800CCC70 |
| 08 | name8 | `name` | TIM name |
| 18 | s32 | `use_count` | released at 0 |
| 1C | u32 | `info_position` | w:8 h:8 x:10 (VRAM) |
| 20 | u32 | `info_format` | y:10 mode:4 color:8 u:8 |
| 24 | u32 | `info_palette` | v:8 clut:12 level:4 bit:8 |
| 28 | s32 | `state` | 0 ready, 1 loading, 2 loaded and waiting for upload |
| 2C | s32 | `data_offset` | offset of the TIM in the buffer |
| 30 | ptr:u8 | `buffer` | file buffer |

### TextureName

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | char[8] | `name` | name |
| 8 | ref:TextureName | `next` | next |

### TextureSlot

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | u8 | `width` | in VRAM words*2; doubled for 4-bit textures |
| 1 | u8 | `height` | height |
| 2 | u16 | `vram_x` | PS1: |
| 4 | u32 | `vram_y_and_mode` | PS1: bits 0-9 y, 0x3C00 mode (0x1000 = 4 bit) |
| 8 | u32 | `clut_word` | PS1: bits 8-19 palette number |
| F | u8 | `state` | bit 0 = in VRAM |
| 18 | s16 | `use_count` | use count |

### TextureSlot

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 2 | u16 | `vram_x` | PS1 |
| 4 | u16 | `vram_y` | PS1 |
| C | u16 | `clut_pos` | PS1 |
| F | u8 | `flags` | 1 allocated, 2 uploaded |
| 10 | u8 | `u` | u |
| 11 | u8 | `v` | v |
| 12 | u8 | `width` | width |
| 13 | u8 | `height` | height |
| 14 | u16 | `texture_page` | PS1 |
| 16 | u16 | `clut` | PS1 |
| 18 | s16 | `draw_use_count` | draw use count |
| 1A | s16 | `use_count` | number of levels that use it |
| 20 | name8 | `name` | name |

### WeaponDef

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 0 | s16 | `max_charge` | frames of holding the button for a full charge |
| 2 | s16 | `speed` | speed of the shot |
| 4 | u8 | `ammo` | shots in a pickup |
| 5 | u8 | `charge_step` | charge level = charge / this (0 = no charge) |
| 6 | u8 | `reload` | frames before the next shot |
| 7 | u8 | `muzzle_offset_y` | start offset in joint space |
| 8 | id4 | `launch_sound_bank` | launch sound bank |
| C | u16 | `launch_sound` | low byte sound number, 0x100 silent, 0x200 use the character's own sound |
| E | s16 | `impact_sound` | 0x100 = none |
| 10 | s16 | `pickup_sound` | pickup sound |
| 12 | s16 | `unknown_12` | 0x100 |
| 14 | s16 | `damage` | damage |
| 18 | ptr:char | `model_name` | 0 = drawn by code |
| 1C | ptr:char | `script_name` | script [name, OBJ] started on the shot |
| 20 | s32 | `flags` | 1 aim at the target up/down, 2 fire is kept during reload, 4 fires by itself while held, 0x10 charge sound, 0x20 shot of an enemy, 0x40 finds a target on its level, 0x80 joint's z axis is forward, 0x100 turn the model along the flight, 0x200 looping sound on the shooter, 0x400 does not work under water |
| 24 | s32 | `texture_set` | index in the table of 3 textures, -1 = none |

### WeaponDefinition

| Offset | Type | Name | Meaning |
|---|---|---|---|
| 2 | s16 | `shot_speed` | ? speed or range |
| 4 | u8 | `default_ammo` | ammo given by refill |
| 6 | u8 | `fire_delay` | frames between shots |
| 8 | u32 | `sound_bank` | id4 |
| 10 | s16 | `pickup_sound` | sound in sound_bank |
| 14 | s32 | `damage` | health taken by one shot |
| 20 | u32 | `flags` | 20 = enemy shot, aims at the player |
| 24 | s16 | `texture_set` | for load_effect_textures |

### Placement parameters

Numbers of the parameters of a placement record (`placement_get_param`) and the actor field they go to.

| Number | Name | Meaning |
|---|---|---|
| 0 | `pos_x` | pos.x |
| 1 | `pos_y` | pos y |
| 2 | `pos_z` | pos z |
| 3 | `yaw` | yaw |
| 4 | `param1` | actor 388 |
| 5 | `param2` | actor 38C |
| 6 | `param3` | actor 390; babe number for BABE |
| 7 | `waypoint_ids_low` | actor A8 |
| 8 | `waypoint_ids_high` | actor AC |
| 9 | `waypoint_actions_low` | actor B0 |
| 10 | `waypoint_actions_high` | actor B4 |
| 11 | `required_flag` | actor 3EE; spawned only when this level flag is set |
| 12 | `extra_param` | ? actor 3E8 |
| 14 | `script_memory` | ? E and F: values kept for the script |
| 16 | `user_value1` | actor 39C; babe number for CAGE |
| 17 | `user_value2` | actor 3A0 |
| 18 | `user_value3` | actor 3A4 |
| 19 | `user_value4` | actor 3A8 |
| 20 | `flag_a` | ? actor 3EA |
| 21 | `flag_on_death` | actor 3EC |
| 22 | `load_priority` | load priority |
| 23 | `runtime_values` | 17..1E are only written at run time |
| 31 | `activation_distance` | overrides the sight of the character |
