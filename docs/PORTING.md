# Porting the kernel

Who ports what from `BLASTO.EXE` and `FRONTEND.EXE`, and how the parts meet. Read AGENTS.md, ARCHITECTURE.md, NAMES.md (names of all functions, globals, records), SCRIPTING.md, FORMATS.md, ENGINE.md and ORACLE.md as needed.

## Parts

| Part | Original | Simulation | Presentation |
|---|---|---|---|
| level | levgrid.c, geometry.c, drawblf.c (cells, grid), maps.c (state), main.c (level flow, atmosphere, portals) | `src/game/level/` | |
| actors | texture.c/draw.c/objects.c (actor lifecycle), anim.c, actor_remap.c, render3d.c and actordraw.c (skeleton, bone matrices, attachments), shadows | `src/game/actors/` | |
| player | actor.c, pad.c, the camera | `src/game/player/`, `src/game/camera/` | |
| weapons | effects.c (weapons, shots, damage, explosions, the boss and object effects that act on actors) | `src/game/weapons/` | `src/view/weapons/` |
| effects | effects.c (emitters, billboards, screen sprites, ribbons, rings, trails), effects2.c, effectcmd.c, effectsel.c, effprim.c, objdraw.c, gtedraw.s | `src/game/effects/` | `src/view/effects/` |
| sound | soundsys.c, sound.c, soundcmd.c, audio.c, music.c, cdstream.c | `src/game/sound/` | `src/view/sound/` |
| render | drawblf.c (drawing), gtedraw.s, actordraw.c, draw.c, bground.c, texture.c (texture animation) | | `src/view/` (scene, level, actors, sky, textures) |
| screens | text.c, menu.c, cardai.c, memcard.c, maps.c (screen), all of src/frontend | `src/game/hud/` (state that ticks) | `src/app/screens/`, `src/view/hud/` |

A function that belongs to nobody clearly goes to the part that calls it most; say so in NAMES.md.

## Rules

