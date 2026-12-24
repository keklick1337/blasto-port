#include "editor/view/level_view.h"

#include "view/static_mesh.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace blasto::editor {
namespace {

constexpr std::int32_t kPieceSize = 16384;

view::Vec3 to_float(const Vec3i& v) {
    return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
}
view::Vec3 to_float(const Vec3d& v) {
    return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
}

view::Color shaded(view::Color c, const Vec3d& facing) {
    const double light = 0.62 + 0.38 * std::max(0.0, dot(facing, unit({-0.4, -0.85, -0.35})));
    const auto byte = [light](std::uint8_t v) { return static_cast<std::uint8_t>(v * light); };
    return {byte(c.r), byte(c.g), byte(c.b)};
}

MeshPolygon mesh_polygon(const Polygon& p) {
    MeshPolygon m;
    for (std::size_t i = 0; i < 3; ++i) {
        m.corners[i] = to_float(p.at[i]);
        m.uv[i] = {static_cast<float>(p.uv[i].u), static_cast<float>(p.uv[i].v)};
        m.colours[i] = {p.colours[i].r, p.colours[i].g, p.colours[i].b};
    }
    m.translucent = p.translucent;
    m.both_sides = p.water();
    m.layer = p.depth_layer;
    return m;
}

}  // namespace

view::Color surface_colour(int surface) {
    constexpr std::array<view::Color, 16> kColours = {{
        {150, 156, 168},  // default
        {120, 170, 210},  // tile
        {168, 134, 100},  // rock
        {180, 180, 180},
        {214, 150, 60},  // unsafe
        {70, 150, 230},  // passable
        {196, 70, 150},  // crusher
        {235, 80, 40},   // lava
        {180, 180, 180},
        {128, 140, 190},  // metal
        {226, 200, 70},   // conveyor
        {60, 200, 220},   // waterfall
        {222, 200, 140},  // sand
        {100, 180, 90},   // grass
        {90, 90, 90},     // none
        {255, 40, 40},    // hurts
    }};
    return kColours[static_cast<std::size_t>(surface & 15)];
}

bool has_collision(const Polygon& p) {
    return (p.flags & fmt::polygon_flags::kNoCollision) == 0 && !p.water() && p.surface() != fmt::surface::kNoCollision;
}

LevelView::LevelView(const Document& document, sh::mesh3d::Renderer& meshes, view::TextureStore& textures)
    : document_(document), meshes_(meshes), store_(textures) {
    document.polygons().each([&](Id id, const Polygon&) { touched_.insert(touched_.end(), id); });
}

LevelView::Key LevelView::key_of(const Polygon& p) {
    if (p.object != kNone) return {p.object + 1, 0, 0};
    const auto third = [](std::int32_t a, std::int32_t b, std::int32_t c) {
        return static_cast<std::int32_t>(std::floor((static_cast<double>(a) + b + c) / 3.0 / kPieceSize));
    };
    return {0, third(p.at[0].x, p.at[1].x, p.at[2].x), third(p.at[0].z, p.at[1].z, p.at[2].z)};
}

Vec3i LevelView::origin(const Key& key) const {
    const Object* object = key[0] == 0 ? nullptr : document_.objects().find(key[0] - 1);
    return object != nullptr ? object->position : Vec3i{};
}

void LevelView::touch(Ref ref) {
    if (ref.kind == Kind::Polygon) touched_.insert(ref.id);
    if (ref.kind == Kind::Texture && ref.id != kNone) forget_pictures();
}

void LevelView::forget_pictures() {
    textures_.clear();
    for (auto& [key, piece] : pieces_) piece.meshes[kPicture].reset();
}

void LevelView::hide(std::set<Id> polygons) {
    std::set_symmetric_difference(hidden_.begin(), hidden_.end(), polygons.begin(), polygons.end(),
                                  std::inserter(touched_, touched_.end()));
    std::erase_if(touched_, [this](Id id) { return id >= document_.polygons().size(); });
    hidden_ = std::move(polygons);
}

