#pragma once

#include "game/world.h"

// Velocities that scripts and the ground give to actors.
namespace blasto {

// Sets the velocity towards a point. Returns the frames to arrive; 0: the actor is nearer than one step and is put
// there, without velocity.  // [80082BD4]
s32 move_to(Actor& actor, const Vec3i& target, s32 speed);
// The same towards a mark (path point) of the level object that is the actor's model. Without one the actor stops and
// the result is 0.  // [80082EC0]
s32 move_to_mark(World& world, Actor& actor, s32 mark, s32 speed);
// Conveyor belts and currents: polygons with flag 200 push who stands on them by the shared values CONDIRX, Y, Z of
// their number.  // [800833A8]
void apply_floor_force(World& world, Actor& actor);

}  // namespace blasto
