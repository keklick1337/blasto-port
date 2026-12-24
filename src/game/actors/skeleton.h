#pragma once

#include "formats/blasto/bof.h"
#include "game/math/fixed.h"
#include "game/world.h"

#include <vector>

// Poses with the numbers of the original: what the simulation asks for (muzzles, hands, heads). The picture is made
// from draw_state.h.
namespace blasto {

// The number the scripts and the fields look_bone, gun_bone ... give a bone: 2 is the first one in drawing order.
constexpr s32 bone_number(const fmt::Bone& bone) { return bone.number + 1; }
// In models whose bones have names those fields can also hold a name as the file has it, four characters in one number.
s32 bone_name_number(const fmt::Bone& bone);

// Place and rotation of a bone in the world, with bone_number(); 0: of the actor without its scale. The actor is taken
// as standing free: parents and holders do not count. False when the actor has no model or the model has no such bone
// (`out` is then unchanged).  // [8004FD0C]
bool actor_bone_matrix(World& world, const Actor& actor, s32 bone, Matrix& out);

// A point in the space of the actor (bone 0) or of a bone, in the world; without `add_position` only turned.
// [80095A90]
Vec3i actor_point_to_world(World& world, const Actor& actor, const Vec3s& point, bool add_position, s32 bone = 0);

// The angles and the offset of a bone relative to its parent as the pose of the actor has them: interpolated between
// the frames, with the turns of look_bone, second_look_bone and torso_bone, and without what the root motion does. The
// scale of scaled_bone is not in it. Rotation order Rz * Ry * Rx.
fmt::BoneKey actor_bone_key(World& world, const Actor& actor, const fmt::SkinModel& skin, std::size_t bone);

// The same as a matrix, with the scale of scaled_bone.
Matrix local_bone_matrix(World& world, const Actor& actor, const fmt::SkinModel& skin, std::size_t bone);

// All bones of the actor's model, by index, relative to `base`.
std::vector<Matrix> actor_pose(World& world, const Actor& actor, const Matrix& base);

}  // namespace blasto
