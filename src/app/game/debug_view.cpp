#include "app/game/debug_view.h"

#include "formats/blasto/static_polygon.h"
#include "game/debug/debug_tools.h"
#include "game/level/level_system.h"
#include "game/weapons/shot_rules.h"
#include "game/world.h"
#include "render/frame/renderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace blasto::app {

using sh::gfx::Blend;
using view::Color;
using view::Vec3;

namespace {

constexpr float kFarthest = 9000.f;  // from the eye: farther away the lines are only noise

Vec3 to_float(const Vec3i& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

// The triangles of a cell count from the corner of a block of the world, not from the cell.
float block_of(s32 corner) {
    constexpr s32 kGridBias = 0x100000, kInBlock = 0x3FFF;
    return static_cast<float>(((corner + kGridBias) & ~kInBlock) - kGridBias);
}

// To the box around a triangle: the corners of a large one may all be far away from who stands on it.
float distance_to_box(const Vec3& eye, const std::array<view::WorldVertex, 3>& corners) {
    const auto along = [&](float Vec3::* axis) {
        const auto [low, high] = std::minmax({corners[0].pos.*axis, corners[1].pos.*axis, corners[2].pos.*axis});
        return std::max({low - eye.*axis, eye.*axis - high, 0.f});
    };
    return std::hypot(along(&Vec3::x), along(&Vec3::y), along(&Vec3::z));
}

Color color_of(const CollisionTriangle& triangle) {
    namespace surface = fmt::surface;
    switch (triangle.surface()) {
        case surface::kLava:
        case surface::kHurts:
        case surface::kCrusher:
            return {255, 60, 40};
        case surface::kUnsafe:
        case surface::kConveyor:
            return {255, 170, 40};
        case surface::kPassable:
            return {60, 220, 255};
        default:
            return (triangle.plane & 1) != 0 ? Color{90, 230, 90} : Color{120, 140, 255};
    }
}

Color color_of(const Actor& actor) {
    const auto is = [&](s32 kinds) { return (actor.collision_kind & kinds) != 0; };
    if (is(weapons::kKindEnemy | weapons::kKindTarget))
        return debug::is_enemy(actor) ? Color{255, 80, 60} : Color{130, 130, 130};
    if (is(weapons::kKindBabe)) return {255, 130, 220};
    if (is(weapons::kKindPickup)) return {120, 255, 120};
    if (is(weapons::kKindPlayer)) return {255, 255, 255};
    return {120, 190, 255};
}

}  // namespace

DebugView::DebugView(const view::ViewServices& services)
    : renderer_(services.renderer), fonts_(services.textures, &services.renderer.ui_font(), services.options) {}

void DebugView::reset() {
    shown_.clear();
    places_.clear();
    fresh_ = true;
}

void DebugView::take(const World& world) {
    fresh_ = false;
    shown_.clear();
    const auto add = [&](const Actor& a) {
        // The box in which actors meet each other.  // [80058B9C]
        const float half = static_cast<float>(a.width >> 1), h = static_cast<float>(a.height),
                    bottom = static_cast<float>(a.bottom_offset);
        Shown& s = shown_.emplace_back();
        s.id = static_cast<std::uint32_t>(a.self.id);
        s.low = {-half, bottom - h, -half};
        s.high = {half, bottom, half};
        s.color = color_of(a);
        s.text = std::string(debug::model_name(world, a));
        if (a.health != 0) s.text += " " + std::to_string(a.health);
        places_.set(s.id, to_float(a.pos));
    };
    for (const EntityRef ref : debug::actors_by_distance(world, 0)) add(*world.actor(ref));
    for (const PlayerState& player : world.players())
        if (const Actor* body = world.actor(player.actor); player.connected != 0 && body != nullptr) add(*body);
    places_.finish();
}

void DebugView::tick(const World& world, const DebugPicture& what) {
    if (what.actors)
        take(world);
    else if (!fresh_)
        reset();
}

void DebugView::draw(const World& world, const DebugPicture& what, view::Scene& scene) {
    fonts_.set_pixel_scale(static_cast<float>(renderer_.picture().h) / view::kCanvasH);
    if (what.collision) draw_collision(world, scene);
    if (what.actors) {
        if (fresh_) take(world);  // switched on while the game stands
        draw_actors(scene);
    }
    if (what.position) draw_position(world, scene);
}

void DebugView::draw_collision(const World& world, view::Scene& scene) const {
    view::Style face, edge;
    face.blend = Blend::Alpha;
    face.opacity = 0.3f;
    face.bias = 30.f;
    edge.bias = 40.f;
    const Vec3 eye = scene.camera().pos;
    for (const LevelInstance* level = world.level(world.first_level()); level; level = world.level(level->next)) {
        const LevelData* data = world.system<LevelSystem>().data(level->self);
        if (data == nullptr || level->visible == 0) continue;
        const Vec3 offset = to_float(level->offset);
        const fmt::Level& file = data->geometry->file;
        for (std::size_t c = 0; c < data->cells.size(); ++c) {
            if (data->cells[c] == nullptr) continue;
            const auto columns = static_cast<std::size_t>(file.columns);
            const Vec3 block{block_of(file.origin.x + static_cast<s32>(c % columns) * file.cell_width) - offset.x,
                             -offset.y,
                             block_of(file.origin.z + static_cast<s32>(c / columns) * file.cell_depth) - offset.z};
            // Water lies behind the others in the list and stops nobody.
            const auto count = std::min(data->cells[c]->triangles.size(),
                                        static_cast<std::size_t>(data->geometry->cells[c].starts[4]));
            for (std::size_t i = 0; i < count; ++i) {
                const CollisionTriangle& t = data->cells[c]->triangles[i];
                if ((t.flags & fmt::polygon_flags::kNoCollision) != 0) continue;
                std::array<view::WorldVertex, 3> corners;
                bool before = false;
                for (std::size_t v = 0; v < 3; ++v) {
                    const Vec3s& at = t.vertices[v];
                    corners[v].pos =
                        Vec3{static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)} + block;
                    corners[v].color = color_of(t);
                    before = before || scene.depth(corners[v].pos) > 0.f;
                }
                if (!before || distance_to_box(eye, corners) > kFarthest) continue;
                scene.triangle(corners, face);
                for (std::size_t v = 0; v < 3; ++v)
                    scene.line(corners[v].pos, corners[(v + 1) % 3].pos, 0.4f, corners[v].color, corners[v].color,
                               edge);
            }
        }
    }
}

