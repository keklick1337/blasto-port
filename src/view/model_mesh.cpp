#include "view/model_mesh.h"

#include "render/mesh3d/mesh3d.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <numbers>
#include <tuple>

namespace blasto::view {

namespace mesh3d = sh::mesh3d;

namespace {

constexpr std::array<std::size_t, 3> kWinding = {0, 2, 1};

float as_pull(float bias, float depth) { return depth > 1.f ? bias / depth : 0.f; }

// The light of a corner, by channel.  // [8003E160, 8007CC2C]
std::array<float, 3> light_of(const SkinLight& light, const fmt::Vec3s& normal) {
    constexpr float kAmbient = 100.f * 16.f / 4096.f;
    std::array<float, 3> sum{kAmbient, kAmbient, kAmbient};
    for (std::size_t i = 0; i < 3; ++i) {
        const auto& d = light.direction[i];
        const float dot = (d[0] * static_cast<float>(normal.x) + d[1] * static_cast<float>(normal.y) +
                           d[2] * static_cast<float>(normal.z)) / 4096.f;
        const float share = std::clamp(dot, 0.f, 32767.f) / (4096.f * 4096.f);
        for (std::size_t c = 0; c < 3; ++c) sum[c] += light.color[i][c] * share;
    }
    return sum;
}

std::uint8_t byte(float v) { return static_cast<std::uint8_t>(std::clamp(v, 0.f, 255.f)); }

}  // namespace

std::vector<DynamicPolygon> part_between(const DynamicPolygon& p, float from, float to) {
    std::vector<DynamicPolygon> parts;
    struct Corner {
        Vec3 pos;
        std::array<float, 2> uv;
        std::array<float, 3> rgb;
    };
    std::array<Corner, 8> now, next;
    std::size_t count = 3;
    for (std::size_t i = 0; i < 3; ++i)
        now[i] = {p.corners[i], p.uv[i],
                  {static_cast<float>(p.colors[i].r), static_cast<float>(p.colors[i].g), static_cast<float>(p.colors[i].b)}};
    for (const auto& [limit, sign] : {std::pair{from, 1.f}, std::pair{to, -1.f}}) {
        std::size_t kept = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const Corner &a = now[i], &b = now[(i + 1) % count];
            const float da = (a.pos.y - limit) * sign, db = (b.pos.y - limit) * sign;
            if (da >= 0.f) next[kept++] = a;
            if ((da >= 0.f) != (db >= 0.f)) {
                const float t = da / (da - db);
                Corner c;
                c.pos = lerp(a.pos, b.pos, t);
                for (std::size_t k = 0; k < 2; ++k) c.uv[k] = lerp(a.uv[k], b.uv[k], t);
                for (std::size_t k = 0; k < 3; ++k) c.rgb[k] = lerp(a.rgb[k], b.rgb[k], t);
                next[kept++] = c;
            }
        }
        std::swap(now, next);
        count = kept;
        if (count < 3) return parts;
    }
    for (std::size_t i = 1; i + 1 < count; ++i) {
        DynamicPolygon out = p;
        std::size_t k = 0;
        for (const std::size_t from_corner : {std::size_t{0}, i, i + 1}) {
            const Corner& c = now[from_corner];
            out.corners[k] = c.pos;
            out.uv[k] = c.uv;
            out.colors[k] = {byte(c.rgb[0]), byte(c.rgb[1]), byte(c.rgb[2])};
            ++k;
        }
        parts.push_back(out);
    }
    return parts;
}

ModelDrawer::ModelDrawer(mesh3d::Renderer& meshes, TextureStore& textures) : meshes_(meshes), textures_(textures) {}
ModelDrawer::~ModelDrawer() = default;

void ModelDrawer::clear() {
    parts_.clear();
    rigid_.clear();
    pictures_.clear();
}

