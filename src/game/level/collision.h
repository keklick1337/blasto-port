#pragma once

#include "game/level/geometry.h"
#include "game/math/angles.h"
#include "game/math/fixed.h"
#include "game/world.h"

#include <array>
#include <optional>
#include <vector>

// Everything about touching: segments against the level and the moving objects, movement of an actor with all its
// contacts, actor against actor.
namespace blasto {

// What a query looks for; it is also the message number a tagged object gets when its polygon is hit.
namespace query {
constexpr s32 kShot = 1;  // everything but polygons with kPassesProjectiles; also the camera
constexpr s32 kWall = 3;
constexpr s32 kFloor = 4;  // floors and ceilings
constexpr s32 kLedge = 8;
constexpr s32 kWall16 = 16;
constexpr s32 kAny = 32;
constexpr s32 kStandingOn = 0x40;  // message only: a player is above the polygon
}  // namespace query

// Bits of Actor::collision_mask and of the mask of move().
namespace collide {
constexpr s32 kWalls = 1;
constexpr s32 kFloor = 2;
constexpr s32 kActors = 4;
constexpr s32 kLedge = 8;
constexpr s32 kObjects = 0x80;   // polygons of the rigid models of other actors
constexpr s32 kAround = 0x200;   // the wall probe turns: front, right, left, back in six frames
constexpr s32 kFlying = 0x1000;  // one probe along the movement in all three axes
}  // namespace collide

// Number of a triangle in Actor::ground_triangle and its siblings; 0 = none. Positive: a triangle of a level cell, the
// level is in the field beside it. Negative: a triangle of the rigid model of an actor.
constexpr s32 level_triangle_key(s32 cell_x, s32 cell_z, s32 polygon) {
    return static_cast<s32>((static_cast<u32>(cell_x) << 16) + (static_cast<u32>(cell_z) << 24)) + polygon + 1;
}
struct TriangleCell {
    s32 x, z;
};
constexpr TriangleCell triangle_cell(s32 level_key) { return {level_key >> 16 & 0xFF, level_key >> 24}; }
constexpr s32 object_triangle_key(EntityRef actor, s32 polygon) {
    return static_cast<s32>(0x80000000u | (actor.index() & 0x7FFF) << 16 | static_cast<u32>(polygon + 1));
}

struct TriangleRef {
    const CollisionTriangle* triangle = nullptr;
    // The polygon of the file; its flags and vertices are those before any script changed them.
    const fmt::StaticPolygon* polygon = nullptr;
    LevelInstance* level = nullptr;  // null: the triangle belongs to `actor`
    Actor* actor = nullptr;
    explicit operator bool() const { return triangle != nullptr; }
};

// Where a query starts to look: the triangle that was hit the last time is tried first and ends the search when it is
// hit again.
struct CastHint {
    s32 triangle = 0;
    EntityRef level{};
    s32 cell_x = 0;
    s32 cell_z = 0;
};

struct CastHit {
    s32 triangle = 0;  // key, 0 = nothing was hit
    EntityRef level{};
    // The cell under the start of the query, which is not always that of the triangle.
    s32 cell_x = 0;
    s32 cell_z = 0;
    EntityRef actor{};       // whose model was hit, null = the level
    bool hint_left = false;  // no cell was there to try the hint on: the next query does
    bool off_level = false;  // no loaded cell under the start: whoever asks should not move there
    // Depth below the start of a surface that nothing stops at (water, quicksand).
    std::optional<s32> soft_floor;
    explicit operator bool() const { return triangle != 0; }
};

// The tagged object whose polygon is nearest to the start of the query and what it is told.
struct TouchedPart {
    EntityRef object{};
    s32 distance = 0x3FFFFFFF;
    s32 part = 0;
    Vec3i pos{};
    bool operator==(const TouchedPart&) const = default;
};

// The contact of the actor `mover` with `other`. asking: is `other` solid, that is, does it push `mover` away? The
// answer counts. Not asking: they touch; damage, pickups and so on happen now.
using ContactCallback = bool (*)(World& world, Actor& mover, Actor& other, bool asking);

// What the movement keeps for each player besides PlayerState.
struct PlayerMotion {
    Vec3i carried{};       // [800CE048] motion taken over from the platform; decays in the air
    Vec3i floor_normal{};  // [801F4210] of the triangle stood on, turned with its actor; the player's part writes it
    struct Place {
        Vec3i pos{};
        s32 yaw = 0;
    };
    std::array<Place, 7> places{};  // [801F7260] where he was before he got stuck
    s32 next_place = 0;             // [800CCD50]
    s32 stuck_frames = 0;           // [800CCD54]
    s32 level_id = 0;               // [800CCFA4] level he stood on last: a change raises events 2 and 3 of the levels

