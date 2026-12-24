#include "game/actors/skeleton.h"

#include "game/actors/actors.h"

namespace blasto {
namespace {

constexpr s32 kFirstNamedBone = 0x40;  // numbers from here on are names

constexpr s16 low(s32 value) { return static_cast<s16>(value); }

bool uses_names(const Actor& a) {
    return a.look_bone >= kFirstNamedBone || a.second_look_bone >= kFirstNamedBone || a.torso_bone >= kFirstNamedBone ||
           a.scaled_bone >= kFirstNamedBone;
}

// What the fields of the actor call a bone.
s32 bone_id(const Actor& actor, const fmt::Bone& bone) {
    return uses_names(actor) ? bone_name_number(bone) : bone_number(bone);
}

Matrix actor_matrix(const Actor& actor) {
    Matrix m = rot_matrix_yxz(actor.rot);
    m.t = actor.pos;
    return m;
}

Matrix place_bone(World& world, const Actor& actor, const fmt::SkinModel& skin, std::size_t bone,
                  const Matrix& parent) {
    const Matrix local = local_bone_matrix(world, actor, skin, bone);
    Matrix out = mul_matrix(parent, local);
    out.t = transform(parent, {low(local.t.x), low(local.t.y), low(local.t.z)});
    return out;
}

}  // namespace

s32 bone_name_number(const fmt::Bone& bone) {
    u32 value = 0;
    for (std::size_t i = 0; i < bone.name.size() && i < 4; ++i) {
        value |= static_cast<u32>(static_cast<u8>(bone.name[i])) << (8 * i);
    }
    return static_cast<s32>(value);
}

fmt::BoneKey actor_bone_key(World& world, const Actor& actor, const fmt::SkinModel& skin, std::size_t bone) {
    ActorSystem& system = actors(world);
    const fmt::Bone& info = skin.bones[bone];
    const bool upper = actor.upper_body_bone_limit > 0 && info.number >= actor.upper_body_bone_limit;
    const s32 frame = upper ? actor.upper_anim_frame : actor.anim_frame;
    const s32 next = upper ? actor.upper_anim_next_frame : actor.anim_next_frame;
    const fmt::BoneKey from = system.frame_key(actor, skin, frame >> 8, bone);
    const fmt::BoneKey to = actor.no_frame_blend != 0 ? from : system.frame_key(actor, skin, next >> 8, bone);
    fmt::BoneKey key = fmt::interpolate(from, to, frame & 0xFF);

    const s32 id = bone_id(actor, info);
    if (id == actor.look_bone) {
        key.rx = actor.look_rot.x;
        key.ry = -actor.look_rot.y;
        key.rz = -actor.look_rot.z;
    } else if (id == actor.second_look_bone) {
        key.ry = -actor.second_look_rot.y - 0x4F;
    } else if (id == actor.torso_bone) {
        key.rx = actor.torso_rot.x;
        key.ry = -actor.torso_rot.y;
        key.rz = -actor.torso_rot.z;
    }
    if (info.number == actor.root_bone + 1) {
        key.ry = 0;
        key.tx = 0;
        key.tz = 0;
        if (actor.vertical_root_motion != 0) key.ty = -0xDC;
    }
    return key;
}

Matrix local_bone_matrix(World& world, const Actor& actor, const fmt::SkinModel& skin, std::size_t bone) {
    const fmt::BoneKey key = actor_bone_key(world, actor, skin, bone);
    Matrix out = rot_matrix_zyx({low(key.rx), low(key.ry), low(key.rz)});
    if (bone_id(actor, skin.bones[bone]) == actor.scaled_bone) {
        scale_matrix(out, {actor.bone_scale.x, actor.bone_scale.y, actor.bone_scale.z});
    }
    out.t = {low(key.tx), low(key.ty), low(key.tz)};
    return out;
}

std::vector<Matrix> actor_pose(World& world, const Actor& actor, const Matrix& base) {
    const fmt::SkinModel* skin = actors(world).data(actor).skin;
    if (skin == nullptr) return {};
    std::vector<Matrix> out(skin->bones.size());
    // A parent stands before its children in the file.
    for (std::size_t i = 0; i < out.size(); ++i) {
        const s16 parent = skin->bones[i].parent;
        out[i] = place_bone(world, actor, *skin, i, parent < 0 ? base : out[static_cast<std::size_t>(parent)]);
    }
    return out;
}

bool actor_bone_matrix(World& world, const Actor& actor, s32 bone, Matrix& out) {
    if (world.model(actor.model) == nullptr) return false;
    if (bone <= 0) {
        Vec3s rot = actor.rot;
        // The body of a player turns ahead of his feet.
        if (const int slot = world.player_slot_of(actor.self); slot >= 0)
            rot.y = low(actors(world).links().body_yaw(slot));
        out = rot_matrix_yxz(rot);
        out.t = actor.pos;
        return true;
    }
    const fmt::SkinModel* skin = actors(world).data(actor).skin;
    if (skin == nullptr) return false;
    for (std::size_t i = 0; i < skin->bones.size(); ++i) {
        if (bone_number(skin->bones[i]) != bone) continue;
        const auto place = [&](auto&& recurse, std::size_t index) -> Matrix {
            const s16 parent = skin->bones[index].parent;
            return place_bone(world, actor, *skin, index,
                              parent < 0 ? actor_matrix(actor) : recurse(recurse, static_cast<std::size_t>(parent)));
        };
        out = place(place, i);
        return true;
    }
    return false;
}

Vec3i actor_point_to_world(World& world, const Actor& actor, const Vec3s& point, bool add_position, s32 bone) {
    Matrix m;
    if (!actor_bone_matrix(world, actor, bone, m)) return add_position ? actor.pos : Vec3i{};
    return add_position ? transform(m, point) : apply_rotation(m, point);
}

}  // namespace blasto
