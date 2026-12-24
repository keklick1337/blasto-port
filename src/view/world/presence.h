// What the simulation puts into the world and takes out of it only because of its distance comes and goes softly here:
// enemies and pickups at the end of their range, the moving objects of a level, levels that are attached and detached.
// What appears by the will of a script (or near the player) is left alone, and so is what is shot or picked up.
//
// Doors, blocks and lifts exist only 4600 units around the player, far less than one can see. Where they are not there,
// their place is known: that of the level file for those that wait there until somebody comes, or the one they were
// left in. So the view shows them there itself (stand-ins) and hands over to the actor when it comes.
#pragma once

#include "game/actors/draw_state.h"
#include "game/world.h"
#include "view/scene.h"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

namespace blasto {
struct LevelData;
struct LevelGeometry;
struct PlacementState;
}  // namespace blasto

namespace blasto::view {

// How much of a thing is there, in the last two ticks.
struct Share {
    float before = 1.f, now = 1.f;
    float at(float alpha) const { return lerp(before, now, alpha); }
};

class Presence {
public:
    // Something that is drawn although the simulation does not have it.
    struct Extra {
        DrawnActor body;
        Share share;
        std::shared_ptr<const LevelGeometry> geometry{};  // that has its model
        bool stand_in = false;                            // fades with the level around it
    };

    void reset();
    // In every tick, with the bodies of this one and of the one before. `sudden`: another place or a cut, nothing is
    // softened.
    void tick(const World& world, int slot, const ActorDrawList& bodies, std::span<const DrawnActor> last, bool sudden);

    Share of(EntityRef actor) const;
    // A level's object that has just come grows for some ticks, in the original's fog. Here it has its size at once:
    // then this is its rotation.
    std::optional<Transform> full_size(EntityRef actor) const;
    const std::vector<Extra>& extras() const { return extras_; }
    // Null: not one that is on its way out.
    const Extra* leaving(EntityRef actor) const;

    // A step of a share towards all or nothing.
    static float next(float share, bool there) {
        constexpr float kStep = 1.f / 12.f;  // 0.4 seconds
        return there ? std::min(share + kStep, 1.f) : std::max(share - kStep, 0.f);
    }

private:
    struct Known {
        bool waiting = false;  // to be drawn for the first time
        int hidden = 0;        // ticks of that
        bool coming = false, placed_object = false;
        bool returns = false;  // when it is gone it is only far away
        int age = 0;           // ticks since it was drawn first
        Share share;
        Transform turn;                   // without its scale
        EntityRef root{};                 // the actor it hangs on or belongs to
        std::pair<s32, s32> placement{};  // level (EntityRef::id), index
        std::shared_ptr<const LevelGeometry> geometry{};
    };
    struct StandIn {
        Share share{0.f, 0.f};
        Transform place;
        enum class Place : u8 { File, Left, Unknown } kind = Place::File;
        std::shared_ptr<const LevelGeometry> geometry{};
        const fmt::LevelObject* object = nullptr;
        bool looked_up = false;
        bool handed_over = false;  // to the actor, seamlessly
        int missed = 0;            // ticks in which it should have been an actor
        bool seen = false;
    };

    void look_at_actors(const World& world, const ActorDrawList& bodies, bool sudden);
    void keep_the_leaving(const World& world, std::span<const DrawnActor> last, bool sudden);
    void look_at_places(const World& world, const ActorDrawList& bodies, bool sudden);
    void show(s32 level, const StandIn& stand_in);
    float distance(const Vec3i& at) const;  // of the player or the camera, whichever is nearer

    Vec3i player_{}, camera_{};

    std::unordered_map<s32, Known> known_, known_before_;
    std::vector<Extra> leaving_, extras_;
    std::map<std::pair<s32, s32>, StandIn> stand_ins_;  // by Known::placement
};

}  // namespace blasto::view
