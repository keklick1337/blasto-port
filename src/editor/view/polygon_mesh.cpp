#include "editor/view/polygon_mesh.h"

#include "view/static_mesh.h"

#include <algorithm>
#include <map>
#include <tuple>
#include <utility>

namespace blasto::editor {

namespace mesh3d = sh::mesh3d;

PolygonMesh::PolygonMesh(PolygonMesh&& o) noexcept
    : meshes_(o.meshes_),
      mesh_(std::exchange(o.mesh_, {})),
      ranges_(std::move(o.ranges_)),
      indices_(o.indices_),
      low_(o.low_),
      high_(o.high_) {}

PolygonMesh& PolygonMesh::operator=(PolygonMesh&& o) noexcept {
    if (this == &o) return *this;
    clear();
    meshes_ = o.meshes_;
    mesh_ = std::exchange(o.mesh_, {});
    ranges_ = std::move(o.ranges_);
    indices_ = o.indices_;
    low_ = o.low_, high_ = o.high_;
    return *this;
}

void PolygonMesh::clear() {
    if (mesh_) meshes_->destroy_mesh(mesh_);
    mesh_ = {};
    ranges_.clear();
    indices_ = 0;
}

void PolygonMesh::set(const std::vector<MeshPolygon>& polygons) {
    clear();
    if (polygons.empty()) return;
    using Key = std::tuple<bool, bool, std::uint32_t, int>;
    std::map<Key, std::vector<const MeshPolygon*>> groups;
    for (const MeshPolygon& p : polygons)
        groups[{p.translucent, p.both_sides, p.texture.id.value, p.layer}].push_back(&p);
    std::vector<mesh3d::Vertex> vertices;
    std::vector<std::uint32_t> indices;
    vertices.reserve(polygons.size() * 3);
    indices.reserve(polygons.size() * 3);
    low_ = high_ = polygons.front().corners[0];
    for (const auto& [key, list] : groups) {
        Range r;
        r.first = static_cast<std::uint32_t>(indices.size());
        r.texture = list.front()->texture;
        r.translucent = std::get<0>(key), r.both_sides = std::get<1>(key), r.layer = std::get<3>(key);
        for (const MeshPolygon* p : list) {
            for (const std::size_t c : {0u, 2u, 1u}) {  // counter-clockwise on a screen with y up
                mesh3d::Vertex v;
                v.x = p->corners[c].x, v.y = p->corners[c].y, v.z = p->corners[c].z;
                if (r.texture) {
                    v.u = (p->uv[c][0] + 0.5f) / static_cast<float>(std::max<int>(r.texture.width, 1));
                    v.v = (p->uv[c][1] + 0.5f) / static_cast<float>(std::max<int>(r.texture.height, 1));
                }
                v.rgba = {p->colours[c].r, p->colours[c].g, p->colours[c].b, 255};
                indices.push_back(static_cast<std::uint32_t>(vertices.size()));
                vertices.push_back(v);
                low_ = {std::min(low_.x, v.x), std::min(low_.y, v.y), std::min(low_.z, v.z)};
                high_ = {std::max(high_.x, v.x), std::max(high_.y, v.y), std::max(high_.z, v.z)};
            }
        }
        r.count = static_cast<std::uint32_t>(indices.size()) - r.first;
        ranges_.push_back(r);
    }
    indices_ = static_cast<std::uint32_t>(indices.size());
    mesh_ = meshes_->create_mesh(vertices, indices);
}

void PolygonMesh::draw(view::Scene& scene, const sh::gfx::Mat4& place, const MeshLook& look) const {
    if (!mesh_) return;
    mesh3d::Material m;
    m.tint = look.tint;
    m.fog = look.fog;
    m.sway = false;
    if (look.in_front) m.layer = mesh3d::Layer::Front;
    if (look.lines) {
        m.wireframe = true;
        m.color_scale = mesh3d::ColorScale::Full255;
        m.depth_pull = look.pull;
        m.blend = look.tint[3] < 1.f ? view::Blend::Alpha : view::Blend::Opaque;
        scene.meshes().add(mesh_, place, m, 0, indices_);
        return;
    }
    for (const Range& r : ranges_) {
        m.texture = r.texture.id;
        m.color_scale = r.texture ? mesh3d::ColorScale::Half128 : mesh3d::ColorScale::Full255;
        m.blend = look.see_through ? view::Blend::Alpha : r.translucent ? view::Blend::Add : view::Blend::Opaque;
        m.texel_blend = static_cast<bool>(r.texture) && !look.see_through;
        m.depth_pull = look.pull - view::kLayerPull * static_cast<float>(r.layer);
        m.cull = r.both_sides || look.both_sides ? sh::rhi::CullMode::None : sh::rhi::CullMode::Back;
        scene.meshes().add(mesh_, place, m, r.first, r.count);
    }
}

}  // namespace blasto::editor
