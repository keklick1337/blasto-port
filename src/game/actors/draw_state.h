#pragma once

#include "formats/blasto/bof.h"
#include "game/actors/actors.h"
#include "game/world.h"

#include <span>
#include <unordered_map>
#include <vector>

// What is to be drawn of the actors: the only thing the view needs to read of them.
//
//     ActorDrawList list;              // owned by the view, one for each World
//     list.capture(world);             // in every tick, in Phase::Picture (ViewPart::tick)
//     for (const DrawnActor& a : list.actors()) {
//         place = lerp(a.before, a.now, alpha); bones = lerp(a.bones_before[i], a.bones_now[i], alpha) ...
//     }
//
// Matrices are floats: p' = rotation * p + translation, in the units of the world (y down). Interpolate the elements of
// two matrices linearly; the steps are small. An actor that is new, or was moved by more than a step, has before ==
// now.
namespace blasto {

using Transform = fmt::BoneTransform;

Transform operator*(const Transform& a, const Transform& b);
Transform lerp(const Transform& a, const Transform& b, float t);

struct DrawnActor {
    enum class Kind : u8 {
        Skin,   // `skin` with bones_*: vertex v of bone b is at bones[b] * v (already in the world)
        Rigid,  // `rigid` at now: its polygons are relative to the actor
        Own,    // `mesh` at now, drawn instead of the model it was made from; textures of `skin` or `rigid`
        None,   // nothing: listed for its place, others hang on it
    };
    Kind kind = Kind::None;
    EntityRef actor{};
    Name8 model{};  // where the pictures come from: LEVEL1/BOF/<model>/NN.png, a level's object by its texture names
    EntityRef level{};  // the level of a level's object, whose texture names its polygons use; else null

    const fmt::SkinModel* skin =
        nullptr;  // polygons, vertices and pictures; not always those of Actor::model (set_skin)
    const fmt::StaticModel* rigid = nullptr;
    const OwnMesh* mesh = nullptr;

    Transform before, now;  // the actor: rotation, scale and place, the parents or the bone that holds it included
    // What billboards and flames of the actor are placed by: the same, but for a gun or a jetpack the bone alone.
    Transform anchor_before, anchor_now;
    std::vector<Transform> bones_before, bones_now;  // Skin: by index of fmt::SkinModel::bones
    bool screen_space = false;  // placed relative to the camera: x right, y down, z forward from the eye
    bool held = false;          // hangs on another actor or on a bone of one: does not sway under water

    // --- Light (docs/FORMATS.md, "Light") ---
    // Skin only. Directions in the space of the model, towards the light, not normalized; colours 0..255. The normals
    // of the model are in the space of the model at rest: do not turn them with the bones.
    std::array<std::array<float, 3>, 3> light_direction{};
    std::array<std::array<float, 3>, 3> light_color{};

    // --- Colour ---
    // Set: every polygon mirrors the texture ENVIRO, unlit, in the colour: its own + (rgb - its own) * amount / 256,
    // translucent (additive) if set. The effect of freezing, burning, being hit.  // [8004E24C]
    struct Tint {
        bool active = false;
        bool translucent = false;
        u8 r = 0, g = 0, b = 0;
        s32 amount = 0;  // 0..256
    } tint;
    // The part of a skinned actor below a plane (under water, in lava) has one colour on its corners.
    // Corners with world y > clip_y (y < clip_y when the eye is below the plane) take `clip_color` instead of the
    // light. [8004FE88]
    bool clipped = false;
    float clip_y = 0;
    u32 clip_color = 0x808080;  // r | g << 8 | b << 16
    // Rigid models: only what lies between top and bottom (heights relative to the actor) is there; both equal: off.
    float wipe_top = 0, wipe_bottom = 0;

    // Texel offsets for polygons with uv_group 1 and 2: expressions of a face. u, v each.
    std::array<u8, 4> face_offset{};
    // Towards the back of the picture when positive: in units for bodies, in steps of 4 units for rigid models.
    s32 depth_offset = 0;

    // --- Shadow ---
    bool shadow = false;  // the round shadow billboard: centre x, z of `now`, at shadow_y
    float shadow_y_before = 0, shadow_y = 0;
    float shadow_radius = 0;
    bool silhouette = false;  // a player: his own outline from above on the floor instead
};

class ActorDrawList {
public:
    // Takes the state after a tick; what was "now" becomes "before". `slot`: the player whose picture it is.
    void capture(World& world, int slot = 0);
    // In the order of the original's drawing: parents before their children, newest first. Not in it: what is hidden
    // and what hangs on it. What only lies outside of the picture or far away is in it.
    std::span<const DrawnActor> actors() const { return actors_; }
    const DrawnActor* find(EntityRef actor) const;

private:
    // What an actor hangs on.
    struct Holder {
        Transform place;
        bool screen_space = false;
    };
    void add_all(World& world, EntityRef first, const Holder* holder);
    void add(World& world, Actor& actor, const Holder* holder);

    std::vector<DrawnActor> actors_, last_;
    std::unordered_map<s32, std::size_t> index_, last_index_;
    std::unordered_map<s32, Transform> carried_;  // bones that hold the gun or the jetpack, by those
    int slot_ = 0;
};

}  // namespace blasto
