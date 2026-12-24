// Triangles of the editor on the graphics card. Unlike view::StaticMesh their corners are not limited to the numbers of
// the file, and they can be drawn in one colour or as lines.
#pragma once

#include "render/mesh3d/mesh3d.h"
#include "view/scene.h"

#include <array>
#include <vector>

namespace blasto::editor {

struct MeshPolygon {
    std::array<view::Vec3, 3> corners;         // as polygons have them: the cross product points into the solid
    std::array<std::array<float, 2>, 3> uv{};  // texels
    std::array<view::Color, 3> colours;
    view::Texture texture;
    bool translucent = false;
    bool both_sides = false;
    int layer = 0;
};

struct MeshLook {
    bool lines = false;
    std::array<float, 4> tint{1.f, 1.f, 1.f, 1.f};
    bool fog = false;
    float pull = 0.f;          // Material::depth_pull
    bool see_through = false;  // mixed with what is behind by the tint's fourth
    bool in_front = false;
    bool both_sides = false;
};

class PolygonMesh {
public:
    explicit PolygonMesh(sh::mesh3d::Renderer& meshes) : meshes_(&meshes) {}
    ~PolygonMesh() { clear(); }
    PolygonMesh(PolygonMesh&& other) noexcept;
    PolygonMesh& operator=(PolygonMesh&& other) noexcept;
    PolygonMesh(const PolygonMesh&) = delete;
    PolygonMesh& operator=(const PolygonMesh&) = delete;

    void set(const std::vector<MeshPolygon>& polygons);
    void clear();
    bool empty() const { return !mesh_; }
    view::Vec3 low() const { return low_; }
    view::Vec3 high() const { return high_; }

    void draw(view::Scene& scene, const sh::gfx::Mat4& place, const MeshLook& look = {}) const;

private:
    struct Range {
        std::uint32_t first = 0, count = 0;
        view::Texture texture;
        bool translucent = false, both_sides = false;
        int layer = 0;
    };
    sh::mesh3d::Renderer* meshes_;
    sh::mesh3d::MeshId mesh_;
    std::vector<Range> ranges_;
    std::uint32_t indices_ = 0;
    view::Vec3 low_{}, high_{};
};

}  // namespace blasto::editor