view::Texture LevelView::texture(Id id) {
    if (id == kNone) return {};
    const auto it = textures_.find(id);
    if (it != textures_.end()) return it->second;
    const TextureEntry* entry = document_.textures().find(id);
    const view::Texture t = entry == nullptr ? view::Texture{} : store_.level_texture(document_.name(), entry->name);
    return textures_.emplace(id, t).first->second;
}

void LevelView::take_changes_now() {
    if (touched_.empty()) return;
    where_.resize(static_cast<std::size_t>(document_.polygons().size()));
    std::set<Key> changed;
    for (const Id id : touched_) {
        auto& where = where_[static_cast<std::size_t>(id)];
        const Polygon* p = document_.polygons().find(id);
        const auto now = p == nullptr ? std::nullopt : std::optional(key_of(*p));
        if (where && where != now) {
            pieces_[*where].polygons.erase(id);
            changed.insert(*where);
        }
        if (now) {
            Piece& piece = pieces_[*now];
            if (where != now) piece.polygons.insert(piece.polygons.end(), id);
            changed.insert(*now);
        }
        where = now;
    }
    touched_.clear();
    for (const Key& key : changed) {
        Piece& piece = pieces_[key];
        if (piece.polygons.empty()) {
            pieces_.erase(key);
            continue;
        }
        piece.bounds = {};
        for (const Id id : piece.polygons)
            for (const Vec3i& v : document_.polygons()[id].at) piece.bounds.add(to_double(v));
        for (auto& m : piece.meshes) m.reset();
    }
}

PolygonMesh& LevelView::mesh(Piece& piece, Part part) {
    auto& made = piece.meshes[part];
    if (made) return *made;
    std::vector<MeshPolygon> list;
    for (const Id id : piece.polygons) {
        if (hidden_.contains(id)) continue;
        const Polygon& p = document_.polygons()[id];
        MeshPolygon m = mesh_polygon(p);
        const Vec3d front = facing(p);
        switch (part) {
            case kPicture:
                if (!p.visible) continue;
                if (fmt::is_textured(p.type)) m.texture = texture(p.texture);
                if (fmt::is_textured(p.type) && !m.texture)
                    m.colours = {view::Color{255, 0, 255}, view::Color{120, 0, 120}, view::Color{255, 0, 255}};
                break;
            case kLight:
                if (!p.visible) continue;
                if (fmt::is_textured(p.type))
                    for (view::Color& c : m.colours) {
                        const auto twice = [](std::uint8_t v) {
                            return static_cast<std::uint8_t>(std::min(255, v * 2));
                        };
                        c = {twice(c.r), twice(c.g), twice(c.b)};
                    }
                m.translucent = false;
                break;
            case kSolid:
                if (!has_collision(p)) continue;
                m.colours.fill(shaded(surface_colour(p.surface()), front));
                m.translucent = m.both_sides = false;
                break;
            case kPassable:
                if (has_collision(p) || !p.visible) continue;
                m.colours.fill(p.water() ? view::Color{70, 130, 220} : view::Color{110, 110, 116});
                m.translucent = m.both_sides = false;
                break;
            case kHidden:
                if (p.visible) continue;
                m.colours.fill(shaded(p.effect() != 0    ? view::Color{240, 150, 50}
                                      : has_collision(p) ? view::Color{170, 90, 230}
                                                         : view::Color{120, 120, 130},
                                      front));
                m.translucent = false;
                break;
            case kParts:
                break;
        }
        list.push_back(m);
    }
    made.emplace(meshes_);
    made->set(list);
    return *made;
}

