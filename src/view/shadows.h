// Shadows on the ground: a picture laid over the floor polygons of the levels, whatever their slope, and the outline of
// a player from above as such a picture.
#pragma once

#include "view/level_mesh.h"

#include <span>
#include <vector>

namespace sh::frame {
class Renderer;
}

namespace blasto::view {

// A rectangle over the ground: u goes along `right`, v against `forward`.
struct GroundPatch {
    Vec3 center;                 // on the floor
    Vec3 right{1.f, 0.f, 0.f};   // directions on the ground, of length 1
    Vec3 forward{0.f, 0.f, 1.f};
    float half_width = 0.f, half_depth = 0.f;
};

class Shadows {
public:
    explicit Shadows(sh::frame::Renderer& renderer) : renderer_(renderer) {}
    ~Shadows();
    Shadows(const Shadows&) = delete;
    Shadows& operator=(const Shadows&) = delete;

    // The levels the patches of this frame may lie on; `offset`: world = level - offset.
    void begin();
    void add_level(const LevelMesh& level, Vec3 offset) { levels_.push_back({&level, offset}); }

    // Without a floor of a level under its centre (a lift, a bridge that moves) the patch is a flat rectangle.
    void draw_patch(Scene& scene, const GroundPatch& patch, const Texture& texture, Color color, Blend blend);

    // [8004E4F4] The outline of a body: `corners` are its triangles in the world, `body` its place, `floor_y` the floor
    // below it. As the original does it, the body is flattened along the camera's down: what is further away on the
    // screen lies further back.
    void draw_outline(Scene& scene, std::span<const Vec3> corners, Vec3 body, float floor_y);

private:
    struct Ground {
        const LevelMesh* level;
        Vec3 offset;
    };
    sh::frame::Renderer& renderer_;
    std::vector<Ground> levels_;
    std::vector<std::uint32_t> views_;  // sh::frame::ViewId, one for each outline of a frame
    std::size_t used_ = 0;
    std::vector<sh::mesh3d::Vertex> vertices_;
};

}  // namespace blasto::view
