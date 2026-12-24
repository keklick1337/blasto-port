#include "view/level_mesh.h"

#include "render/mesh3d/mesh3d.h"

#include <algorithm>
#include <cmath>

namespace blasto::view {

sh::mesh3d::Fog DrawDistance::fog() const {
    sh::mesh3d::Fog fog = sh::mesh3d::Fog::between(fog_start, fog_start + fog_length,
                                                   {static_cast<float>(background.r) / 255.f, static_cast<float>(background.g) / 255.f,
                                                    static_cast<float>(background.b) / 255.f});
    // The original works the fog out at the corners. With its big triangles and short range that shows as pale wedges;
    // from pixel to pixel it is the same at every corner and smooth between them.
    fog.per_vertex = false;
    fog.under_texture = true;
    return fog;
}

sh::mesh3d::FarFade DrawDistance::far_fade(const Vec3& eye) const {
    sh::mesh3d::FarFade f;
    if (!fade) return f;
    // All of it lies in full fog, so what fades is only a dark shape.
    f.end = limit;
    f.begin = std::clamp(limit * 0.7f, std::min(fog_start + fog_length, limit * 0.95f), limit * 0.95f);
    f.height_end = height;
    f.height_begin = height * 0.8f;
    f.eye = eye;
    f.behind = {static_cast<float>(background.r) / 255.f, static_cast<float>(background.g) / 255.f,
                static_cast<float>(background.b) / 255.f};
    return f;
}

LevelMesh::LevelMesh(sh::mesh3d::Renderer& meshes, TextureStore& textures, const fmt::Level& level, std::string name)
    : level_(level) {
    textures_.resize(level.texture_names.size());
    std::vector<bool> used(textures_.size());
    const auto mark = [&](const std::vector<fmt::StaticPolygon>& polygons) {
        for (const fmt::StaticPolygon& p : polygons)
            if (p.texture >= 0 && static_cast<std::size_t>(p.texture) < used.size()) used[static_cast<std::size_t>(p.texture)] = true;
    };
    for (const fmt::LevelCell& c : level.cells) mark(c.polygons);
    for (const fmt::LevelObject& o : level.objects)
        if (o.model.uses_level_textures) mark(o.model.polygons);
    for (std::size_t i = 0; i < textures_.size(); ++i)
        if (used[i]) textures_[i] = textures.level_texture(name, level.texture_names[i]);
    cells_.reserve(level.cells.size());
    for (const fmt::LevelCell& c : level.cells) {
        StaticMesh mesh(meshes, c.polygons, [this](int index) { return texture(index); }, true);
        if (mesh.empty()) continue;
        Cell& cell = cells_.emplace_back(Cell{&c, std::move(mesh), {static_cast<float>(c.origin_x), 0.f, static_cast<float>(c.origin_z)}, {}});
        for (const fmt::StaticPolygon& p : c.polygons) {
            // The normals point into the ground: at least 1/4 down. 4096 = 1.
            if (!p.visible || p.translucent || p.collision_normal().y < 1024) continue;
            const DynamicPolygon d = dynamic_polygon(p);
            cell.floors.push_back({d.corners[0] + cell.origin, d.corners[1] + cell.origin, d.corners[2] + cell.origin});
        }
    }
}

void LevelMesh::floors(const Vec3& low, const Vec3& high,
                       const std::function<void(const std::array<Vec3, 3>&)>& found) const {
    for (const Cell& cell : cells_) {
        const Vec3 a = cell.origin + cell.mesh.low(), b = cell.origin + cell.mesh.high();
        if (a.x > high.x || b.x < low.x || a.z > high.z || b.z < low.z || a.y > high.y || b.y < low.y) continue;
        for (const std::array<Vec3, 3>& t : cell.floors) {
            const auto outside = [&t](float Vec3::*axis, float from, float to) {
                return (t[0].*axis < from && t[1].*axis < from && t[2].*axis < from) ||
                       (t[0].*axis > to && t[1].*axis > to && t[2].*axis > to);
            };
            if (!outside(&Vec3::x, low.x, high.x) && !outside(&Vec3::z, low.z, high.z) && !outside(&Vec3::y, low.y, high.y))
                found(t);
        }
    }
}

void LevelMesh::draw(Scene& scene, const Vec3& offset, const DrawDistance& distance, const PolygonState& state,
                     float presence) {
    cells_drawn_ = 0;
    const Vec3 eye = scene.camera().pos + offset;  // in level space
    const float width = static_cast<float>(level_.cell_width), depth = static_cast<float>(level_.cell_depth);
    const float top = eye.y - distance.height, bottom = eye.y + distance.height;
    for (const Cell& cell : cells_) {
        const fmt::LevelCell& source = *cell.source;
        if (distance.fade) {
            // All that is not faded away: what of the cell comes nearest decides.
            const Vec3 low = cell.origin + cell.mesh.low() - eye, high = cell.origin + cell.mesh.high() - eye;
            const float dx = std::max({low.x, -high.x, 0.f}), dz = std::max({low.z, -high.z, 0.f});
            if (dx * dx + dz * dz >= distance.limit * distance.limit) continue;
        } else {
            // [8006B7A0] The centre of the cell decides.
            const float dx = static_cast<float>(level_.origin.x + source.column * level_.cell_width) + width * 0.5f - eye.x;
            const float dz = static_cast<float>(level_.origin.z + source.row * level_.cell_depth) + depth * 0.5f - eye.z;
            if (dx * dx + dz * dz > distance.limit * distance.limit) continue;
            if (std::abs(dx) >= distance.fog_start + width + 1024.f || std::abs(dz) >= distance.fog_start + depth + 2024.f) continue;
        }
        if (!in_view(scene, cell.origin + cell.mesh.low() - offset, cell.origin + cell.mesh.high() - offset)) continue;
        ++cells_drawn_;
        const sh::gfx::Mat4 model = sh::gfx::translation(cell.origin - offset);
        const MeshStyle style{.presence = presence, .top = top, .bottom = bottom, .whole = distance.fade};
        cell.mesh.draw(scene, model, style);
        for (const fmt::StaticPolygon* p : cell.mesh.effects()) {
            const auto [least, most] = std::minmax({p->vertices[0].y, p->vertices[1].y, p->vertices[2].y});
            const auto from = static_cast<float>(distance.fade ? most : p->vertices[0].y);
            const auto to = static_cast<float>(distance.fade ? least : p->vertices[0].y);
            if (from < top || to > bottom) continue;
            DynamicPolygon d = dynamic_polygon(*p);
            if (state) state(source.column, source.row, *p, d);
            batch_.add(d, texture(p->texture), p->depth_layer);
        }
        batch_.draw(scene, model, style);
    }
}

}  // namespace blasto::view