void LevelView::draw(view::Scene& scene, const LevelLook& look) {
    take_changes_now();
    drawn_ = 0;
    const view::Vec3 eye = scene.camera().pos;
    for (auto& [key, piece] : pieces_) {
        const Vec3i at = origin(key);
        const view::Vec3 offset = to_float(at);
        if (!view::in_view(scene, to_float(piece.bounds.low) + offset, to_float(piece.bounds.high) + offset)) continue;
        if (look.distance) {
            // The nearest place of the piece, on the ground.
            const auto away = [](double low, double high, double v) { return std::max({low - v, v - high, 0.0}); };
            const double dx = away(piece.bounds.low.x + at.x, piece.bounds.high.x + at.x, eye.x);
            const double dz = away(piece.bounds.low.z + at.z, piece.bounds.high.z + at.z, eye.z);
            if (dx * dx + dz * dz > static_cast<double>(look.distance->limit) * look.distance->limit) continue;
        }
        ++drawn_;
        const sh::gfx::Mat4 place = sh::gfx::translation(offset);
        MeshLook how;
        how.fog = look.fog;
        if (look.shading == Shading::Collision) {
            mesh(piece, kSolid).draw(scene, place, how);
            MeshLook thin = how;
            thin.see_through = thin.both_sides = true;
            thin.tint[3] = 0.22f;
            mesh(piece, kPassable).draw(scene, place, thin);
        } else {
            mesh(piece, look.shading == Shading::Light ? kLight : kPicture).draw(scene, place, how);
            if (look.hidden) {
                MeshLook thin = how;
                thin.see_through = thin.both_sides = true;
                thin.tint[3] = 0.28f;
                thin.pull = 0.0005f;
                mesh(piece, kHidden).draw(scene, place, thin);
                thin.lines = true;
                thin.tint[3] = 0.9f;
                mesh(piece, kHidden).draw(scene, place, thin);
            }
        }
        if (look.lines) {
            MeshLook lines;
            lines.lines = true;
            lines.pull = 0.001f;
            lines.tint = {0.f, 0.f, 0.f, 0.55f};
            mesh(piece, look.shading == Shading::Collision ? kSolid : kLight).draw(scene, place, lines);
        }
    }
}

void LevelView::draw_marked(view::Scene& scene, const Document& document, const std::set<Id>& polygons,
                            view::Color fill, float opacity) {
    if (polygons.empty()) return;
    std::vector<view::WorldVertex> corners;
    corners.reserve(polygons.size() * 3);
    for (const Id id : polygons) {
        const Polygon* p = document.polygons().find(id);
        if (p == nullptr) continue;
        const Vec3i o = document.origin_of(*p);
        for (const Vec3i& v : p->at) corners.push_back({to_float(v + o), 0.f, 0.f, fill});
    }
    view::Style style;
    style.blend = view::Blend::Alpha;
    style.opacity = opacity;
    style.bias = 12.f;
    scene.triangles(corners, style);
}

std::optional<Hit> LevelView::pick(const Ray& ray, const std::function<bool(const Polygon&)>& wanted,
                                   bool both_sides) const {
    take_changes();
    std::optional<Hit> nearest;
    for (const auto& [key, piece] : pieces_) {
        const Vec3d o = ray.origin - to_double(origin(key));
        const Vec3d middle = piece.bounds.middle();
        const double radius = length(piece.bounds.size()) * 0.5 + 1.0, along = dot(middle - o, ray.direction);
        if (along < -radius || (nearest && along - radius > nearest->distance) ||
            length(o + ray.direction * along - middle) > radius)
            continue;
        for (const Id id : piece.polygons) {
            const Polygon& p = document_.polygons()[id];
            const auto hit =
                ray_triangle(o, ray.direction, {to_double(p.at[0]), to_double(p.at[1]), to_double(p.at[2])},
                             both_sides || p.water() || !p.visible);
            if (hit && (!nearest || *hit < nearest->distance) && !hidden_.contains(id) && wanted(p))
                nearest = Hit{id, *hit};
        }
    }
    return nearest;
}

Bounds LevelView::bounds() const {
    take_changes();
    Bounds b;
    for (const auto& [key, piece] : pieces_) {
        const Vec3d at = to_double(origin(key));
        b.add(piece.bounds.low + at), b.add(piece.bounds.high + at);
    }
    return b;
}

Bounds LevelView::bounds_of_object(Id object) const {
    take_changes();
    const auto it = pieces_.find({object + 1, 0, 0});
    if (it == pieces_.end()) return {};
    return it->second.bounds;
}

}  // namespace blasto::editor