    void sync(StateIo& io);
};

// Variables of the player's part that the movement reads and writes. Never null: they point to spare ones until the
// player's part connects its own.
struct PlayerMotionLinks {
    s32* wanted_yaw = nullptr;       // [800CCD34]
    s32* view_yaw = nullptr;         // of a view the player turns: only what carries or places him turns it as well
    s32* hazard = nullptr;           // [800CCCEC] 2 lava wall, 3 deadly
    s32* quicksand_depth = nullptr;  // [800CCCE4]
    s32* death = nullptr;            // [800CCD08] not 0: a death or exit animation runs
    s32* in_air = nullptr;           // [800CCD14]
};

struct CastOptions {
    CastHint hint{};
    Actor* asker = nullptr;          // who is told to the tagged object, and whom its message comes from
    TouchedPart* touched = nullptr;  // where to collect the nearest tagged polygon, null = do not look for it
    bool raise = false;              // send that object its message at once
};

class CollisionSystem : public System {
public:
    explicit CollisionSystem(World& world);
    void sync(StateIo& io) override;

    // --- Queries ---
    // Cuts `direction` at the nearest triangle of the levels that the segment from `pos` meets.  // [80059A3C]
    CastHit cast_level(const Vec3i& pos, Vec3i& direction, s32 kind, const CastOptions& options = {});
    // The same against the rigid model of one actor. A hint the level has left is tried first, whatever it belongs to,
    // as in the original; `touched` goes on from what the query of the level found.  // [8005AD00]
    CastHit cast_actor(Actor& target, const Vec3i& pos, Vec3i& direction, s32 kind, const CastOptions& options = {});
    // The level and the rigid models near `asker` (null: only the level); nothing is told to anybody. For sights,
    // shots, the camera.
    CastHit cast(const Vec3i& pos, Vec3i& direction, s32 kind, Actor* asker = nullptr);
    // The rigid models an actor could touch in this frame, 32 at most.  // [80059824]
    std::vector<EntityRef> objects_near(const Actor& actor);
    // What a look along `direction` ends at, of any length and through any number of cells: the level and every rigid
    // model but `skip`. For the crosshair and the eye of the view; it leaves no trace in the state.
    CastHit sight(const Vec3i& pos, Vec3i& direction, const Actor* skip = nullptr);
    TriangleRef triangle(s32 key, EntityRef level);  // [80058A8C]
    TriangleRef triangle(const CastHit& hit) { return triangle(hit.triangle, hit.level); }
    enum class Contact : s32 { Ground = 1, Wall = 2, Ledge = 3, FloorBelow = 4 };
    TriangleRef contact_triangle(const Actor& actor, Contact contact);  // [800589CC]
    // Tells a tagged object that it was hit: message `kind` with part, position and the actor.
    void send_touch(const TouchedPart& touched, s32 kind, EntityRef sender, EntityRef actor);

    // --- Movement ---
    // Moves an actor by its velocity through the world. mask: collide bits. callback null: it passes through other
    // actors. Returns 1 wall | 2 floor | 4 actor.  // [8005B710, 8005B73C]
    s32 move(Actor& actor, s32 mask, ContactCallback callback = nullptr);
    // Clears the contact bits and collects who can be touched, before the actors move.  // [80058D3C]
    void build_lists();
    void store_previous_positions();  // [80058E7C]

    // Who is being moved or updated now, afterwards the last one: a query at the muzzle of a shot tells the tagged
    // objects this one, not the shot.  // [800CCFA0]
    EntityRef updating_actor() const { return updating_actor_; }
    void set_updating_actor(const Actor& actor) { updating_actor_ = actor.self; }
    // The last one that moved was a player: only then the original looks for tagged polygons of the levels.
    bool player_moved_last() const { return player_moved_last_ != 0; }  // [800CDD64]
    EntityRef& last_level() { return last_level_; }  // [800CCF98] of the last level triangle any query hit
    PlayerMotion& motion(int slot) { return motion_[static_cast<std::size_t>(slot)]; }
    PlayerMotionLinks& links(int slot) { return links_[static_cast<std::size_t>(slot)]; }

private:
    struct Box {
        Vec3i low{}, high{};
    };
    struct Mover;  // one call of move()

    static Box bounds(const Actor& actor);        // [80058B9C]
    static Box swept_bounds(const Actor& actor);  // [80058C2C]
    bool collide_boxes(Actor& actor, Actor& other, const Box& swept, Vec3i& push,
                       ContactCallback callback);                                                // [80058EF8]
    bool collide_actors(Actor& actor, const Box& swept, Vec3i& push, ContactCallback callback);  // [80059524]
    void ride_platform(Actor& actor, Actor* platform, Vec3i& motion, int slot);                  // [8008649C]
    void raise_contact(Actor& actor, EntityRef object, s32 for_object, s32 for_both);            // [8005B5C4]
    int player_slot(const Actor& actor) const;

    World& world_;
    std::array<PlayerMotion, kMaxPlayers> motion_{};
    std::array<PlayerMotionLinks, kMaxPlayers> links_{};
    std::array<std::array<s32, 5>, kMaxPlayers> spare_{};
    EntityRef last_level_{};
    EntityRef updating_actor_{};
    s32 player_moved_last_ = 0;
    // Built anew every tick before the actors move.
    std::vector<EntityRef> touchable_;            // [801F3BE8]
    std::vector<EntityRef> touchable_by_player_;  // [801F4688]
};

inline CollisionSystem& collision(World& world) { return world.system<CollisionSystem>(); }

}  // namespace blasto
