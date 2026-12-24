// The triangles of levels and rigid models (fmt::StaticPolygon) on the graphics card, and those that change by the frame.
#pragma once

#include "formats/blasto/static_polygon.h"
#include "view/scene.h"

#include <functional>
#include <vector>

namespace sh::mesh3d {
class Renderer;
}

namespace blasto::view {

// How far a depth layer (StaticPolygon::depth_layer) moves a polygon back, as a share of its depth. The original moves it
// by 128 units; this is only enough to keep coplanar polygons apart, so nothing shows through that should not.
inline constexpr float kLayerPull = 0.004f;

// One polygon's corners with its texture coordinates and colours as the scripts have left them. Texture coordinates may
// lie outside of the picture: it repeats.
struct DynamicPolygon {
    std::array<Vec3, 3> corners;             // in the space of the cell or model
    std::array<std::array<float, 2>, 3> uv;  // texels
    std::array<Color, 3> colors;
    bool translucent = false;
    bool visible = true;
    bool both_sides = false;  // water: seen from below too
};

DynamicPolygon dynamic_polygon(const fmt::StaticPolygon& polygon);

struct MeshStyle {
    bool fog = true, sway = true;
    bool in_front = false;                 // over everything of the world, however near that is
    float depth_pull = 0.f;                // Material::depth_pull
    float opacity = 1.f;                   // below 1 what stands behind shows through
    float presence = 1.f;                  // Material::presence
    bool far_fade = true;                  // Material::far_fade
    float top = -1e9f, bottom = 1e9f;      // only polygons whose first corner has a y between them (not in batches)
    bool whole = false;                    // any corner instead of the first
    bool clear_glass = false;              // bare translucent polygons as panes: what lies behind the nearest is faint
};

// An opaque draw becomes one that what stands behind shows through.
void make_translucent(sh::mesh3d::Material& material, float opacity);

// Translucent polygons without a picture may be panes of glass. One that adds next to no light is there to be bumped
// into, and must not hide the others.
enum class Glass : std::uint8_t { No, Pane, Unseen };
Glass glass_of(const DynamicPolygon& polygon, const Texture& texture);

using TextureOf = std::function<Texture(int index)>;

// Collects the triangles of one place for a picture, by material.
class DynamicBatch {
public:
    void add(const DynamicPolygon& polygon, Texture texture, int depth_layer);
    void draw(Scene& scene, const sh::gfx::Mat4& model, const MeshStyle& style = {});

private:
    struct Group {
        Texture texture;
        bool translucent, both_sides;
        int layer;
        Glass glass;
        std::vector<sh::mesh3d::Vertex> vertices;
    };
    std::vector<Group> groups_;
};

class StaticMesh {
public:
    // Leaves out invisible polygons, and with `keep_effects` those of an effect script: effects() has them.
    StaticMesh(sh::mesh3d::Renderer& meshes, const std::vector<fmt::StaticPolygon>& polygons, const TextureOf& texture,
               bool keep_effects);
    ~StaticMesh();
    StaticMesh(StaticMesh&& other) noexcept;
    StaticMesh(const StaticMesh&) = delete;
    StaticMesh& operator=(const StaticMesh&) = delete;
    StaticMesh& operator=(StaticMesh&&) = delete;

    bool empty() const { return !mesh_ && effects_.empty(); }
    const std::vector<const fmt::StaticPolygon*>& effects() const { return effects_; }
    Vec3 low() const { return low_; }  // bounds of everything visible
    Vec3 high() const { return high_; }

    void draw(Scene& scene, const sh::gfx::Mat4& model, const MeshStyle& style = {}) const;

private:
    struct Range {
        std::uint32_t first = 0;
        std::vector<float> heights;  // of the first corners, ascending; three indices each
        float reach = 0.f;           // how much higher or lower than the first the other corners are at most
        Texture texture;
        bool translucent = false, both_sides = false;
        int layer = 0;
        Glass glass = Glass::No;
    };
    sh::mesh3d::Renderer& meshes_;
    sh::mesh3d::MeshId mesh_;
    std::vector<Range> ranges_;
    std::vector<const fmt::StaticPolygon*> effects_;
    Vec3 low_{1e9f, 1e9f, 1e9f}, high_{-1e9f, -1e9f, -1e9f};
};

// Whether a box in world space can be seen.
bool in_view(const Scene& scene, const Vec3& low, const Vec3& high);

}  // namespace blasto::view
