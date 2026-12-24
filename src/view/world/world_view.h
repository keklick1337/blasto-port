// The place and the bodies: sky, horizon, levels with what scripts change in them, actors and their shadows.
#pragma once

#include "game/actors/actors.h"
#include "game/actors/draw_state.h"
#include "game/level/parts.h"
#include "view/level_mesh.h"
#include "view/model_mesh.h"
#include "view/shadows.h"
#include "view/sky.h"
#include "view/view_part.h"
#include "view/world/presence.h"

#include <array>
#include <map>
#include <memory>
#include <unordered_map>
#include <vector>

namespace blasto {
struct LevelGeometry;
}

namespace blasto::view {

// Three coordinates in a texture of `size` texels between two ticks: those of a texture that scrolls move, another picture
// of the same texture is there at once.
std::array<float, 3> texture_between(const std::array<float, 3>& before, const std::array<float, 3>& now, float size,
                                     float alpha);

class WorldView final : public ViewPart {
public:
    explicit WorldView(const ViewServices& services);
    ~WorldView() override;

    // The player whose screen this is.
    void set_player(int slot) { slot_ = slot; }
    // The bodies of the last tick, for what hangs on them. Up to date when the parts after this one get their tick().
    const ActorDrawList& actors() const { return actors_; }
    // Which of them are only partly there.
    const Presence& presence() const { return presence_; }

    void reset() override;
    void tick(const World& world) override;
    void draw(const World& world, Scene& scene) override;

private:
    struct DrawnLevel {
        int id = -1;
        EntityRef self{};
        Vec3 offset;
        float height = 0.f;  // the level's own limit up and down, 0: none
        bool visible = false;
        std::shared_ptr<const LevelGeometry> geometry;
        Share share;
    };
    // A polygon that belongs to a script, by polygon_key().
    using Polygons = std::unordered_map<std::uint64_t, PartPolygon>;
    struct Moment {
        Surroundings around;
        std::vector<DrawnLevel> levels;
        Polygons polygons;
        std::unordered_map<s32, OwnMesh> meshes;  // of the actors that have one, by EntityRef::id
    };
    struct LoadedLevel {
        std::shared_ptr<const LevelGeometry> geometry;
        std::unique_ptr<LevelMesh> mesh;
    };

    static std::uint64_t polygon_key(EntityRef owner, s32 cell, s32 polygon);
    bool polygon_state(std::uint64_t key, float alpha, DynamicPolygon& out, const Texture& texture) const;
    Surroundings surroundings(float alpha) const;
    LoadedLevel& load(const DrawnLevel& level);
    void soften(const World& world, std::span<const DrawnActor> last);
    void draw_actor(Scene& scene, const DrawnActor& actor, float alpha, float opacity, bool far_fade = false);
    void draw_skin(Scene& scene, const DrawnActor& actor, float alpha, float opacity);
    void draw_rigid(Scene& scene, const DrawnActor& actor, float alpha, float opacity, bool far_fade);

    ViewServices services_;
    Sky sky_;
    ModelDrawer models_;
    Shadows shadows_;
    ActorDrawList actors_;
    Presence presence_;
    std::vector<DrawnLevel> leaving_;  // no longer visible, but still fading
    Vec3 player_, camera_;             // of the last tick
    std::map<int, LoadedLevel> levels_;  // by level number
    int slot_ = 0;
    bool fresh_ = true;
    Moment before_, now_;
    std::vector<Vec3> positions_;
};

}  // namespace blasto::view
