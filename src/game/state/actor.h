#pragma once

#include "game/state/types.h"

namespace blasto {

// Everything that moves, is drawn alone or can be touched: Blasto, enemies, shots, pickups, doors, the camera, invisible
// helpers. Offsets of the original at the left of the comments (hex). A new field goes into fields.def too.
struct Actor {
    EntityRef self{};                 // port handle of this record
    s32 first_script = 0;             // 000 first ScriptInstance that runs on it, newest first; 0 = none
    s32 first_trigger = 0;            // 004 first Trigger, newest first; 0 = none
    s32 first_message = 0;            // 00C first Message, newest first; 0 = none
    EntityRef next_sibling{};         // 014 next actor of the same parent (of the roots when parent is null)
    EntityRef prev_sibling{};         // 018 child list link
    EntityRef next_actor{};           // 01C link of the list of all actors, newest first; World::update walks it
    EntityRef prev_actor{};           // 020 list of all actors
    EntityRef parent{};               // 024 actor this one is attached to: pos and rot are relative to it; null = root
    EntityRef first_child{};          // 028 children drawn with the parent
    // 02C actor that spawned it (the shooter of a shot, the followed actor of the camera)
    EntityRef creator{};
    EntityRef tagged_objects{};       // 038 first TaggedObject made of polygons of this actor's model
    EntityRef group{};                // 03C group the actor belongs to
    EntityRef next_in_group{};        // 040
    EntityRef prev_in_group{};        // 044
    EntityRef level{};                // 048 level part the actor belongs to
    // 050 placement record it was spawned from: index in the level's list + 1, 0 = spawned by a script
    s32 placement = 0;
    EntityRef object_a{};             // 054 object slot of the scripts: target of a shot, helper actor ...
    EntityRef object_b{};             // 058 second object slot of the scripts
    EntityRef object_c{};             // 05C third object slot of the scripts
    EntityRef mount{};                // 060 player: creature or vehicle being ridden, or the babe being carried
    EntityRef model{};                // 064 Model of the actor
    // 0A0 ActorUpdate: routine called once per frame (a function pointer in the original)
    s32 update_kind = 0;
    EntityRef skin_model{};           // 0A4 model whose vertices are borrowed
    u8 waypoint_ids[8]{};             // 0A8 index into the waypoints of the level, one per step of the path
    u8 waypoint_actions[8]{};         // 0B0 what to do at each waypoint; 252, 253, 254 are special in the scripts
    // 0C8 ActorFlag bits: 1 weak shots bounce off, 2 no freeze/ash death, 0x20 dying or leaving, 0x40, 0x80, 0x100,
    // 0x200 ...
    s32 flags = 0;
    s32 shadow = 0;                   // 0CC billboard of the shadow; 0x29A = wanted but not created, 0 = none
    s32 floor_y = 0;                  // 0D0 height of the floor below, for the shadow
    s32 shadow_size = 0;              // 0D4 size of the ground shadow
    s32 floor_triangle = 0;           // 0D8 triangle key of the floor below the actor, 0 = none
    s32 floor_found = 0;              // 0DC 1 = floor below found, the shadow is drawn
    // 0E8 start of the height range for a partial (dissolve) picture; equal to clip_bottom_y = off
    s32 clip_top_y = 0;
    s32 clip_bottom_y = 0;            // 0EC vertical wipe lower bound
    Vec3i work_vector{};              // 0F0 vector of the scripts; output of rotate_vector without output arguments
    Vec3i home_pos{};                 // 100 spawn/guard position; y = 1234567890 = not set yet
    // 110 class bits: 1 player, 2 enemy, 4 player shot, 8 enemy shot, 0x80 babe ... (see CollisionKind)
    s32 collision_kind = 0;
    // 114 contacts of this frame: 0x400 standing on a floor, 1 actor, 2 lethal, 8 pushed ...
    s32 contact_flags = 0;
    // 118 triangle hit by the feet this frame: cell_x<<16 + cell_z<<24 + index, 0 = none
    s32 ground_triangle = 0;
    s32 wall_triangle = 0;            // 11C wall touched this frame, coded the same
    s32 ledge_triangle = 0;           // 120 found by the ledge probe
    s16 ground_cell_x = 0;            // 126 grid cell of floor_contact
    s16 wall_cell_x = 0;              // 128 grid cell of wall_contact
    s16 ledge_cell_x = 0;             // 12A grid cell of ledge_contact
    s16 ground_cell_z = 0;            // 12E grid cell of floor_contact
    s16 wall_cell_z = 0;              // 130 grid cell of wall_contact
    s16 ledge_cell_z = 0;             // 132 grid cell of ledge_contact
    EntityRef ground_level{};         // 138 level of ground_triangle
    EntityRef wall_level{};           // 13C level of wall_contact
    EntityRef ledge_level{};          // 140 level of ledge_contact
    EntityRef ground_actor{};         // 148 actor stood on (platform)
    EntityRef wall_actor{};           // 14C actor touched as a wall
    EntityRef ledge_actor{};          // 150 actor found by the ledge probe
    s16 gravity = 0;                  // 154 added to vel y each frame; player 0 while hanging, flying, swimming
    s16 ceiling_bounce = 0;           // 156 ? speed factor on a ceiling hit
    Vec3i drag{};                     // 158 part of the velocity kept per frame, /4096 per axis
    s32 drag_w = 0;                   // 164 ? fourth component of the drag vector, copied with it
    s32 collision_mask = 0;           // 168 what it collides with: 1 walls, 2 floor, 4 actors, 8 ledge probe, 0x80 ...
    s32 collision_wait = 0;           // 16C frames until the next full collision check
    s32 collision_interval = 0;       // 170 check collision every n-th frame
    Vec3i last_checked_pos{};         // 174 position at the last collision check
    Vec3i previous_checked_pos{};     // 184 position before that; actor_return_to_ground puts the actor back here
    s32 script_value_194 = 0;         // 194 ? used once by scripts; set to 50000000 by the kernel
    s32 player_distance_squared = 0;  // 198 refreshed by the update of all actors, clamped to 0x3FFF0001
    s32 camera_distance_squared = 0;  // 19C refreshed by actors_update
    s32 prev_camera_distance_squared = 0; // 1A0 value of 19C one frame earlier
    // 1A4 four characters: broadcast_message sends to the actors of a kind; set by the script setupAI
    s32 message_kind = 0;
    // 1A8 0 = turn to turn_point, 1 = turn_point holds pitch and yaw, else the actor to turn to
    s32 turn_target = 0;
    Vec3i turn_point{};               // 1AC point, angles, or offset from the target actor
    s32 turn_divisor = 0;             // 1B8 rot += difference / divisor, 0 means 8
    s32 look_target = 0;              // 1BC same rule as turn_target, for look_bone
    Vec3i look_point{};               // 1C0 position, angles or offset for aim_target
    s32 look_divisor = 0;             // 1CC smoothing of the aim bone
    s32 second_look_target = 0;       // 1D0 like turn_target, for the second aim bone
    Vec3i second_look_point{};        // 1D4 position, angles or offset
    s32 second_look_divisor = 0;      // 1E0 smoothing of the second aim bone
    Vec3i prev_pos{};                 // 1E4 position before this frame's movement
    Vec3i pos{};                      // 1F4 world position (relative to parent when attached); y points down
    s16 width = 0;                    // 204 half size of the collision box in x
    s16 height = 0;                   // 206 height of the collision box
    s16 depth = 0;                    // 208 half size in z, also length of the forward probe
    s16 radius = 0;                   // 20A bounding radius: culling and distance tests
    s16 bottom_offset = 0;            // 20E from pos down to the feet: feet y = pos.y + this
    Vec3i moved{};                    // 214 movement really done in the last frame
    Vec3i vel{};                      // 224 world velocity per frame
    Vec3s local_vel{};                // 234 velocity in the actor's own axes
    Vec3s rot{};                      // 23C x pitch, y yaw, z roll; 4096 = full turn
    Vec3s angular_vel{};              // 244 ? added to rot each frame
    Vec3s scale{};                    // 254 4096 = 1
    Vec3i beam_step{};                // 25C shot: one segment of the drawn bolt
    s32 view_pitch_offset = 0;        // 26C added to the pitch when testing the view cone
    s32 sight_range_squared_bonus = 0; // 270 added to sight_range squared
    s32 near_range_squared_bonus = 0; // 274 added to near_range squared
    s32 water_y = 0;                  // 27C height of the water surface at the actor, 0xFFFFFF = no water
    s32 tint_color = 0;               // 280 r | g<<8 | b<<16, 0x808080 neutral, 0x2000000 semi-transparent
    s32 draw_depth_offset = 0;        // 284 ? drawing order bias: 0x118 for root actors, 0 for rigid models
    s32 upper_body_bone_limit = 0;    // 288 bones below this index follow the upper animation, 0 = off
    s32 vertical_root_motion = 0;     // 28C 1 = the root motion of the animation also moves y
    s16 anim_running = 0;             // 290 not 0 = the animation advances
    s16 anim_once = 0;                // 292 1 = hold the last frame instead of looping
    s32 anim_status = 0;              // 294 -1 just set, 0/1 blending in, 2 playing, 3 finished
    s32 anim_id = 0;                  // 298 animation inside the active set, -1 = none
    s32 upper_anim_status = 0;        // 29C same as 294 for the upper track
    s32 upper_anim_id = 0;            // 2A0 same as 298 for the upper track
    s32 anim_frame = 0;               // 2A4 current frame, 24.8 fixed
    s32 anim_next_frame = 0;          // 2A8 frame it is blended with, 24.8 fixed
    s32 upper_anim_frame = 0;         // 2AC 8.8 fixed
    s32 upper_anim_next_frame = 0;    // 2B0 8.8 fixed
    s32 move_speed = 0;               // 2B4 wanted forward speed; the root motion is scaled to it
    s32 requested_anim_set = 0;       // 2B8 set | variant<<16 being loaded, -1 = none
    s32 active_anim_set = 0;          // 2C0 set | variant<<16 in use: 0 base, 1 riding, 2 ... ; >= 5 loaded by scripts
    s32 anim_set_is_scripted = 0;     // 2C4 1 for sets >= 5: the player code leaves the animation alone
    s32 character_id = 0;             // 2C8 index in the character table, -1 = none; changes with some anim sets
    s32 upper_anim_set = 0;           // 2D0 ?
    s32 anim_set_slot = 0;            // 2D8 ?
    s32 upper_character_id = 0;       // 2E0 ? character whose animations the upper track uses
    s32 look_bone = 0;                // 2E8 bone turned to look_target, -1 = none
    s32 second_look_bone = 0;         // 2EC bone turned to second_aim_target, -1 = none
    Vec3s look_rot{};                 // 2F0 rotation of look_bone relative to the body
    s16 look_height_offset = 0;       // 2F6 eye height above pos used when looking at a target
    Vec3s second_look_rot{};          // 2F8 2F8 pitch 2FA yaw 2FC roll of second_aim_bone
    s32 torso_bone = 0;               // 300 bone turned by torso_rot, -1 = none
    s32 extra_bone = 0;               // 304 ? bone turned by extra_bone_rot
    Vec3s torso_rot{};                // 308 308 pitch 30A yaw 30C roll; player leans and looks with it
    Vec3s extra_bone_rot{};           // 310 ? rotation for fourth_bone
    s32 root_bone = 0;                // 318 bone giving the root motion, below 0 = none
    s32 scaled_bone = 0;              // 31C bone drawn with bone_scale; scale 0 = limb blown off
    Vec3i root_motion{};              // 320 movement of the animation root this frame
    Vec3i prev_root_pos{};            // 330 root position of the last animation frame
    s32 prev_root_pitch = 0;          // 340 root rotation of the anim
    s32 prev_root_yaw = 0;            // 344 root rotation of the anim
    Vec3s bone_scale{};               // 350 scale of scaled_bone, 4096 = 1
    // 358 bone number + 1 whose matrix is given to gun, 0 = none; also the muzzle of shots
    s32 gun_bone = 0;
    s32 jetpack_bone = 0;             // 35C bone number + 1 whose matrix is given to jetpack
    EntityRef gun{};                  // 360 actor attached to gun_bone
    EntityRef jetpack{};              // 364 actor attached to jetpack_bone
    Vec3s light_dir{};                // 368 own light direction, (0, 0, 32000) at creation
    u8 light_color[3]{};              // 370 own light colour, 0x80 = neutral
    s32 removal_counter = 0;          // 374 passes since the removal began; freed on the third
    s32 shot_parameter = 0;           // 378 given to shots it fires (weapon number of the shooter)
    // 37C which senses run: SenseFlag 1 sight, 2 near, 4 reach, 8 ground, 0x10 turn yaw, 0x20 look, 0x40 second look
    // ...
    s32 sense_flags = 0;
    s32 sense_results = 0;            // 380 same bits: what the senses found; a change raises the events 11..26
    s16 forward_speed = 0;            // 384 added to vel along rot each frame
    s32 param_a = 0;                  // 388 parameter of the placement record, meaning by script
    s32 param_b = 0;                  // 38C from the placement record
    s32 param_c = 0;                  // 390 number of the babe for BABE; player: jump velocity
    // 394 free variable of the scripts; player: state timer; camera: camera mode; shot: flame age
    s16 script_short_a = 0;
    s16 script_short_b = 0;           // 396 free variable; jetpack: fuel
    s16 script_short_c = 0;           // 398 free variable
    s16 script_short_d = 0;           // 39A free variable
    s32 script_int_a = 0;             // 39C free variable, set from the placement
    s32 script_int_b = 0;             // 3A0 free variable, set from the placement; shot: life time
    s32 script_int_c = 0;             // 3A4 free variable, set from the placement
    s32 script_int_d = 0;             // 3A8 free variable, set from the placement; shot: speed
    // 3AC shot: byte 0 weapon, 1 charge, 2 level or body part, 3 flame stream; free variable elsewhere
    s32 shot_code = 0;
    s32 script_int_e = 0;             // 3B0 ? script variable
    s32 script_int_f = 0;             // 3B4 ? script variable
    s32 script_int_g = 0;             // 3B8 ? script variable
    s16 health = 0;                   // 3E4 player maximum 6000 (8000 after the upgrade); <= 0 = dead
    s16 damage = 0;                   // 3E6 taken from the health of an actor it touches
    s16 extra_param = 0;              // 3E8 ? placement parameter 12
    s16 level_flag = 0;               // 3EA level flag from placement parameter 20, meaning by script
    s16 removed_flag = 0;             // 3EC level flag set when the actor is removed for good, 0 = none
    s16 required_flag = 0;            // 3EE level flag that must be set before the actor is there or works
    s32 billboards = 0;               // 3F0 up to four billboard numbers, one per byte (glow of a shot, charge glow)
    Vec3i vector_a{};                 // 3F8 vector of the scripts; result of rotate_offset
    Vec3i vector_b{};                 // 408 vector of the scripts
    Vec3i vector_c{};                 // 418 vector of the scripts
    Vec3i vector_d{};                 // 428 vector of the scripts
    Vec3i platform_pos{};             // 438 position of platform in the last frame
    Vec3s platform_offset{};          // 448 own position relative to the platform
    Vec3s platform_rot{};             // 450 rotation of the platform in the last frame
    EntityRef platform{};             // 458 actor stood on in the last frame
    s32 clip_height = 0;              // 464 used with clip_at_height
    s16 face_texture_a = 0;           // 468 ? mouth and eye texture coordinates while talking and blinking
    s16 face_texture_b = 0;           // 46A ? see 468
    s16 face_texture_c = 0;           // 46C ? see 468
    s16 face_texture_d = 0;           // 46E ? see 468
    s16 being_removed = 0;            // 470 1 = waiting to be freed: ignore it everywhere
    s16 unknown_474 = 0;              // 474 ? tested before collision and drawing
    s16 no_frame_blend = 0;           // 476 1 = no interpolation between animation frames
    s16 tint_active = 0;              // 478 1 = drawn with the vertex colours of command 111
    s16 has_own_matrix = 0;           // 47A ? attached to a bone: its matrix comes from the holder
    s16 no_object_collision = 0;      // 47C 1 = no collision with other actors' polygons
    s16 on_screen = 0;                // 47E -1/1 = drawn in the last frame
    s16 rotation_order_xyz = 0;       // 480 1 = RotMatrix order, 0 = YXZ
    s16 new_flags = 0;                // 482 3 at creation: 1 hidden for one frame, 2 = previous position not valid yet
    s16 hidden = 0;                   // 484 1 = not drawn
    s16 ignore_platform = 0;          // 486 1 = not carried by platforms
    s16 screen_space = 0;             // 488 1 = placed relative to the screen, no camera transform
    s16 clip_at_height = 0;           // 48A ? 1 = cut at clip_height
    s16 step_surface = 0;             // 48C surface of the last step sound, -1 = default of the level
    s16 not_drawn = 0;                // port 1 = hidden in this tick, whatever the reason; on_screen also needs its place
    s16 vertex_tint_blend = 0;        // port 1 = the colours of command 111 are drawn translucent
    Vec3s vertex_tint{};              // port r, g, b of command 111
    s32 vertex_tint_amount = 0;       // port 0..256: how much of vertex_tint the colours of the model take
    EntityRef shooter{};              // port: shot: who fired it; the original leaves creator empty
};

// Actor::update_kind: the routine the kernel calls for the actor after its movement.
enum class ActorUpdate : s32 {
    None = 0,
    Generic = 1,       // [8004BE64] update_generic_actor for the first time; it becomes GenericRunning
    Player = 2,        // [8004A4A0] for the first time; it becomes PlayerRunning
    Camera = 3,        // [80042174] the same
    GenericRunning = 4,  // [8004BE8C] senses, turning, animation; only now it collides with contacts of actors
    PlayerRunning = 5,   // [8004AB10]
    CameraRunning = 6,   // [80042288]
};

}  // namespace blasto
