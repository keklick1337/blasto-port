#pragma once

#include "formats/blasto/data_view.h"
#include "formats/blasto/texture.h"
#include "formats/blasto/vec.h"
#include "formats/common/status.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// BOF: a model with bones and its animation frames (docs/FORMATS.md, "BOF").
namespace blasto::fmt {

enum class SkinPolygonType : std::uint8_t {
    Gouraud = 1,          // the colour, lit
    TexturedGouraud = 3,  // the texture times the colour, lit
    Environment = 16,     // mirrors the texture ENVIRO: texture coordinates come from the normals, colour unlit
};

struct SkinPolygon {
    SkinPolygonType type = SkinPolygonType::Gouraud;
    std::array<std::uint16_t, 3> vertices{};  // into SkinModel::vertices
    std::array<Vec3s, 3> normals;             // in the space of the model, not of the bones
    Rgb8 colour;                              // 128 = 1.0 with a texture, 255 = 1.0 without
    bool translucent = false;
    std::array<Uv8, 3> uv;      // TexturedGouraud only
    std::int16_t texture = -1;  // into SkinModel::textures
    // 0: none. 1, 2: the game may move this polygon's texture coordinates by an offset of that group: the face of a
    // character changes its expression this way.
    std::uint16_t uv_group = 0;

    bool operator==(const SkinPolygon&) const = default;
};

struct SkinVertex {
    Vec3s position;          // relative to the bone
    std::uint16_t bone = 0;  // into SkinModel::bones

    bool operator==(const SkinVertex&) const = default;
};

struct Bone {
    std::string name;  // up to 4 characters; often empty
    std::int16_t parent = -1;
    bool fixed_translation = true;  // the offset from the parent is `translation` in every frame
    Vec3s translation;
    std::uint16_t frame_offset = 0;  // of the bone's data inside a frame
    // The number scripts and the kernel use: 1 for the first bone, counted in drawing order (a bone, its children,
    // then its next sibling).
    std::uint16_t number = 0;

    bool operator==(const Bone&) const = default;
};

// A bone's rotation and offset in one frame. Rotation order: matrix = Rz * Ry * Rx (PsyQ RotMatrixZYX), 4096 = 360
// degrees, not wrapped: the game interpolates the numbers as they are.
struct BoneKey {
    std::int32_t rx = 0;
    std::int32_t ry = 0;
    std::int32_t rz = 0;
    std::int32_t tx = 0;
    std::int32_t ty = 0;
    std::int32_t tz = 0;

    bool operator==(const BoneKey&) const = default;
};

struct SkinModel {
    std::int32_t frame_bytes = 0;
    std::int32_t frame_count = 0;
    std::vector<Bone> bones;  // in file order: a parent before its children, siblings together
    std::vector<SkinVertex> vertices;
    std::vector<SkinPolygon> polygons;
    std::int32_t dropped_polygons = 0;  // polygons of the file that use vertices no bone has
    std::vector<Texture> textures;      // the file has no names for them
    std::vector<std::uint8_t> frames;   // frame_bytes * frame_count, packed
    std::int64_t frames_at = 0;         // where they were in the file (ANIMDAT.STE counts from the file)

    // Bone data of a frame. [8004EDD0..8004EEA0] `frame` and `bone` must exist.
    BoneKey key(std::int32_t frame, std::size_t bone) const;
};

// Interpolated between two keys with a fraction in 1/256, as the game rounds it.
BoneKey interpolate(const BoneKey& a, const BoneKey& b, std::int32_t fraction);

// The bone files of version 0x103. The disc also has six unused older ones, which the game refuses as well.
sh::Result<SkinModel> parse_bof(Bytes file);

// A bone's transform in the space of the model: p' = rotation * p + translation.
struct BoneTransform {
    std::array<std::array<float, 3>, 3> rotation{};
    std::array<float, 3> translation{};
};

// The pose for drawing, one entry for each bone. `root_motion_bone` (or -1): that bone's turn about Y and its x and z
// offsets move the actor instead of the pose, so they are left out here.
std::vector<BoneTransform> pose(const SkinModel& model, std::int32_t frame_a, std::int32_t frame_b,
                                std::int32_t fraction, int root_motion_bone = -1);

}  // namespace blasto::fmt
