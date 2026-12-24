#pragma once

#include "game/world.h"

#include <array>

// The animation of an actor: Actor::anim_* and upper_anim_*. Frames are 24.8 fixed point numbers of the model's file;
// an animation is a number that the actor's character (Actor::character_id) turns into a range of frames.
//
// Between two animations the pose slides from the frame it stands at to the first one of the new range (blending).
// While an animation plays, the pose lies between anim_frame and anim_next_frame, and what its root bone does moves the
// actor (Actor::vel). The upper body can follow a track of its own: Actor::upper_body_bone_limit.
//
// A babe that is carried or a creature that is ridden (Actor::mount) follows the player's animations: the functions
// with a body animation take it along.
namespace blasto {

// Actor::anim_status, upper_anim_status, and the results of the functions that advance.
enum class AnimStatus : s32 {
    Set = -1,      // asked for, not advanced yet
    Blending = 0,  // on the way to the first frame
    Started = 1,   // at the first frame
    Playing = 2,
    Finished = 3,  // at the last frame; a loop is there once in every round
};

// Starts an animation, sliding from the current pose. Nothing happens when it runs already. Returns the number of the
// animation the actor has then.
s32 anim_set(World& world, Actor& actor, s32 anim);                 // [8007A8A4]
s32 anim_set_now(World& world, Actor& actor, s32 anim);             // [8007A98C] without sliding
s32 anim_set_at(World& world, Actor& actor, s32 anim, s32 offset);  // [8007AA64] at a frame inside the range
s32 anim_restart(World& world, Actor& actor, s32 anim);             // [8007A814] even when it runs already
s32 anim_restart_now(World& world, Actor& actor, s32 anim);         // [8007A838]

// One tick: `speed` in frames * 256, `blend_speed` while sliding. Give them from anim_speed() and anim_blend_speed().
void anim_loop(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed);  // [8007AB54]
void anim_once(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed);  // [8007AC6C] holds the last frame
// The same with a range of frames instead of an animation.  // [8007B098]
s32 anim_step(World& world, Actor& actor, s32 first, s32 last, s32 speed, s32 blend_speed, bool once);

s32 upper_anim_set(World& world, Actor& actor, s32 anim);                               // [8007AD84]
s32 upper_anim_set_now(World& world, Actor& actor, s32 anim);                           // [8007AE04]
s32 upper_anim_restart(World& world, Actor& actor, s32 anim);                           // [8007A85C]
s32 upper_anim_restart_now(World& world, Actor& actor, s32 anim);                       // [8007A880]
s32 upper_anim_loop(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed);  // [8007AE74]
s32 upper_anim_once(World& world, Actor& actor, s32 anim, s32 speed, s32 blend_speed);  // [8007AEEC]

s32 anim_speed(World& world, const Actor& actor);                  // [8007B388]
s32 anim_blend_speed(World& world, const Actor& actor);            // [8007B3B8]
s32 anim_first_frame(World& world, const Actor& actor, s32 anim);  // [8007B3E8] below 0: there is no such animation
s32 anim_last_frame(World& world, const Actor& actor, s32 anim);   // [8007B40C]

// Remembers where the root bone stands; `move`: also moves the actor by what it did since the last call.  // [8007B478]
void anim_apply_root_motion(World& world, Actor& actor, bool move);

// Did the animation pass `frame` between two values of anim_frame (24.8)?  // [part of 8004D3C4]
bool anim_passed_frame(s32 before, s32 now, s32 frame);

// Frames of the player's model that other files replace.
struct FrameSpan {
    s32 first = 0;
    s32 count = 0;
};
const std::array<FrameSpan, 4>& anim_set_areas();  // parallel to PlayerAnimSets::areas

// --- Animation sets of a player --------------------------------------------------------------------------------------
// The player has more animations than one model holds. Set 0 is always there; the others are loaded when somebody asks:
// 1 carrying or riding, 2 jetpack, 3 swimming, 4 special ones (BLASTS<variant>), 10 looking over an edge ..., 11 idle,
// 13 deaths. A set replaces another one of its group (1..4, 10, 11, 13), and it changes the character of the actor.

// Forgets the sets of a player whose level begins and asks for the swimming one, as the original does.  // [80079E88]
void anim_sets_reset(World& world, int slot);
// Asks for a set; it is ready a little later.  // [8007A3B4]
void anim_set_request(World& world, int slot, s32 set, s32 variant);
// Uses a set that was asked for: 1 done, 0 still loading, -1 nobody asked for it, -2 it is locked.  // [8007A5EC]
s32 anim_set_use(World& world, Actor& actor, s32 set, s32 variant);
s32 anim_set_lock(World& world, int slot, s32 set, bool locked);  // [8007A368, 8007A390] returns the old state
bool anim_set_is_loaded(World& world, int slot);                  // [8007A008] any of the sets 0..4

}  // namespace blasto
