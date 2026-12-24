#include "formats/blasto/static_polygon.h"

#include <algorithm>
#include <cstdlib>

namespace blasto::fmt {
namespace {

Vec3s read_vertex(const DataView& view, std::int64_t at) { return {view.i16(at), view.i16(at + 2), view.i16(at + 4)}; }

// A triangle that is a line along an axis, or has two equal corners. [800595F4]
bool is_degenerate(const std::array<Vec3s, 3>& v) {
    const int flat_axes = (v[0].x == v[1].x && v[0].x == v[2].x) + (v[0].y == v[1].y && v[0].y == v[2].y) +
                          (v[0].z == v[1].z && v[0].z == v[2].z);
    return flat_axes >= 2 || v[0] == v[1] || v[1] == v[2] || v[0] == v[2];
}

}  // namespace

bool StaticPolygon::collides() const {
    return type != PolygonType::Water && (flags & polygon_flags::kNoCollision) == 0 &&
           surface_type() != surface::kNoCollision && !is_degenerate(vertices);
}

std::uint16_t StaticPolygon::loaded_plane_word() const {
    const Vec3s n = collision_normal();
    unsigned classes = std::abs(n.y) >= 2 ? 1u : 0u;
    if (std::abs(n.x) >= 2 || std::abs(n.z) >= 2) {
        classes |= 2u;
    }
    if ((flags & polygon_flags::kNoCollision) != 0 && effect() == 0) {
        classes = 0;
    }
    return static_cast<std::uint16_t>((plane_word & 0xFFFCu) | classes);
}

StaticPolygon read_static_polygon(const DataView& view, std::int64_t at, PolygonType type, bool visible) {
    StaticPolygon p;
    p.type = type;
    p.visible = visible;
    p.normal = read_vertex(view, at);
    p.plane_word = view.u16(at + 0x06);
    p.vertices = {read_vertex(view, at + 0x08), read_vertex(view, at + 0x10), read_vertex(view, at + 0x18)};
    p.flags = view.u16(at + 0x0E);
    const std::uint16_t effect_ids = view.u16(at + 0x16);
    p.instance = static_cast<std::uint8_t>(effect_ids & 0xFF);
    p.part = static_cast<std::uint8_t>(effect_ids >> 8);
    const std::uint16_t layer_word = view.u16(at + 0x1E);
    p.depth_layer = static_cast<std::uint8_t>(layer_word & 0x0F);
    p.collision_skip = static_cast<std::uint8_t>(layer_word >> 4 & 0x0F);
    if (!visible) {
        return p;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        const std::int64_t colour = at + 0x20 + static_cast<std::int64_t>(i) * 4;
        p.colours[i] = {view.u8(colour), view.u8(colour + 1), view.u8(colour + 2)};
    }
    p.translucent = (view.u8(at + 0x23) & 0x80) != 0;
    if (is_textured(type)) {
        for (std::size_t i = 0; i < 3; ++i) {
            const std::int64_t uv = at + 0x2C + static_cast<std::int64_t>(i) * 4;
            p.uv[i] = {view.u8(uv), view.u8(uv + 1)};
        }
        p.texture = view.i16(at + 0x36);
    }
    return p;
}

Bounds bounds_of(const std::vector<StaticPolygon>& polygons) {
    Bounds out;
    bool first = true;
    for (const StaticPolygon& polygon : polygons) {
        for (const Vec3s& v : polygon.vertices) {
            if (first) {
                out.min = out.max = {v.x, v.y, v.z};
                first = false;
                continue;
            }
            out.min = {std::min<std::int32_t>(out.min.x, v.x), std::min<std::int32_t>(out.min.y, v.y),
                       std::min<std::int32_t>(out.min.z, v.z)};
            out.max = {std::max<std::int32_t>(out.max.x, v.x), std::max<std::int32_t>(out.max.y, v.y),
                       std::max<std::int32_t>(out.max.z, v.z)};
        }
    }
    return out;
}

}  // namespace blasto::fmt
