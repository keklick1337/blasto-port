#include "formats/open/exact_polygons.h"

#include "formats/open/polygon_kind.h"

namespace blasto::open {
namespace {

using fmt::StaticPolygon;

constexpr std::uint32_t kInvisible = 1u << 31, kHasUnreadFlag = 1u << 30, kNumber = kHasUnreadFlag - 1;
constexpr std::int64_t kPolygonBytes = 12;

StaticPolygon exact_polygon(const LoosePolygon& loose, const fmt::DataView& exact, std::int64_t at,
                            const fmt::Vec3i& block) {
    StaticPolygon polygon = loose.polygon;
    const std::uint32_t number = exact.u32(at);
    for (std::size_t i = 0; i < 3; ++i) {
        polygon.vertices[i] = {static_cast<std::int16_t>(loose.corners[i].x - block.x),
                               static_cast<std::int16_t>(loose.corners[i].y),
                               static_cast<std::int16_t>(loose.corners[i].z - block.z)};
    }
    polygon.normal = {exact.i16(at + 4), exact.i16(at + 6), exact.i16(at + 8)};
    polygon.plane_word = exact.u16(at + 10);
    if ((number & kHasUnreadFlag) != 0) polygon.flags |= kUnreadFlag;
    if ((number & kInvisible) != 0) make_invisible(polygon);
    return polygon;
}

}  // namespace

void write_exact_polygon(ByteWriter& out, std::uint32_t triangle, const StaticPolygon& polygon) {
    const bool unread = (polygon.flags & kUnreadFlag) != 0;
    out.u32(triangle | (polygon.visible ? 0 : kInvisible) | (unread ? kHasUnreadFlag : 0));
    out.i16(polygon.normal.x), out.i16(polygon.normal.y), out.i16(polygon.normal.z);
    out.u16(polygon.plane_word);
}

bool read_exact_polygons(const fmt::DataView& view, std::int64_t& at, const std::vector<LoosePolygon>& triangles,
                         const fmt::Vec3i& block, std::vector<StaticPolygon>& out) {
    const std::int64_t count = view.u32(at);
    at += 4;
    if (!view.has(at, count * kPolygonBytes)) return false;
    out.reserve(static_cast<std::size_t>(count));
    for (std::int64_t i = 0; i < count; ++i, at += kPolygonBytes) {
        const std::size_t number = view.u32(at) & kNumber;
        if (number >= triangles.size()) return false;
        out.push_back(exact_polygon(triangles[number], view, at, block));
        out.back().index = static_cast<std::uint32_t>(i);
    }
    return true;
}

std::vector<LoosePolygon> loose_of(const fmt::StaticModel& model) {
    std::vector<LoosePolygon> out;
    for (const StaticPolygon& polygon : model.polygons) {
        LoosePolygon& loose = out.emplace_back();
        loose.polygon = polygon;
        for (std::size_t i = 0; i < 3; ++i) {
            loose.corners[i] = {polygon.vertices[i].x, polygon.vertices[i].y, polygon.vertices[i].z};
        }
    }
    return out;
}

void write_exact_polygons(ByteWriter& out, const fmt::StaticModel& model, const std::vector<std::uint32_t>& order) {
    std::vector<std::uint32_t> triangle(order.size());
    for (std::size_t i = 0; i < order.size(); ++i) triangle[order[i]] = static_cast<std::uint32_t>(i);
    out.u32(static_cast<std::uint32_t>(model.polygons.size()));
    for (std::size_t i = 0; i < model.polygons.size(); ++i) write_exact_polygon(out, triangle[i], model.polygons[i]);
}

}  // namespace blasto::open