Texture ModelDrawer::model_texture(std::string_view model, int index, std::string_view name) {
    if (index < 0) return {};
    std::vector<std::optional<Texture>>& list = pictures_[std::string(model)];
    if (list.size() <= static_cast<std::size_t>(index)) list.resize(static_cast<std::size_t>(index) + 1);
    std::optional<Texture>& entry = list[static_cast<std::size_t>(index)];
    if (!entry) {
        char number[16];
        std::snprintf(number, sizeof number, "/%02d", index);
        const std::string file = name.empty() ? number : "/" + std::string(name);
        entry = Texture{};
        for (const std::string_view folder : {"LEVEL1/BOF/", "LEVEL1/BLO/", "LEVEL1/PRELOAD/"}) {
            const std::string path = std::string(folder) + std::string(model) + file;
            if (!textures_.has(path)) continue;
            entry = textures_.by_path(path);
            break;
        }
    }
    return *entry;
}

const std::vector<ModelDrawer::Part>& ModelDrawer::parts_of(const fmt::SkinModel& model) {
    const auto [it, fresh] = parts_.try_emplace(&model);
    if (!fresh) return it->second;
    std::map<std::tuple<bool, bool, int>, std::vector<std::uint32_t>> groups;
    for (std::uint32_t i = 0; i < model.polygons.size(); ++i) {
        const fmt::SkinPolygon& p = model.polygons[i];
        const bool textured = p.type == fmt::SkinPolygonType::TexturedGouraud;
        groups[{p.translucent, p.type == fmt::SkinPolygonType::Environment, textured ? p.texture : -1}].push_back(i);
    }
    for (auto& [key, polygons] : groups) {
        Part part;
        part.translucent = std::get<0>(key);
        part.mirrors = std::get<1>(key);
        part.texture = std::get<2>(key);
        if (part.texture >= 0) part.texture_name = model.textures[static_cast<std::size_t>(part.texture)].name;
        part.polygons = std::move(polygons);
        it->second.push_back(std::move(part));
    }
    return it->second;
}

std::vector<Vec3> ModelDrawer::corners_of(const SkinDraw& s) {
    std::vector<Vec3> out;
    if (!s.model || s.positions.size() < s.model->vertices.size()) return out;
    out.reserve(s.model->polygons.size() * 3);
    for (const fmt::SkinPolygon& p : s.model->polygons)
        for (const std::uint16_t v : p.vertices) out.push_back(s.positions[v]);
    return out;
}

