#include "view/static_mesh.h"

#include "render/mesh3d/mesh3d.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>
#include <utility>

namespace blasto::view {

namespace mesh3d = sh::mesh3d;

namespace {

mesh3d::Vertex vertex_of(const DynamicPolygon& p, std::size_t corner, const Texture& texture) {
    mesh3d::Vertex v;
    v.x = p.corners[corner].x, v.y = p.corners[corner].y, v.z = p.corners[corner].z;
    if (texture) {
        // The console takes the texel at the whole number; its middle keeps a filter inside the picture.
        v.u = (p.uv[corner][0] + 0.5f) / static_cast<float>(texture.width);
        v.v = (p.uv[corner][1] + 0.5f) / static_cast<float>(texture.height);
    }
    if (p.translucent && !texture)
        v.normal = mesh3d::pack_normal(sh::gfx::cross(p.corners[1] - p.corners[0], p.corners[2] - p.corners[0]));
    v.rgba = {p.colors[corner].r, p.colors[corner].g, p.colors[corner].b, 255};
    return v;
}

mesh3d::Material material_of(const Texture& texture, bool translucent, bool both_sides, int layer, const MeshStyle& style) {
    mesh3d::Material m;
    m.texture = texture.id;
    m.color_scale = texture ? mesh3d::ColorScale::Half128 : mesh3d::ColorScale::Full255;
    m.blend = translucent ? Blend::Add : Blend::Opaque;
    m.texel_blend = static_cast<bool>(texture);
    m.depth_pull = -kLayerPull * static_cast<float>(layer) + style.depth_pull;
    m.cull = both_sides ? sh::rhi::CullMode::None : sh::rhi::CullMode::Back;
    m.fog = style.fog;
    m.sway = style.sway;
    m.presence = style.presence;
    m.far_fade = style.far_fade;
    if (style.opacity < 1.f) make_translucent(m, style.opacity);
    if (style.in_front) m.layer = mesh3d::Layer::Front;
    return m;
}

// All layers of a glass body add up on the console: walls seen through walls draw hard edges all over what stands inside.
// Here all of them are drawn faintly, and the nearest, which the depth picks out, with the rest of its light.
constexpr float kBehindPane = 0.4f;

template <class Draw>
void draw_in_layers(const mesh3d::Material& m, bool pane, Draw&& draw) {
    if (!pane) return draw(m);
    const auto with_light = [&](float light, bool depth) {
        mesh3d::Material part = m;
        for (int i = 0; i < 3; ++i) part.tint[i] *= light;
        part.depth_write = depth;
        part.glass = 1.f;
        draw(part);
    };
    with_light(kBehindPane, false);
    with_light(0.f, true);
    with_light(1.f - kBehindPane, false);
}

// Corners in the order that faces the camera counter-clockwise on a screen with y up.
constexpr std::array<std::size_t, 3> kWinding = {0, 2, 1};

}  // namespace

void make_translucent(mesh3d::Material& m, float opacity) {
    m.tint[3] *= opacity;
    if (m.blend != Blend::Opaque) return;
    m.blend = Blend::Alpha;
    m.depth_write = true;  // or its own back would show through it
}

Glass glass_of(const DynamicPolygon& p, const Texture& texture) {
    if (!p.translucent || texture) return Glass::No;
    const auto unseen = [](const Color& c) { return std::max({c.r, c.g, c.b}) <= 12; };
    return std::ranges::all_of(p.colors, unseen) ? Glass::Unseen : Glass::Pane;
}

DynamicPolygon dynamic_polygon(const fmt::StaticPolygon& p) {
    DynamicPolygon out;
    for (std::size_t i = 0; i < 3; ++i) {
        out.corners[i] = {static_cast<float>(p.vertices[i].x), static_cast<float>(p.vertices[i].y),
                          static_cast<float>(p.vertices[i].z)};
        out.uv[i] = {static_cast<float>(p.uv[i].u), static_cast<float>(p.uv[i].v)};
        out.colors[i] = {p.colours[i].r, p.colours[i].g, p.colours[i].b};
    }
    out.translucent = p.translucent;
    out.visible = p.visible;
    out.both_sides = p.type == fmt::PolygonType::Water;
    return out;
}

bool in_view(const Scene& scene, const Vec3& low, const Vec3& high) {
    // Outside when all eight corners are outside of the same side of the picture.
    const float half_x = 256.f - scene.canvas_left(), h = scene.camera().projection;
    int left = 0, right = 0, above = 0, below = 0, behind = 0;
    for (int i = 0; i < 8; ++i) {
        const Vec3 e = scene.to_eye({(i & 1) ? high.x : low.x, (i & 2) ? high.y : low.y, (i & 4) ? high.z : low.z});
        const float x = e.x * h, y = e.y * h;
        left += x < -half_x * e.z;
        right += x > half_x * e.z;
        above += y < -120.f * e.z;
        below += y > 120.f * e.z;
        behind += e.z < 0.f;
    }
    return left < 8 && right < 8 && above < 8 && below < 8 && behind < 8;
}

void DynamicBatch::add(const DynamicPolygon& polygon, Texture texture, int depth_layer) {
    if (!polygon.visible) return;
    const Glass glass = glass_of(polygon, texture);
    auto it = std::find_if(groups_.begin(), groups_.end(), [&](const Group& g) {
        return g.texture.id == texture.id && g.translucent == polygon.translucent &&
               g.both_sides == polygon.both_sides && g.layer == depth_layer && g.glass == glass;
    });
    if (it == groups_.end()) {
        groups_.push_back({texture, polygon.translucent, polygon.both_sides, depth_layer, glass, {}});
        it = groups_.end() - 1;
    }
    for (const std::size_t c : kWinding) it->vertices.push_back(vertex_of(polygon, c, texture));
}

void DynamicBatch::draw(Scene& scene, const sh::gfx::Mat4& model, const MeshStyle& style) {
    for (Group& g : groups_) {
        if (g.vertices.empty()) continue;
        const mesh3d::Material m = material_of(g.texture, g.translucent, g.both_sides, g.layer, style);
        draw_in_layers(m, style.clear_glass && g.glass == Glass::Pane,
                       [&](const mesh3d::Material& part) { scene.meshes().add_dynamic(g.vertices, part, model); });
        g.vertices.clear();
    }
    // The materials of a place stay the same from frame to frame; only a long list is not worth its search.
    if (groups_.size() > 64) groups_.clear();
}

StaticMesh::StaticMesh(mesh3d::Renderer& meshes, const std::vector<fmt::StaticPolygon>& source, const TextureOf& texture,
                       bool keep_effects)
    : meshes_(meshes) {
    using Key = std::tuple<bool, bool, std::uint32_t, int, Glass>;
    std::map<Key, std::vector<const fmt::StaticPolygon*>> groups;
    for (const fmt::StaticPolygon& p : source) {
        if (!p.visible) continue;
        for (const fmt::Vec3s& v : p.vertices) {
            const auto x = static_cast<float>(v.x), y = static_cast<float>(v.y), z = static_cast<float>(v.z);
            low_ = {std::min(low_.x, x), std::min(low_.y, y), std::min(low_.z, z)};
            high_ = {std::max(high_.x, x), std::max(high_.y, y), std::max(high_.z, z)};
        }
        if (keep_effects && p.effect() != 0) effects_.push_back(&p);
        else {
            const Texture picture = texture(p.texture);
            groups[{p.translucent, p.type == fmt::PolygonType::Water, picture.id.value, p.depth_layer,
                    glass_of(dynamic_polygon(p), picture)}]
                .push_back(&p);
        }
    }
    std::vector<mesh3d::Vertex> vertices;
    std::vector<std::uint32_t> indices;
    for (auto& [key, polygons] : groups) {
        Range r;
        r.first = static_cast<std::uint32_t>(indices.size());
        r.texture = texture(polygons.front()->texture);
        r.translucent = std::get<0>(key);
        r.both_sides = std::get<1>(key);
        r.layer = std::get<3>(key);
        r.glass = std::get<4>(key);
        std::stable_sort(polygons.begin(), polygons.end(), [](const fmt::StaticPolygon* a, const fmt::StaticPolygon* b) {
            return a->vertices[0].y < b->vertices[0].y;
        });
        for (const fmt::StaticPolygon* p : polygons) {
            const DynamicPolygon d = dynamic_polygon(*p);
            for (const std::size_t c : kWinding) {
                indices.push_back(static_cast<std::uint32_t>(vertices.size()));
                vertices.push_back(vertex_of(d, c, r.texture));
            }
            r.heights.push_back(d.corners[0].y);
            r.reach = std::max({r.reach, std::abs(d.corners[1].y - d.corners[0].y), std::abs(d.corners[2].y - d.corners[0].y)});
        }
        ranges_.push_back(std::move(r));
    }
    if (!vertices.empty()) mesh_ = meshes_.create_mesh(vertices, indices);
}

StaticMesh::~StaticMesh() {
    if (mesh_) meshes_.destroy_mesh(mesh_);
}

StaticMesh::StaticMesh(StaticMesh&& o) noexcept
    : meshes_(o.meshes_), mesh_(std::exchange(o.mesh_, {})), ranges_(std::move(o.ranges_)), effects_(std::move(o.effects_)),
      low_(o.low_), high_(o.high_) {}

void StaticMesh::draw(Scene& scene, const sh::gfx::Mat4& model, const MeshStyle& style) const {
    for (const Range& r : ranges_) {
        const float reach = style.whole ? r.reach : 0.f;
        const auto from = std::lower_bound(r.heights.begin(), r.heights.end(), style.top - reach);
        const auto to = std::upper_bound(from, r.heights.end(), style.bottom + reach);
        if (from == to) continue;
        const mesh3d::Material m = material_of(r.texture, r.translucent, r.both_sides, r.layer, style);
        draw_in_layers(m, style.clear_glass && r.glass == Glass::Pane, [&](const mesh3d::Material& part) {
            scene.meshes().add(mesh_, model, part, r.first + static_cast<std::uint32_t>(from - r.heights.begin()) * 3,
                               static_cast<std::uint32_t>(to - from) * 3);
        });
    }
}

}  // namespace blasto::view
