#include "editor/document/selection.h"

#include <algorithm>
#include <cmath>

namespace blasto::editor {
namespace {

bool is_identity(const Matrix3& m) {
    constexpr Matrix3 kIdentity{1, 0, 0, 0, 1, 0, 0, 0, 1};
    for (std::size_t i = 0; i < 9; ++i)
        if (std::abs(m[i] - kIdentity[i]) > 1e-12) return false;
    return true;
}

std::int32_t yaw_of(const Document& d, Ref ref) {
    switch (ref.kind) {
        case Kind::Placement:
            return d.placements()[ref.id].yaw();
        case Kind::Start:
            return d.starts()[ref.id].yaw;
        case Kind::Waypoint:
            return d.waypoints()[ref.id].yaw;
        default:
            return 0;
    }
}

}  // namespace

std::int32_t turned_yaw(std::int32_t yaw, double degrees) {
    const auto turned = static_cast<std::int64_t>(std::llround(yaw + degrees * 4096.0 / 360.0));
    return static_cast<std::int32_t>(((turned % 4096) + 4096) % 4096);
}

void Bounds::add(const Vec3d& at) {
    low = {std::min(low.x, at.x), std::min(low.y, at.y), std::min(low.z, at.z)};
    high = {std::max(high.x, at.x), std::max(high.y, at.y), std::max(high.z, at.z)};
}

Points Selection::corners(const Document& document) const {
    Points out = points_of(document, polygon_list());
    out.merge(points_of(edges));
    out.insert(points.begin(), points.end());
    return out;
}

void Selection::prune(const Document& document) {
    std::erase_if(things, [&](Ref r) { return !document.has(r); });
    std::erase_if(polygons, [&](Id id) { return !document.polygons().has(id); });
    if (edges.empty() && points.empty()) return;
    Points there;
    document.polygons().each([&](Id, const Polygon& p) {
        for (const Vec3i& v : p.at)
            if (Point at{p.object, v}; points.contains(at)) there.insert(at);
    });
    points = std::move(there);
    if (edges.empty()) return;
    Edges kept;
    document.polygons().each([&](Id, const Polygon& p) {
        for (std::size_t i = 0; i < 3; ++i)
            if (const Edge e = edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]}); edges.contains(e))
                kept.insert(e);
    });
    edges = std::move(kept);
}

Bounds bounds_of(const Document& document, const Selection& selection, bool with_polygons) {
    Bounds b;
    std::set<Id> objects;
    for (const Ref ref : selection.things) {
        if (!document.has(ref)) continue;
        b.add(to_double(document.position(ref)));
        if (ref.kind == Kind::Object) objects.insert(ref.id);
    }
    if (with_polygons && !objects.empty()) {
        document.polygons().each([&](Id, const Polygon& p) {
            if (p.object == kNone || !objects.contains(p.object)) return;
            const Vec3i origin = document.origin_of(p);
            for (const Vec3i& v : p.at) b.add(to_double(v + origin));
        });
    }
    for (const Point& p : selection.corners(document)) {
        const Object* object = p.object == kNone ? nullptr : document.objects().find(p.object);
        b.add(to_double(object != nullptr ? p.at + object->position : p.at));
    }
    return b;
}

Transform::Transform(const Document& document, const Selection& selection, const TransformOptions& options) {
    std::set<Ref> things;
    std::set<Id> whole;  // objects that go with all their polygons
    for (const Ref ref : selection.things) {
        if (!document.has(ref)) continue;
        // A placement that is about a moving object stands where the object does.
        Ref one = ref;
        if (ref.kind == Kind::Placement)
            if (const Id object = document.object_of_placement(document.placements()[ref.id]); object != kNone)
                one = {Kind::Object, object};
        if (one.kind == Kind::Object) {
            whole.insert(one.id);
            const Object& o = document.objects()[one.id];
            for (std::int32_t n = o.first_mark; options.path_goes_along && n < o.first_mark + o.mark_count; ++n)
                if (document.marks().has(n)) things.insert({Kind::Mark, n});
        } else {
            things.insert(one);
        }
    }
    for (const Ref ref : things) things_.push_back({ref, document.position(ref), yaw_of(document, ref)});

    std::map<Id, std::size_t> number;
    for (const Id id : whole) {
        number.emplace(id, objects_.size());
        objects_.push_back({id, document.objects()[id].position, {}});
    }
    const Points corners = selection.corners(document);
    if (whole.empty() && corners.empty()) return;
    document.polygons().each([&](Id id, const Polygon& p) {
        if (const auto it = number.find(p.object); p.object != kNone && it != number.end()) {
            for (std::uint8_t c = 0; c < 3; ++c) objects_[it->second].corners.push_back({id, c, p.at[c], {}});
            return;
        }
        if (corners.empty() || (!options.attached && !selection.polygons.contains(id) && selection.edges.empty() &&
                                selection.points.empty()))
            return;
        const Vec3i origin = document.origin_of(p);
        for (std::uint8_t c = 0; c < 3; ++c)
            if (corners.contains({p.object, p.at[c]})) corners_.push_back({id, c, p.at[c] + origin, origin});
    });
}

void Transform::apply(Document& document, const Matrix3& matrix, const Vec3d& pivot, const Vec3d& by,
                      double turn) const {
    const auto moved = [&](const Vec3i& at) { return rounded(pivot + matrix * (to_double(at) - pivot) + by); };
    for (const Thing& t : things_) {
        const Vec3i to = moved(t.at);
        const std::int32_t yaw = turn == 0.0 ? t.yaw : turned_yaw(t.yaw, turn);
        switch (t.ref.kind) {
            case Kind::Placement: {
                Placement& p = document.change<Placement>(t.ref.id);
                p.move_to(to);
                if (turn != 0.0) p.set(fmt::placement_parameter::kYaw, yaw);
                break;
            }
            case Kind::Start:
                document.change<Start>(t.ref.id) = {to, yaw};
                break;
            case Kind::Waypoint:
                document.change<Waypoint>(t.ref.id) = {to, yaw};
                break;
            case Kind::Mark:
                document.change<Mark>(t.ref.id).position = to;
                break;
            case Kind::Link:
                document.change<Link>(t.ref.id).position = to;
                break;
            default:
                break;
        }
    }
    // Mirrored polygons would be seen from behind.
    const double det = matrix[0] * (matrix[4] * matrix[8] - matrix[5] * matrix[7]) -
                       matrix[1] * (matrix[3] * matrix[8] - matrix[5] * matrix[6]) +
                       matrix[2] * (matrix[3] * matrix[7] - matrix[4] * matrix[6]);
    if (det < 0.0) return;
    for (const Corner& c : corners_) document.change<Polygon>(c.polygon).at[c.corner] = moved(c.at) - c.origin;
    const bool turned = !is_identity(matrix);
    for (const WholeObject& o : objects_) {
        document.change<Object>(o.object).position = moved(o.at);
        if (!turned) continue;
        for (const Corner& c : o.corners)
            document.change<Polygon>(c.polygon).at[c.corner] = rounded(matrix * to_double(c.at));
    }
}

}  // namespace blasto::editor
