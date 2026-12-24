#include "editor/document/edit_things.h"

#include "editor/document/piece.h"

#include <algorithm>

namespace blasto::editor {
namespace {

void remove_object(Document& document, Id object) {
    if (const Id placement = document.placement_of_object(object); placement != kNone)
        document.remove<Placement>(placement);
    const Object& o = document.objects()[object];
    for (std::int32_t n = o.first_mark; n < o.first_mark + o.mark_count; ++n)
        if (document.marks().has(n)) document.remove<Mark>(n);
    document.remove<Object>(object);
}

Polygons polygons_of(const Document& document, Id object) {
    Polygons out;
    document.polygons().each([&](Id id, const Polygon& p) {
        if (p.object == object) out.push_back(id);
    });
    return out;
}

}  // namespace

int remove_chosen(Document& document, const Selection& selection) {
    int gone = 0;
    std::set<Id> objects;
    for (const Ref ref : selection.things) {
        if (!document.has(ref)) continue;
        switch (ref.kind) {
            case Kind::Placement:
                if (const Id object = document.object_of_placement(document.placements()[ref.id]); object != kNone) {
                    objects.insert(object);
                    continue;
                }
                document.remove<Placement>(ref.id);
                break;
            case Kind::Object:
                objects.insert(ref.id);
                continue;
            case Kind::Waypoint:
                document.change<Waypoint>(ref.id) = {};
                break;
            case Kind::Mark:
                document.remove<Mark>(ref.id);
                break;
            case Kind::Link:
                document.remove<Link>(ref.id);
                break;
            default:
                continue;
        }
        ++gone;
    }
    for (const Id object : objects) {
        remove(document, polygons_of(document, object));
        remove_object(document, object);
        ++gone;
    }
    Polygons polygons = selection.polygon_list();
    if (!selection.edges.empty() || !selection.points.empty()) {
        // An edge or a corner goes with every polygon that has it.
        Points points = selection.points;
        for (const Id id : polygons_at(document, points)) polygons.push_back(id);
        for (const Edge& e : selection.edges)
            for (const Id id : polygons_at(document, {e.a})) {
                const Polygon& p = document.polygons()[id];
                if (std::find(p.at.begin(), p.at.end(), e.b.at) != p.at.end()) polygons.push_back(id);
            }
    }
    std::sort(polygons.begin(), polygons.end());
    polygons.erase(std::unique(polygons.begin(), polygons.end()), polygons.end());
    for (const Id id : polygons) gone += document.polygons().has(id) ? 1 : 0;
    remove(document, polygons);
    return gone;
}

std::vector<Mark> path_of(const Document& document, Id object) {
    std::vector<Mark> out;
    const Object& o = document.objects()[object];
    for (std::int32_t n = o.first_mark; n < o.first_mark + o.mark_count; ++n)
        out.push_back(document.marks().has(n) ? document.marks()[n] : Mark{o.position});
    return out;
}

void set_path(Document& document, Id object, const std::vector<Mark>& path) {
    const std::int32_t first = document.objects()[object].first_mark, count = document.objects()[object].mark_count;
    const auto length = static_cast<std::int32_t>(path.size());
    const bool last = first + count == document.marks().size();
    if (length <= count || (last && count > 0)) {
        for (std::int32_t n = 0; n < length; ++n) {
            if (n >= count)
                document.add(path[static_cast<std::size_t>(n)]);
            else
                document.change<Mark>(first + n) = path[static_cast<std::size_t>(n)];
        }
        for (std::int32_t n = length; n < count; ++n)
            if (document.marks().has(first + n)) document.remove<Mark>(first + n);
    } else {
        for (std::int32_t n = first; n < first + count; ++n)
            if (document.marks().has(n)) document.remove<Mark>(n);
        const std::int32_t begin = document.marks().size();
        for (const Mark& m : path) document.add(m);
        document.change<Object>(object).first_mark = begin;
    }
    document.change<Object>(object).mark_count = length;
}

Id object_from(Document& document, const Polygons& polygons, const std::string& name, const std::string& script) {
    Selection chosen;
    chosen.polygons.insert(polygons.begin(), polygons.end());
    const Bounds b = bounds_of(document, chosen);
    if (!b.valid()) return kNone;
    Object o;
    o.name = free_object_name(document, name);
    o.script = script;
    o.position = rounded({(b.low.x + b.high.x) / 2, b.high.y, (b.low.z + b.high.z) / 2});
    o.effect_names = document.environment().effect_names;
    const Vec3i to = o.position;
    const Id object = document.add(std::move(o));
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        const Vec3i from = document.origin_of(document.polygons()[id]);
        Polygon& p = document.change<Polygon>(id);
        for (Vec3i& v : p.at) v = v + from - to;
        p.object = object;
    }
    return object;
}

Polygons object_into_level(Document& document, Id object) {
    const Vec3i from = document.objects()[object].position;
    Polygons polygons = polygons_of(document, object);
    for (const Id id : polygons) {
        Polygon& p = document.change<Polygon>(id);
        for (Vec3i& v : p.at) v = v + from;
        p.object = kNone;
    }
    remove_object(document, object);
    return polygons;
}

Id placement_for_object(Document& document, Id object) {
    if (const Id there = document.placement_of_object(object); there != kNone) return there;
    Placement p;
    p.object = document.objects()[object].name;
    p.script = document.objects()[object].script;
    p.move_to(document.objects()[object].position);
    return document.add(std::move(p));
}

std::optional<double> floor_below(const Document& document, const Vec3d& at, double above,
                                  const std::set<Id>* leave_out) {
    const Vec3d from{at.x, at.y - above, at.z};
    std::optional<double> nearest;
    document.polygons().each([&](Id id, const Polygon& p) {
        if ((p.flags & fmt::polygon_flags::kNoCollision) != 0 || p.water() || p.surface() == fmt::surface::kNoCollision)
            return;
        if (leave_out != nullptr && leave_out->contains(id)) return;
        const Vec3d o = to_double(document.origin_of(p));
        const std::array<Vec3d, 3> t{to_double(p.at[0]) + o, to_double(p.at[1]) + o, to_double(p.at[2]) + o};
        if (std::max({t[0].x, t[1].x, t[2].x}) < at.x || std::min({t[0].x, t[1].x, t[2].x}) > at.x ||
            std::max({t[0].z, t[1].z, t[2].z}) < at.z || std::min({t[0].z, t[1].z, t[2].z}) > at.z)
            return;
        if (facing(p).y > -0.3) return;
        const auto hit = ray_triangle(from, {0.0, 1.0, 0.0}, t, false);
        if (hit && (!nearest || *hit < *nearest)) nearest = *hit;
    });
    return nearest ? std::optional(from.y + *nearest) : std::nullopt;
}

}  // namespace blasto::editor
