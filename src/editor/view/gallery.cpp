#include "editor/view/gallery.h"

#include "render/gfx/math.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::editor {
namespace {

view::Color lit(fmt::Rgb8 c, const Vec3d& facing) {
    // One lamp over the left shoulder, so that shapes can be told.
    const double light = 0.72 + 0.42 * std::max(0.0, dot(facing, unit({-0.45, -0.8, -0.55})));
    const auto byte = [light](std::uint8_t v) { return static_cast<std::uint8_t>(std::min(255.0, v * light)); };
    return {byte(c.r), byte(c.g), byte(c.b)};
}

}  // namespace

const Gallery::Model* Gallery::find(const std::string& name) {
    auto it = models_.find(name);
    if (it == models_.end()) it = models_.emplace(name, make(name)).first;
    return it->second ? &*it->second : nullptr;
}

std::optional<Gallery::Model> Gallery::make(const std::string& name) {
    std::vector<MeshPolygon> polygons;
    const std::string key = [&] {
        std::string upper = name;
        for (char& c : upper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return upper;
    }();
    if (const fmt::SkinModel* skin = knowledge_.skin(name)) {
        const Character* character = knowledge_.character(name);
        const std::int32_t frame = character != nullptr && character->frame < skin->frame_count ? character->frame : 0;
        if (skin->frame_count <= 0) return std::nullopt;
        const auto bones = fmt::pose(*skin, frame, frame, 0);
        std::vector<view::Vec3> at(skin->vertices.size());
        for (std::size_t i = 0; i < at.size(); ++i) {
            const fmt::SkinVertex& v = skin->vertices[i];
            const fmt::BoneTransform& t = bones[v.bone];
            const auto row = [&](std::size_t r) {
                return t.rotation[r][0] * static_cast<float>(v.position.x) +
                       t.rotation[r][1] * static_cast<float>(v.position.y) +
                       t.rotation[r][2] * static_cast<float>(v.position.z) + t.translation[r];
            };
            at[i] = {row(0), row(1), row(2)};
        }
        for (const fmt::SkinPolygon& p : skin->polygons) {
            MeshPolygon m;
            for (std::size_t c = 0; c < 3; ++c) {
                m.corners[c] = at[p.vertices[c]];
                m.uv[c] = {static_cast<float>(p.uv[c].u), static_cast<float>(p.uv[c].v)};
            }
            const auto wide = [](const view::Vec3& v) { return Vec3d{v.x, v.y, v.z}; };
            const Vec3d out =
                unit(cross(wide(m.corners[1]) - wide(m.corners[0]), wide(m.corners[2]) - wide(m.corners[0]))) * -1.0;
            m.colours.fill(lit(p.colour, out));
            if (p.type == fmt::SkinPolygonType::TexturedGouraud) m.texture = drawer_.model_texture(key, p.texture);
            if (p.type == fmt::SkinPolygonType::Environment) {
                m.texture = textures_.find("ENVIRO");
                m.uv = {{{8.f, 8.f}, {24.f, 8.f}, {16.f, 24.f}}};
            }
            m.translucent = p.translucent;
            polygons.push_back(m);
        }
    } else if (const fmt::StaticModel* rigid = knowledge_.rigid(name)) {
        for (const fmt::StaticPolygon& p : rigid->polygons) {
            if (!p.visible) continue;
            const view::DynamicPolygon d = view::dynamic_polygon(p);
            polygons.push_back({d.corners, d.uv, d.colors, drawer_.model_texture(key, p.texture), d.translucent,
                                d.both_sides, p.depth_layer});
        }
    }
    if (polygons.empty()) return std::nullopt;
    Model model{PolygonMesh(meshes_), {}, {}};
    model.mesh.set(polygons);
    for (const MeshPolygon& p : polygons) {
        auto& t = model.triangles.emplace_back();
        for (std::size_t c = 0; c < 3; ++c) {
            t[c] = {p.corners[c].x, p.corners[c].y, p.corners[c].z};
            model.bounds.add(t[c]);
        }
    }
    return model;
}

sh::gfx::Mat4 Gallery::place(const Vec3i& at, std::int32_t yaw) {
    return sh::gfx::translation({static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)}) *
           sh::gfx::rotation_y(static_cast<float>(yaw) * std::numbers::pi_v<float> / 2048.f);
}

std::optional<double> Gallery::hit(const Model& model, const Vec3i& at, std::int32_t yaw, const Ray& ray) {
    // Into the space of the model.
    const Matrix3 back = turn_about(1, -yaw * 360.0 / 4096.0);
    const Vec3d origin = back * (ray.origin - to_double(at)), direction = back * ray.direction;
    const Vec3d middle = model.bounds.middle();
    const double radius = length(model.bounds.size()) * 0.5, along = dot(middle - origin, direction);
    if (length(origin + direction * along - middle) > radius) return std::nullopt;
    std::optional<double> nearest;
    for (const auto& t : model.triangles)
        if (const auto hit = ray_triangle(origin, direction, t, true); hit && (!nearest || *hit < *nearest))
            nearest = hit;
    return nearest;
}

}  // namespace blasto::editor