void ModelDrawer::draw_skin(Scene& scene, const SkinDraw& s) {
    if (!s.model || s.positions.size() < s.model->vertices.size() || s.positions.empty()) return;
    Vec3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    for (const Vec3& p : s.positions) {
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    if (!in_view(scene, low, high)) return;
    const Texture mirror = textures_.find("ENVIRO");
    const auto mirror_coordinate = [&](const fmt::Vec3s& n, std::size_t row) {
        const auto& m = s.mirror[row];
        const float v =
            (m[0] * static_cast<float>(n.x) + m[1] * static_cast<float>(n.y) + m[2] * static_cast<float>(n.z)) /
            32767.f;
        return std::acos(std::clamp(-v, -1.f, 1.f)) * (128.f / std::numbers::pi_v<float>);
    };
    const float depth = scene.depth({(low.x + high.x) / 2.f, (low.y + high.y) / 2.f, (low.z + high.z) / 2.f});
    constexpr float kBehindWater = 928.f;  // what is on the other side of the surface lies behind it  // [8007CC2C]
    // As in the original the heights are compared on the screen, with that of the surface at the place of the body.
    // [8004FE88]
    const auto surface = s.clipped ? scene.project(s.clip_at) : std::nullopt;
    const bool from_below = scene.camera().pos.y > s.clip_at.y;
    const auto is_beyond = [&](const Vec3& at) {
        const auto on_screen = surface ? scene.project(at) : std::nullopt;
        return on_screen && (on_screen->y >= surface->y) != from_below;
    };
    for (const Part& part : parts_of(*s.model)) {
        const bool mirrors = part.mirrors || s.tinted;
        const Texture texture = mirrors ? mirror : model_texture(s.pictures, part.texture, part.texture_name);
        const float su = texture ? 1.f / static_cast<float>(texture.width) : 0.f;
        const float sv = texture ? 1.f / static_cast<float>(texture.height) : 0.f;
        vertices_.clear();
        beyond_.clear();
        vertices_.reserve(part.polygons.size() * 3);
        for (const std::uint32_t index : part.polygons) {
            const fmt::SkinPolygon& p = s.model->polygons[index];
            const std::array<float, 3> base = {static_cast<float>(p.colour.r), static_cast<float>(p.colour.g),
                                               static_cast<float>(p.colour.b)};
            float du = 0.f, dv = 0.f;
            if (p.uv_group == 1 || p.uv_group == 2) {
                du = static_cast<float>(s.face_offset[(p.uv_group - 1u) * 2u]);
                dv = static_cast<float>(s.face_offset[(p.uv_group - 1u) * 2u + 1u]);
            }
            const bool beyond =
                s.clipped && std::ranges::any_of(p.vertices, [&](auto i) { return is_beyond(s.positions[i]); });
            for (const std::size_t c : kWinding) {
                const Vec3& at = s.positions[p.vertices[c]];
                mesh3d::Vertex v;
                v.x = at.x, v.y = at.y, v.z = at.z;
                if (mirrors) {
                    v.u = mirror_coordinate(p.normals[c], 0) * su;
                    v.v = mirror_coordinate(p.normals[c], 1) * sv;
                } else {
                    v.u = (static_cast<float>(p.uv[c].u) + du + 0.5f) * su;
                    v.v = (static_cast<float>(p.uv[c].v) + dv + 0.5f) * sv;
                }
                if (beyond && is_beyond(at)) {
                    v.rgba = {s.clip_color.r, s.clip_color.g, s.clip_color.b, 255};
                } else if (s.tinted) {
                    v.rgba = {byte(lerp(base[0], static_cast<float>(s.tint.r), s.tint_amount)),
                              byte(lerp(base[1], static_cast<float>(s.tint.g), s.tint_amount)),
                              byte(lerp(base[2], static_cast<float>(s.tint.b), s.tint_amount)), 255};
                } else if (part.mirrors) {
                    v.rgba = {p.colour.r, p.colour.g, p.colour.b, 255};
                } else {
                    const std::array<float, 3> light = light_of(s.light, p.normals[c]);
                    v.rgba = {byte(base[0] * light[0]), byte(base[1] * light[1]), byte(base[2] * light[2]), 255};
                }
                (beyond ? beyond_ : vertices_).push_back(v);
            }
        }
        mesh3d::Material m;
        m.texture = texture.id;
        m.color_scale = texture ? mesh3d::ColorScale::Half128 : mesh3d::ColorScale::Full255;
        m.blend = (s.tinted ? s.tint_translucent : part.translucent) ? Blend::Add : Blend::Opaque;
        m.texel_blend = static_cast<bool>(texture);
        if (s.in_front) m.layer = mesh3d::Layer::Front;
        m.cull = sh::rhi::CullMode::Back;
        m.fog = false;
        m.sway = false;
        m.far_fade = false;  // the original shows a body however far away it is
        if (s.opacity < 1.f) make_translucent(m, s.opacity);
        for (const auto& [vertices, bias] :
             {std::pair{&vertices_, s.bias}, std::pair{&beyond_, s.bias - kBehindWater}}) {
            if (vertices->empty()) continue;
            if (!s.in_front) m.depth_pull = as_pull(bias, depth);
            scene.meshes().add_dynamic(*vertices, m);
        }
    }
}

void ModelDrawer::draw_in_eye_space(Scene& scene, std::span<const DynamicPolygon> polygons,
                                    std::span<const Texture> textures, const RigidDraw& how) {
    for (std::size_t i = 0; i < polygons.size() && i < textures.size(); ++i) {
        DynamicPolygon p = polygons[i];
        for (Vec3& corner : p.corners) corner = scene.with_console_limit(how.place.point(corner));
        batch_.add(p, textures[i], 0);
    }
    batch_.draw(scene, scene.eye_to_world(), {.sway = false, .in_front = true});
}

void ModelDrawer::draw_rigid(Scene& scene, const fmt::StaticModel& model, const TextureOf& texture, const RigidDraw& how) {
    std::unique_ptr<StaticMesh>& mesh = rigid_[&model];
    if (!mesh) mesh = std::make_unique<StaticMesh>(meshes_, model.polygons, texture, true);
    if (mesh->empty()) return;
    if (how.screen_space) {
        std::vector<DynamicPolygon> polygons;
        std::vector<Texture> textures;
        for (const fmt::StaticPolygon& p : model.polygons) {
            polygons.push_back(dynamic_polygon(p));
            if (how.state) how.state(p, polygons.back());
            textures.push_back(texture(p.texture));
        }
        draw_in_eye_space(scene, polygons, textures, how);
        return;
    }
    Vec3 low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    for (int i = 0; i < 8; ++i) {
        const Vec3 p = how.place.point({(i & 1) ? mesh->high().x : mesh->low().x, (i & 2) ? mesh->high().y : mesh->low().y,
                                        (i & 4) ? mesh->high().z : mesh->low().z});
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
    }
    if (!in_view(scene, low, high)) return;
    const float pull = as_pull(how.bias, scene.depth(how.place.point({0.f, 0.f, 0.f})));
    const bool wiped = how.wipe_from != how.wipe_to;
    const auto add = [&](const fmt::StaticPolygon& p) {
        DynamicPolygon d = dynamic_polygon(p);
        if (how.state) how.state(p, d);
        if (wiped) {
            for (const DynamicPolygon& part : part_between(d, how.wipe_from, how.wipe_to))
                batch_.add(part, texture(p.texture), p.depth_layer);
            return;
        }
        batch_.add(d, texture(p.texture), p.depth_layer);
    };
    if (wiped) {
        for (const fmt::StaticPolygon& p : model.polygons)
            if (p.visible) add(p);
    } else {
        mesh->draw(scene, how.place, {.sway = how.sway, .depth_pull = pull, .opacity = how.opacity, .far_fade = how.far_fade,
                                 .clear_glass = how.clear_glass});
        for (const fmt::StaticPolygon* p : mesh->effects()) add(*p);
    }
    batch_.draw(scene, how.place, {.sway = how.sway, .depth_pull = pull, .opacity = how.opacity, .far_fade = how.far_fade,
                                 .clear_glass = how.clear_glass});
}

void ModelDrawer::draw_polygons(Scene& scene, std::span<const DynamicPolygon> polygons, std::span<const Texture> textures,
                                const RigidDraw& how) {
    if (how.screen_space) return draw_in_eye_space(scene, polygons, textures, how);
    const float pull = as_pull(how.bias, scene.depth(how.place.point({0.f, 0.f, 0.f})));
    for (std::size_t i = 0; i < polygons.size() && i < textures.size(); ++i) {
        if (how.wipe_from != how.wipe_to) {
            for (const DynamicPolygon& part : part_between(polygons[i], how.wipe_from, how.wipe_to))
                batch_.add(part, textures[i], 0);
            continue;
        }
        batch_.add(polygons[i], textures[i], 0);
    }
    batch_.draw(scene, how.place, {.sway = how.sway, .depth_pull = pull, .opacity = how.opacity, .far_fade = how.far_fade,
                                 .clear_glass = how.clear_glass});
}

}  // namespace blasto::view