- `src/game` never draws or plays: drawing functions of the original mix state updates with primitives. The state part goes into a `World` phase in the original's order; the picture is made by the view from the state in `Phase::Picture` (where the original has drawn the frame: after scripts, animation and effects, before the actors move), interpolated between two ticks where it moves. Random numbers that only matter for the picture (flicker) come from the view's own generator unless the order of the World's generator would change; if the original draws from `rand()` in a drawing function, the simulation still takes the number (keep the count and order) and stores what the picture needs.
- Script commands: implement and bind every command of `commands.def` whose handler is in your files. `blasto-scripts --stubs` or its test shows what is left.
- Verify with the oracle: call the original function on snapshots and compare results over many random inputs for everything numeric; compare whole levels by traces (`.tmp/reference/<level>`, same input file). Tests that need the disc skip without it.
- Another part you need is not there yet: write against its header or put a small `TODO(port)` seam and go on; come back when it lands. Fix small faults you find in other parts directly with a separate commit.
- Fixed point mathematics (sines, angles, roots, rotation matrices, the library's rounding) is in `src/game/math/fixed.h`, equal to the original bit for bit. Do not write it again.
- Before each commit the whole tree must build and `ctest` pass (except tests that others are in the middle of breaking). Commit small and often.
- Record state and gaps of your part in docs/STATUS.md under its own heading.

## Split of the effects files

`weapons` and `effects` share effects.c, effects2.c, effectsel.c, effectcmd.c and effprim.c. What changes the state of the game is with weapons, also the few functions that merely live in the file (velocities, vectors, level values); what makes a picture is with effects. The polygons of a level or a model that scripts change (tagged objects, `src/game/level/parts.h`) and the ride on platforms are with level. The picture of a shot, of the gun's glow and of the lock-on markers is with weapons and uses the billboards of effects.

| Address | Name | Part |
|---|---|---|
| 80082BD4 | `actor_set_velocity_to_point` | weapons |
| 80082EC0 | `cmd_move_to_path_point` | weapons |
| 80082F64 | `cmd_move_to_position` | weapons |
| 80082FD0 | `cmd_get_level_value` | level |
| 80083000 | `cmd_set_level_value` | level |
| 80083030 | `tagged_polygons_wave` | level |
| 80083364 | `actor_get_floor_polygon` | level |
| 800833A8 | `player_apply_floor_force` | weapons |
| 8008361C | `cmd_animate_liquid_surface` | level |
| 800836EC | `cmd_get_constant_250000` | effects |
| 80083700 | `emitter_destroy` | effects |
| 80083758 | `emitters_clear` | effects |
| 800837D0 | `particle_fade_color` | effects |
| 80083890 | `emitter_resolve_texture` | effects |
| 80083C00 | `color_vary` | effects |
| 80083C44 | `emitter_create` | effects |
| 80084424 | `emitter_set_pos` | effects |
| 800844A0 | `emitter_set_frames_left` | effects |
| 800844E4 | `emitter_set_color` | effects |
| 80084658 | `particle_begin_quad` | effects |
| 80084794 | `emitters_update_and_draw` | effects |
| 800853B4 | `cmd_create_emitter` | effects |
| 8008541C | `cmd_set_emitter_color` | effects |
| 8008545C | `cmd_set_emitter_view_distance` | effects |
| 80085498 | `cmd_set_emitter_pos` | effects |
| 800854E4 | `cmd_set_emitter_frames_left` | effects |
| 80085514 | `cmd_get_buttons` | weapons |
| 80085534 | `rigid_model_free` | effects |
| 80085774 | `rigid_model_load` | effects |
| 80085AE4 | `actor_draw_rigid_mesh` | effects |
| 80085CE4 | `cmd_tint_mesh` | actors |
| 80085E34 | `cmd_shatter_mesh` | actors |
| 80086430 | `actor_free_own_mesh` | actors |
| 80086474 | `cmd_free_own_mesh` | actors |
| 8008649C | `actor_ride_platform` | level |
| 8008674C | `cmd_get_mesh_unknown_b0` | actors |
| 80086798 | `matrix_direction_angles` | weapons |
| 8008684C | `direction_to_angles` | weapons |
| 800868B4 | `matrix_forward_angles` | weapons |
| 800868FC | `matrix_down_angles` | weapons |
| 80086944 | `camera_bearing_degrees` | sound |
| 80086A70 | `cmd_get_camera_bearing` | sound |
| 80086AAC | `camera_get_right_vector` | effects |
| 80086B9C | `project_triangle` | effects |
| 80086C34 | `project_fourth_point` | effects |
| 80086C54 | `quad_set_texture_rect` | effects |
| 80086C98 | `project_textured_quad` | effects |
| 80086D5C | `project_gouraud_quad` | effects |
| 80086E20 | `project_textured_triangle` | effects |
| 80086EC4 | `vector_length_squared` | weapons |
| 80086F00 | `vector_length` | weapons |
| 80086F54 | `cmd_vector_length` | weapons |
| 80086F9C | `vector_normalize` | weapons |
| 80087050 | `vector_set_length` | weapons |
| 80087128 | `vector_subtract` | weapons |
| 80087168 | `vector_towards` | weapons |
| 800871A8 | `project_world_point` | effects |
| 800872C4 | `cmd_sine` | weapons |
| 800872F0 | `cmd_sine_low` | weapons |
| 80087320 | `cmd_face_velocity` | weapons |
| 80087360 | `cmd_distance_squared_to_player` | weapons |
| 800873D8 | `cmd_vector_set_length` | weapons |
| 800874DC | `cmd_square_root` | weapons |
| 80087508 | `billboard_get` | effects |
| 80087584 | `billboard_set_depth_bias` | effects |
| 800875E0 | `billboards_clear` | effects |
| 800876B8 | `billboard_write_uv` | effects |
| 80087750 | `billboard_change_flags` | effects |
| 800877C4 | `billboard_set_hidden` | effects |
| 800877F0 | `billboards_change_flags` | effects |
| 80087894 | `billboards_set_hidden` | effects |
| 800878C0 | `billboards_destroy` | effects |
| 800878E8 | `billboard_destroy` | effects |
| 80087910 | `billboard_set_corner` | effects |
| 800879C8 | `billboard_get_pos` | effects |
| 800879F0 | `billboard_set_pos` | effects |
| 80087A58 | `billboard_get_size` | effects |
| 80087A90 | `billboard_set_size` | effects |
| 80087B2C | `billboard_is_ended` | effects |
| 80087B64 | `billboard_write_faded_color` | effects |
| 80087C0C | `billboard_write_color` | effects |
| 80087C30 | `billboard_store_color` | effects |
| 80087C40 | `billboard_get_color` | effects |
| 80087CB0 | `billboard_set_color` | effects |
| 80087D14 | `billboard_mark_used` | effects |
| 80087D58 | `billboard_set_animation_stopped` | effects |
| 80087DBC | `cmd_stop_billboard_animation` | effects |
| 80087DEC | `billboard_begin_quad` | effects |
| 80087E74 | `billboard_resolve_texture` | effects |
| 8008810C | `billboard_create` | effects |
| 80088318 | `add_blend_mode` | effects |
| 800883E4 | `billboard_mark_free` | effects |
| 80088430 | `screen_sprite_free` | effects |
| 800884C8 | `screen_sprites_draw` | effects |
| 80088B58 | `billboards_update_and_draw` | effects |
| 80089640 | `cmd_set_billboard_color` | effects |
| 8008968C | `cmd_get_billboard_color` | effects |
| 8008977C | `cmd_destroy_billboards` | effects |
| 800897A4 | `cmd_destroy_billboard` | effects |
| 800897CC | `cmd_set_billboard_hidden` | effects |
| 80089808 | `cmd_set_billboards_hidden` | effects |
| 80089844 | `cmd_get_billboard_pos` | effects |
| 8008992C | `cmd_set_billboard_pos` | effects |
| 80089984 | `cmd_set_billboard_size` | effects |
| 800899C0 | `cmd_set_billboard_depth_bias` | effects |
| 800899FC | `cmd_get_billboard_size` | effects |
| 80089A28 | `cmd_is_billboard_ended` | effects |
| 80089A5C | `cmd_create_billboard` | effects |
| 80089ACC | `cmd_draw_steam_jet` | effects |
| 8008A014 | `screen_sprite_create` | effects |
| 8008A0D0 | `screen_sprite_destroy` | effects |
| 8008A0F4 | `screen_sprites_clear` | effects |
| 8008A138 | `cmd_show_lives` | effects |
| 8008A268 | `cmd_create_screen_sprite` | effects |
| 8008A290 | `cmd_create_vortex_sprite` | effects |
| 8008A2D0 | `cmd_place_vortex_sprite` | effects |
| 8008A360 | `cmd_destroy_screen_sprite` | effects |
| 8008A388 | `cmd_draw_screen_color` | effects |
| 8008A478 | `actor_water_ripples` | effects |
| 8008A550 | `actor_state_effects` | effects |
| 8008A760 | `actor_update_shadow` | effects |
| 8008A908 | `hud_draw_bar` | effects |
| 8008AEC0 | `hud_update_player_health` | effects |
| 8008B0C4 | `hud_update_boss_health` | effects |
| 8008B27C | `cmd_show_boss_health` | effects |
| 8008B2AC | `hud_draw_air_bar` | effects |
| 8008B324 | `hud_draw_jetpack_fuel` | effects |
| 8008B3D8 | `cmd_show_air_bar` | effects |
| 8008B404 | `cmd_set_game_unknown_120` | weapons |
| 8008B424 | `lock_on_count` | weapons |
| 8008B460 | `lock_on_clear` | weapons |
| 8008B484 | `lock_on_is_free` | weapons |
| 8008B4BC | `heavy_effects_tick` | weapons |
| 8008B4F8 | `weapon_state_reset` | weapons |
| 8008B548 | `heavy_effect_reserve` | weapons |
| 8008B584 | `player_weapons_reset` | weapons |
| 8008B684 | `cmd_remove_special_weapon` | weapons |
| 8008B6E4 | `powerup_spawn` | weapons |
| 8008B76C | `heavy_effects_update` | weapons |
| 8008B7A4 | `player_weapons_drop` | weapons |
| 8008B8B8 | `weapon_get_damage` | weapons |
| 8008B8EC | `billboard_create_pistol_flash` | weapons |
| 8008B988 | `texture_set_claim` | weapons |
| 8008BA34 | `cmd_claim_shot_textures` | weapons |
| 8008BAC8 | `weapon_claim_textures` | weapons |
| 8008BB14 | `weapon_stop_charge_effects` | weapons |
| 8008BB7C | `weapon_fire` | weapons |
| 8008BECC | `hud_draw_ammo` | weapons |
| 8008BFAC | `actor_blow_off_joint` | weapons |
| 8008C050 | `player_shoot` | weapons |
| 8008C100 | `play_impact_sound` | weapons |
| 8008C1D0 | `shot_hit_player` | weapons |
| 8008C6C4 | `play_enemy_hit_sound` | weapons |
| 8008C7F0 | `actor_start_frozen` | weapons |
| 8008C864 | `shot_hit_actor` | weapons |
| 8008CD6C | `flame_stream_allocate` | weapons |
| 8008CDB0 | `lock_on_draw_marker` | weapons |
| 8008D12C | `lock_on_draw_all` | weapons |
| 8008D1FC | `lock_on_acquire` | weapons |
| 8008D3B4 | `weapon_read_triggers` | weapons |
| 8008D53C | `weapon_update` | weapons |
| 8008DB64 | `actor_get_head_shot_height` | weapons |
| 8008DBC8 | `actor_get_head_shot` | weapons |
| 8008DC60 | `weapon_find_aim_target` | weapons |
| 8008DED0 | `find_nearest_target` | weapons |
| 8008E060 | `shot_boost` | weapons |
| 8008E118 | `play_underwater_shot_sound` | weapons |
| 8008E160 | `shot_spawn` | weapons |
| 8008FAAC | `mount_drop_egg` | weapons |
| 8008FB78 | `shot_draw_bolt` | weapons |
| 80090448 | `weapon_update_pistol_glow` | weapons |
| 80090A3C | `flame_fill_gap` | weapons |
| 80090C8C | `draw_energy_ribbon` | effects |
| 800910FC | `actor_project` | effects |
| 8009111C | `weapon_project_point` | weapons |
| 80091198 | `draw_ribbon_to_player` | effects |
| 80091244 | `shot_update_effects` | weapons |
| 8009191C | `weapon_interrupt` | weapons |
| 8009197C | `weapon_update_special_glow` | weapons |
| 80091A7C | `player_update_weapon_effects` | weapons |
| 80091FF4 | `weapon_claim_textures_alias` | weapons |
| 80092018 | `nuke_hit_all_enemies` | weapons |
| 80092290 | `shot_explode` | weapons |
| 800927A0 | `give_laser_upgrade` | weapons |
| 800927F8 | `map_point_to_cell` | screens |
| 80082A10 | `cmd_use_bonus_switch` | weapons |
| 80081E8C | `cmd_set_part_color` | level |
| 80081EDC | `cmd_set_part_color_trail` | level |
| 8008200C | `cmd_get_part_color` | level |
| 800821B0 | `cmd_get_part_center` | level |
| 800824A4 | `cmd_get_part_polygon_center` | level |
| 80082698 | `cmd_set_part_solid` | level |
| 80082728 | `cmd_get_part_polygon_normal` | level |
| 80080D58 | `tagged_object_find` | level |
| 80080DD0 | `tagged_object_create` | level |
| 80080F54 | `cmd_start_attached_sound` | sound |
| 80080FB0 | `cmd_get_attached_sound` | sound |
| 80080FF8 | `cmd_play_sound_at` | sound |
| 800810AC | `cmd_stop_attached_sound` | sound |
| 800810F4 | `cmd_move_attached_sound` | sound |
| 800811A8 | `tagged_object_destroy` | level |
| 80081358 | `tagged_object_add_polygon` | level |
| 800815DC | `tagged_object_claim_texture` | level |
| 80081678 | `cmd_claim_texture` | level |
| 800816AC | `tagged_polygon_remove` | level |
| 800817E8 | `tagged_polygon_update_texture` | level |
| 80081BF0 | `tagged_polygons_scroll_texture` | level |
| 80081CF0 | `cmd_scroll_part_texture` | level |
| 80081D58 | `tagged_polygons_set_color` | level |

Weapon code that lives in other files of the original is with weapons too:

| Address | Name | File |
|---|---|---|
| 8004B634 | `actor_collision_callback` | actor.c: damage and death of everything but the player; called by the collision of `actors` |
| 8004A5A0 | `player_collision_callback` | actor.c: damage and pickups of the player; called by the collision of `player` |
| 8004B548, 8004B5A4 | `effect_update_timed`, `projectile_update_until_wall` | actor.c |
| 800942EC .. 80094714 | `weapon_give`, `find_shot_target`, `find_nearest_special_powerup`, `powerup_type_from_letter`, `refill_player` | actordraw.c |
| 80094714 .. 80095930 | `draw_glow_disc`, `collect_powerup`, `apply_pending_health`, `allocate_shot_id`, `draw_energy_ring`, `load_*_textures`, `fire_shot_command` | actordraw.c |
| 80095C94, 800966DC, 800969EC | `actor_burst_bone`, `draw_weapon_banner`, `find_nuke_shot` | actordraw.c |
| 80093A8C .. 80093C38 | `weapon_effects_reset` and the projectile commands | maps.c |

What `effects` took from actordraw.c:

| Address | Name | Where |
|---|---|---|
| 80093C60 .. 800941AC | `draw_flame_quad`, `draw_jet_flame`, `draw_jetpack_flames` and its command | `src/game/effects/actor_effects.cpp` says which flames burn, `src/view/effects/` draws them |
| 80095D6C, 800961DC | `actors_push_by_fan`, `update_fan` | `src/game/effects/fan.cpp` |
| 800962AC | `blend_light_colors` | `Effects::blend_light_colors` |
| 8009643C, 80096514 | `draw_gradient_line`, `draw_look_frame` | `Effects::draw_look_frame`, called by the camera |

## Split of geometry.c, actor.c, pad.c and pathkern.c around the actors

| Original | Part |
|---|---|
| geometry.c: waypoints, distances, angles between points, level flags, moving and colliding, vectors | level |
| geometry.c: commands that start, wait for, push and pop animations (112, 130..138, 144, 145), turn and look (213, 214, 218..232, 234..238, 226), 249 `apply_character_defaults`, 161..163 spawn and remove (`actor_spawn` 8005F288), 539 | actors |
| actor.c: 8004BBC8..8004D378 the update of every actor but the player and the camera (senses, turning, looking, animation of attached actors) and 8004D3C4 `anim_play_sound_at_frame`, 80041AA4..80041EC0 the small distance, angle and lerp functions (`src/game/math/`) | actors |
| actor.c: everything else, also 80041854 `actors_update` | player |
| actor.c: 8004B634 `actor_collision_callback`, 8004A5A0 `player_collision_callback` (damage, death, pickups by contact): `Weapons::actor_touched`, `actor_blocks`, `player_touched`, `player_blocks` | weapons |
| pad.c: 165..168 body, 174..176 animation sets of the player, 188 tint, 189..193 senses, 196 | actors |
| pad.c: the rest | player |
| pathkern.c: 81, 107, 110, 111, 160; levgrid.c 39, 69, 70, 76, 82, 87 (skin, marks, light of a model) | actors |

`src/game/math/` holds what several parts need: sine table, matrices and vectors with the rounding of libgte.

## Running the whole program

Both variables on every run, or a real window opens: `export SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy`.

```sh
BlastoPC --import --image <folder or .cue>        # fills gamedata/convert beside the exe, no window
BlastoPC --level SPORT1 --input .tmp/reference/SPORT1/walk.txt --ticks 600 --trace port.jsonl --shot every:30 shots
python3 tools/compare_traces.py .tmp/reference/SPORT1/walk.jsonl port.jsonl --keys player.pos --from 28
```

- A level starts in `src/app/game/session.cpp` (`Session::Session`): the level part puts its call there.
- A part's picture or sound joins in `make_view_parts()` of `src/app/game/view_parts.cpp`.
- The shared tree must configure at all times: list a file in a CMakeLists.txt only when it exists.