void DebugView::draw_actors(view::Scene& scene) const {
    constexpr float kNamesUpTo = 7000.f;
    view::Style style;
    style.bias = view::kBodiesBeforeWorld;
    for (const Shown& s : shown_) {
        const Vec3 *before = places_.before(s.id), *now = places_.now(s.id);
        if (before == nullptr || now == nullptr) continue;
        const Vec3 pos = view::lerp(*before, *now, scene.alpha());
        const float depth = scene.depth(pos);
        if (depth < 0.f || depth > kFarthest * 2.f) continue;
        const Vec3 low = pos + s.low, high = pos + s.high;
        const auto corner = [&](int i) {
            return Vec3{(i & 1) != 0 ? high.x : low.x, (i & 2) != 0 ? high.y : low.y, (i & 4) != 0 ? high.z : low.z};
        };
        for (int i = 0; i < 8; ++i)
            for (const int axis : {1, 2, 4})
                if ((i & axis) == 0) scene.line(corner(i), corner(i | axis), 0.6f, s.color, s.color, style);
        if (depth > kNamesUpTo || s.text.empty()) continue;
        const auto at = scene.project({pos.x, low.y, pos.z});
        if (!at) continue;
        const float size = std::clamp(3500.f / std::max(at->depth, 1.f), 0.45f, 0.8f);
        const view::TextLook look{.scale = static_cast<int>(size * 4096.f), .color = s.color, .order = 6};
        fonts_.draw_centered(scene, static_cast<int>(at->x), static_cast<int>(at->y - 14.f * size), s.text, look);
    }
}

void DebugView::draw_position(const World& world, view::Scene& scene) const {
    const PlayerState& player = world.player(0);
    const Actor* body = world.actor(player.actor);
    if (body == nullptr) return;
    char text[160];
    std::snprintf(text, sizeof text, "%s   %d %d %d   YAW %d   CAMERA %d %d %d   FRAME %d",
                  std::string(world.level_table().name(world.game().level_id)).c_str(), body->pos.x, body->pos.y,
                  body->pos.z, body->rot.y & 0xFFF, player.camera_pos.x, player.camera_pos.y, player.camera_pos.z,
                  world.game().frame);
    const view::TextLook look{.scale = 0x900, .color = Color{200, 230, 255}, .order = 2};
    fonts_.draw_centered(scene, 256, 229, text, look);
}

}  // namespace blasto::app
