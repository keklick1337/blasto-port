#include "editor/document/geometry.h"

#include "editor/document/file_polygons.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <numbers>
#include <unordered_map>

namespace blasto::editor {
namespace {

double determinant(const Matrix3& m) {
    return m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
}

// Into the solid, with its length twice the area.
Vec3d inward(const std::array<Vec3i, 3>& at) {
    return cross(to_double(at[1]) - to_double(at[0]), to_double(at[2]) - to_double(at[0]));
}

void turn_over(Polygon& p) {
    std::swap(p.at[1], p.at[2]);
    std::swap(p.uv[1], p.uv[2]);
    std::swap(p.colours[1], p.colours[2]);
}

bool without_area(const Polygon& p) {
    return p.at[0] == p.at[1] || p.at[1] == p.at[2] || p.at[0] == p.at[2] || length(inward(p.at)) < 1.0;
}

struct PointHash {
    std::size_t operator()(const Point& p) const {
        std::uint64_t h = static_cast<std::uint32_t>(p.at.x) * 0x9E3779B97F4A7C15ull;
        h ^= static_cast<std::uint32_t>(p.at.y) * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
        h ^= static_cast<std::uint32_t>(p.at.z) * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
        return static_cast<std::size_t>(h ^ static_cast<std::uint32_t>(p.object));
    }
};
struct EdgeHash {
    std::size_t operator()(const Edge& e) const { return PointHash{}(e.a) * 31 + PointHash{}(e.b); }
};
using EdgeIndex = std::unordered_map<Edge, std::vector<Id>, EdgeHash>;

EdgeIndex edge_index(const Document& document) {
    EdgeIndex index;
    index.reserve(document.polygons().count() * 2);
    document.polygons().each([&](Id id, const Polygon& p) {
        for (std::size_t i = 0; i < 3; ++i)
            index[edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]})].push_back(id);
    });
    return index;
}

bool in_one_plane(const Polygon& a, const Polygon& b) {
    const Vec3d na = unit(inward(a.at)), nb = unit(inward(b.at));
    if (dot(na, nb) < 0.9995) return false;
    const double span = std::max(1.0, std::sqrt(length(inward(a.at)) + length(inward(b.at))));
    for (const Vec3i& v : b.at)
        if (std::abs(dot(na, to_double(v) - to_double(a.at[0]))) > 1.5 + span * 0.004) return false;
    return true;
}

bool alike(const Polygon& a, const Polygon& b) {
    return a.type == b.type && a.visible == b.visible && a.texture == b.texture && a.flags == b.flags &&
           a.translucent == b.translucent;
}

// Visits every corner that stands at one of the points.
template <class F>
void each_corner(Document& document, const Points& points, F&& f) {
    if (points.empty()) return;
    Vec3i low = points.begin()->at, high = low;
    for (const Point& p : points) {
        low = {std::min(low.x, p.at.x), std::min(low.y, p.at.y), std::min(low.z, p.at.z)};
        high = {std::max(high.x, p.at.x), std::max(high.y, p.at.y), std::max(high.z, p.at.z)};
    }
    for (Id id = 0; id < document.polygons().size(); ++id) {
        const Polygon* p = document.polygons().find(id);
        if (p == nullptr) continue;
        unsigned corners = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3i& v = p->at[i];
            if (v.x < low.x || v.x > high.x || v.y < low.y || v.y > high.y || v.z < low.z || v.z > high.z) continue;
            if (points.contains({p->object, v})) corners |= 1u << i;
        }
        if (corners != 0) f(id, corners);
    }
}

std::int32_t whole(double v) { return static_cast<std::int32_t>(std::llround(v)); }

Vec3i moved(const Vec3i& at, const Vec3i& origin, const Matrix3& matrix, const Vec3d& pivot, const Vec3d& by) {
    return rounded(pivot + matrix * (to_double(at + origin) - pivot) + by) - origin;
}

// The directions of a flat picture on a face: its lines run level.
void flat_axes(const Vec3d& face, Vec3d& along_u, Vec3d& along_v) {
    if (std::abs(face.y) > 0.7) {
        along_u = unit(Vec3d{1.0, 0.0, 0.0} - face * face.x);
        along_v = unit(cross(along_u, face));
        if (along_v.z > 0.0) along_v = along_v * -1.0;  // north of the map is the top of the picture
        return;
    }
    along_v = unit(Vec3d{0.0, 1.0, 0.0} - face * face.y);  // down
    along_u = unit(cross(face, along_v));
}

void lay_flat(Polygon& p, const Vec3i& origin, double texels, TexelD offset) {
    Vec3d u, v;
    flat_axes(facing(p), u, v);
    std::array<TexelD, 3> uv;
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3d at = to_double(p.at[i] + origin);
        uv[i] = {dot(at, u) * texels + offset[0], dot(at, v) * texels + offset[1]};
    }
    for (std::size_t i = 0; i < 3; ++i) p.uv[i] = {whole(uv[i][0]), whole(uv[i][1])};
}

Polygon made_like(const Shape& shape) {
    Polygon p = shape.like;
    p.object = shape.object;
    p.source = -1;
    if (p.textured() || p.type != fmt::PolygonType::Gouraud) return p;
    return p;
}

// Two triangles a b c d around, seen from the side `towards` lies on. Corners in the coordinates of the level.
void add_quad(Document& document, const Shape& shape, const std::array<Vec3i, 4>& corners, const Vec3d& towards,
              Polygons& made) {
    const Vec3i origin = document.origin_of(made_like(shape));
    for (const std::array<std::size_t, 3>& t : {std::array<std::size_t, 3>{0, 1, 2}, {0, 2, 3}}) {
        Polygon p = made_like(shape);
        for (std::size_t i = 0; i < 3; ++i) p.at[i] = corners[t[i]] - origin;
        if (without_area(p)) continue;
        if (dot(facing(p), towards) < 0.0) turn_over(p);
        if (p.type != fmt::PolygonType::Gouraud) lay_flat(p, origin, shape.texels, {0.0, 0.0});
        made.push_back(document.add(std::move(p)));
    }
}

// A four-sided face in squares no larger than a cell: corners a, a+u, a+u+v, a+v.
void add_grid(Document& document, const Shape& shape, const Vec3i& a, const Vec3i& u, const Vec3i& v,
              const Vec3d& towards, Polygons& made) {
    const auto pieces = [](const Vec3i& way) {
        const int across = std::max(std::abs(way.x), std::abs(way.z)), up = std::abs(way.y);
        return std::max({1, (across + kMostAcross - 1) / kMostAcross, (up + kMostUpright - 1) / kMostUpright});
    };
    const int nu = pieces(u), nv = pieces(v);
    const auto at = [&](int i, int j) {
        const auto part = [&](std::int32_t from, std::int32_t du, std::int32_t dv) {
            return static_cast<std::int32_t>(from + std::int64_t{du} * i / nu + std::int64_t{dv} * j / nv);
        };
        return Vec3i{part(a.x, u.x, v.x), part(a.y, u.y, v.y), part(a.z, u.z, v.z)};
    };
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i)
            add_quad(document, shape, {at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, towards, made);
}

struct Box {
    Vec3i low, high;
};
Box box_of(const Vec3i& a, const Vec3i& b) {
    return {{std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)},
            {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}};
}

}  // namespace

Vec3i rounded(const Vec3d& v) { return {whole(v.x), whole(v.y), whole(v.z)}; }

Edge edge_of(Point a, Point b) {
    if (b < a) std::swap(a, b);
    return {a, b};
}

Matrix3 turn_about(int axis, double degrees) {
    const double a = degrees * std::numbers::pi / 180.0, c = std::cos(a), s = std::sin(a);
    if (axis == 0) return {1, 0, 0, 0, c, -s, 0, s, c};
    if (axis == 1) return {c, 0, s, 0, 1, 0, -s, 0, c};
    return {c, -s, 0, s, c, 0, 0, 0, 1};
}

Matrix3 scaling(double x, double y, double z) { return {x, 0, 0, 0, y, 0, 0, 0, z}; }

Vec3d facing(const Polygon& polygon) { return unit(inward(polygon.at)) * -1.0; }
double area(const Polygon& polygon) { return length(inward(polygon.at)) * 0.5; }

Corners::Corners(const Document& document) {
    document.polygons().each([&](Id id, const Polygon& p) {
        for (const Vec3i& v : p.at) by_point_[{p.object, v}].push_back(id);
    });
}

const Polygons& Corners::at(const Point& point) const {
    static const Polygons kNobody;
    const auto it = by_point_.find(point);
    return it == by_point_.end() ? kNobody : it->second;
}

Points points_of(const Document& document, const Polygons& polygons) {
    Points out;
    for (const Id id : polygons)
        if (const Polygon* p = document.polygons().find(id))
            for (const Vec3i& v : p->at) out.insert({p->object, v});
    return out;
}

Points points_of(const Edges& edges) {
    Points out;
    for (const Edge& e : edges) out.insert(e.a), out.insert(e.b);
    return out;
}

Edges edges_of(const Document& document, const Polygons& polygons) {
    Edges out;
    for (const Id id : polygons)
        if (const Polygon* p = document.polygons().find(id))
            for (std::size_t i = 0; i < 3; ++i)
                out.insert(edge_of({p->object, p->at[i]}, {p->object, p->at[(i + 1) % 3]}));
    return out;
}

Edges border_of(const Document& document, const Polygons& polygons) {
    std::map<Edge, int> count;
    for (const Id id : polygons)
        if (const Polygon* p = document.polygons().find(id))
            for (std::size_t i = 0; i < 3; ++i)
                ++count[edge_of({p->object, p->at[i]}, {p->object, p->at[(i + 1) % 3]})];
    Edges out;
    for (const auto& [edge, n] : count)
        if (n == 1) out.insert(edge);
    return out;
}

Polygons polygons_with(const Document& document, const Points& points) {
    Polygons out;
    document.polygons().each([&](Id id, const Polygon& p) {
        if (std::all_of(p.at.begin(), p.at.end(), [&](const Vec3i& v) { return points.contains({p.object, v}); }))
            out.push_back(id);
    });
    return out;
}

Polygons polygons_at(const Document& document, const Points& points) {
    Polygons out;
    each_corner(const_cast<Document&>(document), points, [&](Id id, unsigned) { out.push_back(id); });
    return out;
}

// ---- choosing -------------------------------------------------------------------------------------------------------

std::optional<Id> other_half(const Document& document, Id polygon) {
    const Polygon* p = document.polygons().find(polygon);
    if (p == nullptr) return std::nullopt;
    std::size_t longest = 0;
    double most = -1.0;
    for (std::size_t i = 0; i < 3; ++i) {
        const double l = length(to_double(p->at[(i + 1) % 3]) - to_double(p->at[i]));
        if (l > most) most = l, longest = i;
    }
    const Vec3i a = p->at[longest], b = p->at[(longest + 1) % 3];
    std::optional<Id> found;
    document.polygons().each([&](Id id, const Polygon& other) {
        if (id == polygon || found || other.object != p->object || !alike(*p, other)) return;
        for (std::size_t i = 0; i < 3; ++i) {
            // It runs along the shared edge the other way.
            if (other.at[i] == b && other.at[(i + 1) % 3] == a && in_one_plane(*p, other)) {
                const double own = length(to_double(a) - to_double(b));
                double its = 0.0;
                for (std::size_t j = 0; j < 3; ++j)
                    its = std::max(its, length(to_double(other.at[(j + 1) % 3]) - to_double(other.at[j])));
                if (its <= own + 1.0) found = id;
            }
        }
    });
    return found;
}

Polygons linked(const Document& document, const Polygons& seed, bool flat, bool same) {
    const EdgeIndex index = edge_index(document);
    std::set<Id> reached(seed.begin(), seed.end());
    std::deque<Id> open(seed.begin(), seed.end());
    while (!open.empty()) {
        const Id id = open.front();
        open.pop_front();
        const Polygon* p = document.polygons().find(id);
        if (p == nullptr) continue;
        for (std::size_t i = 0; i < 3; ++i) {
            const auto it = index.find(edge_of({p->object, p->at[i]}, {p->object, p->at[(i + 1) % 3]}));
            if (it == index.end()) continue;
            for (const Id next : it->second) {
                if (reached.contains(next)) continue;
                const Polygon& q = document.polygons()[next];
                if ((flat && !in_one_plane(*p, q)) || (same && !alike(*p, q))) continue;
                reached.insert(next);
                open.push_back(next);
            }
        }
    }
    return {reached.begin(), reached.end()};
}

// ---- shape ----------------------------------------------------------------------------------------------------------

void transform_points(Document& document, const Points& points, const Matrix3& matrix, const Vec3d& pivot,
                      const Vec3d& by) {
    each_corner(document, points, [&](Id id, unsigned corners) {
        const Vec3i origin = document.origin_of(document.polygons()[id]);
        Polygon& p = document.change<Polygon>(id);
        for (std::size_t i = 0; i < 3; ++i)
            if ((corners >> i & 1) != 0) p.at[i] = moved(p.at[i], origin, matrix, pivot, by);
        if (corners == 7 && determinant(matrix) < 0.0) turn_over(p);
    });
}

void transform_polygons(Document& document, const Polygons& polygons, const Matrix3& matrix, const Vec3d& pivot,
                        const Vec3d& by) {
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        const Vec3i origin = document.origin_of(document.polygons()[id]);
        Polygon& p = document.change<Polygon>(id);
        for (Vec3i& v : p.at) v = moved(v, origin, matrix, pivot, by);
        if (determinant(matrix) < 0.0) turn_over(p);
    }
}

Polygons duplicate(Document& document, const Polygons& polygons) {
    Polygons out;
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        Polygon copy = document.polygons()[id];
        copy.source = -1;
        out.push_back(document.add(std::move(copy)));
    }
    return out;
}

void remove(Document& document, const Polygons& polygons) {
    for (const Id id : polygons)
        if (document.polygons().has(id)) document.remove<Polygon>(id);
}

namespace {

// A wall between an edge and its copy `by` away. `front`: the edge runs a -> b in the face it continues.
void add_side(Document& document, const Polygon& like, const Vec3i& a, const Vec3i& b, const Vec3i& by, double texels,
              Polygons& made) {
    const Vec3i origin = document.origin_of(like);
    for (const std::array<Vec3i, 3>& t : {std::array<Vec3i, 3>{a, b, b + by}, {a, b + by, a + by}}) {
        Polygon p = like;
        p.source = -1;
        p.at = t;
        p.colours = {like.colours[0], like.colours[0], like.colours[0]};
        if (without_area(p)) continue;
        lay_flat(p, origin, texels, {0.0, 0.0});
        made.push_back(document.add(std::move(p)));
    }
}

}  // namespace

Polygons extrude(Document& document, const Polygons& polygons, const Vec3i& by) {
    if (by == Vec3i{}) return {};
    struct Side {
        Polygon like;
        Vec3i a, b;
    };
    std::map<Edge, int> count;
    std::vector<Side> sides;
    for (const Id id : polygons) {
        const Polygon* p = document.polygons().find(id);
        if (p == nullptr) continue;
        for (std::size_t i = 0; i < 3; ++i) {
            ++count[edge_of({p->object, p->at[i]}, {p->object, p->at[(i + 1) % 3]})];
            sides.push_back({*p, p->at[i], p->at[(i + 1) % 3]});
        }
    }
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        for (Vec3i& v : document.change<Polygon>(id).at) v = v + by;
    }
    Polygons made;
    for (const Side& s : sides) {
        if (count[edge_of({s.like.object, s.a}, {s.like.object, s.b})] != 1) continue;
        const double density = texel_density(s.like);
        add_side(document, s.like, s.a, s.b, by, density > 0.0 ? density : 1.0 / 16, made);
    }
    return made;
}

Polygons extrude(Document& document, const Edges& edges, const Vec3i& by, Edges* moved_edges) {
    Polygons made;
    if (by == Vec3i{}) return made;
    const EdgeIndex index = edge_index(document);
    for (const Edge& e : edges) {
        Polygon like;
        like.object = e.a.object;
        Vec3i a = e.a.at, b = e.b.at;
        double density = 1.0 / 16;
        if (const auto it = index.find(e); it != index.end() && !it->second.empty()) {
            like = document.polygons()[it->second.front()];
            density = texel_density(like) > 0.0 ? texel_density(like) : density;
            for (std::size_t i = 0; i < 3; ++i)  // goes on where the face ends: the edge the other way round
                if (like.at[i] == a && like.at[(i + 1) % 3] == b) {
                    std::swap(a, b);
                    break;
                }
        }
        add_side(document, like, a, b, by, density, made);
        if (moved_edges != nullptr) moved_edges->insert(edge_of({e.a.object, e.a.at + by}, {e.b.object, e.b.at + by}));
    }
    return made;
}

void flip(Document& document, const Polygons& polygons) {
    for (const Id id : polygons)
        if (document.polygons().has(id)) turn_over(document.change<Polygon>(id));
}

void mirror(Document& document, const Polygons& polygons, int axis, std::int32_t at) {
    const Vec3d pivot{static_cast<double>(at), static_cast<double>(at), static_cast<double>(at)};
    transform_polygons(document, polygons, scaling(axis == 0 ? -1 : 1, axis == 1 ? -1 : 1, axis == 2 ? -1 : 1), pivot,
                       {});
}

namespace {

struct Corner {
    Vec3i at;
    Texel uv;
    Rgb8 colour;
};
Corner corner_of(const Polygon& p, std::size_t i) { return {p.at[i], p.uv[i], p.colours[i]}; }
Corner between(const Polygon& p, std::size_t i, std::size_t j, double t) {
    // The same place whichever polygon asks.
    if (VecLess{}(p.at[j], p.at[i])) std::swap(i, j), t = 1.0 - t;
    const auto mix = [t](double a, double b) { return whole(a + (b - a) * t); };
    const auto byte = [&](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>(std::clamp(mix(a, b), 0, 255));
    };
    return {{mix(p.at[i].x, p.at[j].x), mix(p.at[i].y, p.at[j].y), mix(p.at[i].z, p.at[j].z)},
            {mix(p.uv[i].u, p.uv[j].u), mix(p.uv[i].v, p.uv[j].v)},
            {byte(p.colours[i].r, p.colours[j].r), byte(p.colours[i].g, p.colours[j].g),
             byte(p.colours[i].b, p.colours[j].b)}};
}
Polygon with_corners(const Polygon& like, const Corner& a, const Corner& b, const Corner& c) {
    Polygon p = like;
    p.source = -1;
    p.at = {a.at, b.at, c.at};
    p.uv = {a.uv, b.uv, c.uv};
    p.colours = {a.colour, b.colour, c.colour};
    return p;
}

}  // namespace

Polygons subdivide(Document& document, const Polygons& polygons) {
    const std::set<Id> chosen(polygons.begin(), polygons.end());
    const Edges cut = edges_of(document, polygons);
    Polygons out;
    const Points points = points_of(document, polygons);
    for (const Id id : polygons_at(document, points)) {
        const Polygon p = document.polygons()[id];
        std::array<bool, 3> split{};
        int count = 0;
        for (std::size_t i = 0; i < 3; ++i) {
            split[i] = cut.contains(edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]}));
            count += split[i];
        }
        if (count == 0) continue;
        const Corner a = corner_of(p, 0), b = corner_of(p, 1), c = corner_of(p, 2);
        std::vector<Polygon> pieces;
        if (count == 3) {
            const Corner ab = between(p, 0, 1, 0.5), bc = between(p, 1, 2, 0.5), ca = between(p, 2, 0, 0.5);
            pieces = {with_corners(p, a, ab, ca), with_corners(p, ab, b, bc), with_corners(p, ca, bc, c),
                      with_corners(p, ab, bc, ca)};
        } else {
            // Turned so that the edge 0-1 is cut (one), or 0-1 and 1-2 are (two).
            std::size_t first = 0;
            while (!(split[first] && (count == 1 || split[(first + 1) % 3]))) ++first;
            const std::size_t i = first, j = (first + 1) % 3, k = (first + 2) % 3;
            const Corner ci = corner_of(p, i), cj = corner_of(p, j), ck = corner_of(p, k), m = between(p, i, j, 0.5);
            if (count == 1) {
                pieces = {with_corners(p, ci, m, ck), with_corners(p, m, cj, ck)};
            } else {
                const Corner n = between(p, j, k, 0.5);
                pieces = {with_corners(p, m, cj, n), with_corners(p, ci, m, n), with_corners(p, ci, n, ck)};
            }
        }
        const bool wanted = chosen.contains(id);
        document.remove<Polygon>(id);
        for (Polygon& piece : pieces) {
            const Id made = document.add(std::move(piece));
            if (wanted) out.push_back(made);
        }
    }
    return out;
}

Point split_edge(Document& document, const Edge& edge, double t) {
    Point made{edge.a.object, edge.a.at};
    for (const Id id : polygons_at(document, {edge.a})) {
        const Polygon p = document.polygons()[id];
        for (std::size_t i = 0; i < 3; ++i) {
            const std::size_t j = (i + 1) % 3, k = (i + 2) % 3;
            if (edge_of({p.object, p.at[i]}, {p.object, p.at[j]}) != edge) continue;
            const bool forward = p.at[i] == edge.a.at;
            const Corner m = between(p, i, j, forward ? t : 1.0 - t);
            made.at = m.at;
            document.remove<Polygon>(id);
            document.add(with_corners(p, corner_of(p, i), m, corner_of(p, k)));
            document.add(with_corners(p, m, corner_of(p, j), corner_of(p, k)));
            break;
        }
    }
    return made;
}

int weld(Document& document, const Points& points, std::int32_t distance) {
    std::map<Point, Point> onto;
    std::vector<Point> kept;
    for (const Point& p : points) {
        const auto near = std::find_if(kept.begin(), kept.end(), [&](const Point& k) {
            return k.object == p.object && length(to_double(k.at) - to_double(p.at)) <= distance;
        });
        if (near == kept.end())
            kept.push_back(p);
        else
            onto[p] = *near;
    }
    if (onto.empty()) return 0;
    Points moving;
    for (const auto& [from, to] : onto) moving.insert(from);
    Polygons flat;
    each_corner(document, moving, [&](Id id, unsigned corners) {
        Polygon& p = document.change<Polygon>(id);
        for (std::size_t i = 0; i < 3; ++i)
            if ((corners >> i & 1) != 0) p.at[i] = onto.at({p.object, p.at[i]}).at;
        if (without_area(p)) flat.push_back(id);
    });
    remove(document, flat);
    return static_cast<int>(onto.size());
}

void merge(Document& document, const Points& points, const Vec3i& at) {
    Polygons flat;
    each_corner(document, points, [&](Id id, unsigned corners) {
        const Vec3i origin = document.origin_of(document.polygons()[id]);
        Polygon& p = document.change<Polygon>(id);
        for (std::size_t i = 0; i < 3; ++i)
            if ((corners >> i & 1) != 0) p.at[i] = at - origin;
        if (without_area(p)) flat.push_back(id);
    });
    remove(document, flat);
}

Polygons fill(Document& document, const std::vector<Point>& corners, const Vec3d& towards, const Polygon& like) {
    Polygons made;
    if (corners.size() < 3 || corners.size() > 4) return made;
    Shape shape;
    shape.object = corners[0].object;
    shape.like = like;
    const double density = texel_density(like);
    if (density > 0.0) shape.texels = density;
    Polygon probe = like;
    probe.object = shape.object;
    const Vec3i origin = document.origin_of(probe);
    std::array<Vec3i, 4> at;
    for (std::size_t i = 0; i < 4; ++i) at[i] = corners[std::min(i, corners.size() - 1)].at + origin;
    if (corners.size() == 4) {
        // In the order in which the outline does not cross itself.
        const auto crosses = [&](std::size_t a, std::size_t b, std::size_t c, std::size_t d) {
            const Vec3d n = cross(to_double(at[b]) - to_double(at[a]), to_double(at[c]) - to_double(at[a]));
            const Vec3d m = cross(to_double(at[c]) - to_double(at[a]), to_double(at[d]) - to_double(at[a]));
            return dot(n, m) < 0.0;
        };
        if (crosses(0, 1, 2, 3)) {
            std::swap(at[2], at[3]);
            if (crosses(0, 1, 2, 3)) std::swap(at[2], at[3]), std::swap(at[1], at[2]);
        }
    }
    add_quad(document, shape, at, towards, made);
    return made;
}

void snap_points(Document& document, const Points& points, std::int32_t step) {
    if (step <= 1) return;
    const auto snap = [step](std::int32_t v) {
        return static_cast<std::int32_t>(std::floor(static_cast<double>(v) / step + 0.5)) * step;
    };
    each_corner(document, points, [&](Id id, unsigned corners) {
        const Vec3i origin = document.origin_of(document.polygons()[id]);
        Polygon& p = document.change<Polygon>(id);
        for (std::size_t i = 0; i < 3; ++i) {
            if ((corners >> i & 1) == 0) continue;
            const Vec3i at = p.at[i] + origin;
            p.at[i] = Vec3i{snap(at.x), snap(at.y), snap(at.z)} - origin;
        }
    });
}

// ---- new shapes -----------------------------------------------------------------------------------------------------

Polygons add_plane(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, bool up) {
    const Box b = box_of(from, to);
    Polygons made;
    add_grid(document, shape, {b.low.x, from.y, b.low.z}, {b.high.x - b.low.x, 0, 0}, {0, 0, b.high.z - b.low.z},
             {0.0, up ? -1.0 : 1.0, 0.0}, made);
    return made;
}

Polygons add_wall(Document& document, const Shape& shape, const Vec3i& a, const Vec3i& b, std::int32_t height) {
    Polygons made;
    const Vec3i way = b - a;
    add_grid(document, shape, a, way, {0, -height, 0}, {static_cast<double>(-way.z), 0.0, static_cast<double>(way.x)},
             made);
    return made;
}

Polygons add_box(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, bool inside) {
    const Box b = box_of(from, to);
    const Vec3i size = b.high - b.low;
    const Vec3i x{size.x, 0, 0}, y{0, size.y, 0}, z{0, 0, size.z};
    const double out = inside ? -1.0 : 1.0;
    Polygons made;
    add_grid(document, shape, b.low, x, z, {0, -out, 0}, made);
    add_grid(document, shape, b.low + y, x, z, {0, out, 0}, made);
    add_grid(document, shape, b.low, x, y, {0, 0, -out}, made);
    add_grid(document, shape, b.low + z, x, y, {0, 0, out}, made);
    add_grid(document, shape, b.low, z, y, {-out, 0, 0}, made);
    add_grid(document, shape, b.low + x, z, y, {out, 0, 0}, made);
    return made;
}

Polygons add_stairs(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, int turns, int steps) {
    const Box b = box_of(from, to);
    steps = std::clamp(steps, 1, 200);
    // Worked out along +x and brought to the direction afterwards.
    const bool along_z = turns % 2 != 0, back = turns >= 2;
    const std::int32_t run = along_z ? b.high.z - b.low.z : b.high.x - b.low.x;
    const std::int32_t width = along_z ? b.high.x - b.low.x : b.high.z - b.low.z;
    const std::int32_t rise = b.high.y - b.low.y;
    const auto place = [&](std::int32_t forward, std::int32_t up, std::int32_t side) {
        const std::int32_t f = back ? run - forward : forward;
        return along_z ? Vec3i{b.low.x + side, b.high.y - up, b.low.z + f}
                       : Vec3i{b.low.x + f, b.high.y - up, b.low.z + side};
    };
    const auto direction = [&](double forward, double up, double side) {
        const double f = back ? -forward : forward;
        return along_z ? Vec3d{side, -up, f} : Vec3d{f, -up, side};
    };
    const auto part = [&](std::int32_t whole_size, int n) {
        return static_cast<std::int32_t>(std::int64_t{whole_size} * n / steps);
    };
    Polygons made;
    for (int n = 0; n < steps; ++n) {
        const std::int32_t f0 = part(run, n), f1 = part(run, n + 1), h0 = part(rise, n), h1 = part(rise, n + 1);
        const auto grid = [&](Vec3i a, Vec3i u, Vec3i v, Vec3d towards) {
            add_grid(document, shape, a, u - a, v - a, towards, made);
        };
        grid(place(f0, h0, 0), place(f0, h0, width), place(f0, h1, 0), direction(-1, 0, 0));
        grid(place(f0, h1, 0), place(f0, h1, width), place(f1, h1, 0), direction(0, 1, 0));
        grid(place(f0, 0, 0), place(f1, 0, 0), place(f0, h1, 0), direction(0, 0, -1));
        grid(place(f0, 0, width), place(f1, 0, width), place(f0, h1, width), direction(0, 0, 1));
    }
    add_grid(document, shape, place(run, 0, 0), place(run, 0, width) - place(run, 0, 0),
             place(run, rise, 0) - place(run, 0, 0), direction(1, 0, 0), made);
    return made;
}

Polygons add_ramp(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, int turns) {
    const Box b = box_of(from, to);
    const bool along_z = turns % 2 != 0, back = turns >= 2;
    const std::int32_t run = along_z ? b.high.z - b.low.z : b.high.x - b.low.x;
    const std::int32_t width = along_z ? b.high.x - b.low.x : b.high.z - b.low.z;
    const std::int32_t rise = b.high.y - b.low.y;
    const auto place = [&](std::int32_t forward, std::int32_t up, std::int32_t side) {
        const std::int32_t f = back ? run - forward : forward;
        return along_z ? Vec3i{b.low.x + side, b.high.y - up, b.low.z + f}
                       : Vec3i{b.low.x + f, b.high.y - up, b.low.z + side};
    };
    const auto direction = [&](double forward, double up, double side) {
        const double f = back ? -forward : forward;
        return along_z ? Vec3d{side, -up, f} : Vec3d{f, -up, side};
    };
    Polygons made;
    const Vec3i foot = place(0, 0, 0);
    add_grid(document, shape, foot, place(0, 0, width) - foot, place(run, rise, 0) - foot, direction(-0.1, 1, 0), made);
    add_grid(document, shape, place(run, 0, 0), place(run, 0, width) - place(run, 0, 0),
             place(run, rise, 0) - place(run, 0, 0), direction(1, 0, 0), made);
    for (const std::int32_t side : {0, width})
        add_quad(document, shape, {place(0, 0, side), place(run, 0, side), place(run, rise, side), place(0, 0, side)},
                 direction(0, 0, side == 0 ? -1 : 1), made);
    return made;
}

Polygons add_cylinder(Document& document, const Shape& shape, const Vec3i& foot, std::int32_t radius,
                      std::int32_t height, int sides) {
    sides = std::clamp(sides, 3, 64);
    const auto rim = [&](int n, std::int32_t up) {
        const double a = 2.0 * std::numbers::pi * (n % sides) / sides;
        return Vec3i{foot.x + whole(std::cos(a) * radius), foot.y - up, foot.z + whole(std::sin(a) * radius)};
    };
    const double around = 2.0 * radius * std::sin(std::numbers::pi / sides) * shape.texels;
    Polygons made;
    for (int n = 0; n < sides; ++n) {
        const Vec3i a = rim(n, 0), b = rim(n + 1, 0);
        const double middle = 2.0 * std::numbers::pi * (n + 0.5) / sides;
        const std::size_t before = made.size();
        add_grid(document, shape, a, b - a, {0, -height, 0}, {std::cos(middle), 0.0, std::sin(middle)}, made);
        // The picture goes on around the corner.
        const Vec3i origin = document.origin_of(made_like(shape));
        for (std::size_t i = before; i < made.size(); ++i) {
            Polygon& p = document.change<Polygon>(made[i]);
            if (p.type == fmt::PolygonType::Gouraud) continue;
            for (std::size_t c = 0; c < 3; ++c) {
                const bool at_start = p.at[c].x + origin.x == a.x && p.at[c].z + origin.z == a.z;
                p.uv[c] = {whole(around * (sides - n - (at_start ? 0 : 1))),
                           whole((p.at[c].y + origin.y) * shape.texels)};
            }
        }
        for (const std::int32_t up : {height, 0})
            add_quad(document, shape, {Vec3i{foot.x, foot.y - up, foot.z}, rim(n, up), rim(n + 1, up), rim(n + 1, up)},
                     {0.0, up != 0 ? -1.0 : 1.0, 0.0}, made);
    }
    return made;
}

// ---- texture coordinates --------------------------------------------------------------------------------------------

void uv_planar(Document& document, const Polygons& polygons, double texels, TexelD offset) {
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        const Vec3i origin = document.origin_of(document.polygons()[id]);
        lay_flat(document.change<Polygon>(id), origin, texels, offset);
    }
}

UvBox uv_box(const Document& document, const Polygons& polygons) {
    UvBox box;
    bool first = true;
    for (const Id id : polygons) {
        const Polygon* p = document.polygons().find(id);
        if (p == nullptr) continue;
        for (const Texel& t : p->uv) {
            const TexelD at{static_cast<double>(t.u), static_cast<double>(t.v)};
            if (first) box = {at, at}, first = false;
            for (std::size_t i = 0; i < 2; ++i) {
                box.low[i] = std::min(box.low[i], at[i]);
                box.high[i] = std::max(box.high[i], at[i]);
            }
        }
    }
    return box;
}

void uv_fit(Document& document, const Polygons& polygons, TexelD from, TexelD to) {
    // Pieces that show the picture in many directions are laid flat first, else there is no rectangle to fit.
    const UvBox box = uv_box(document, polygons);
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        for (Texel& t : document.change<Polygon>(id).uv) {
            const auto fit = [&](std::int32_t v, std::size_t i) {
                const double size = box.high[i] - box.low[i];
                return whole(size > 0.0 ? from[i] + (v - box.low[i]) / size * (to[i] - from[i]) : from[i]);
            };
            t = {fit(t.u, 0), fit(t.v, 1)};
        }
    }
}

void uv_transform(Document& document, const Polygons& polygons, TexelD move, double degrees, TexelD scale) {
    const UvBox box = uv_box(document, polygons);
    const double mu = (box.low[0] + box.high[0]) / 2, mv = (box.low[1] + box.high[1]) / 2;
    const double a = degrees * std::numbers::pi / 180.0, c = std::cos(a), s = std::sin(a);
    for (const Id id : polygons) {
        if (!document.polygons().has(id)) continue;
        for (Texel& t : document.change<Polygon>(id).uv) {
            const double u = (t.u - mu) * scale[0], v = (t.v - mv) * scale[1];
            t = {whole(mu + u * c - v * s + move[0]), whole(mv + u * s + v * c + move[1])};
        }
    }
}

double texel_density(const Polygon& p) {
    const double shape = area(p);
    if (shape < 1.0) return 0.0;
    const double du1 = p.uv[1].u - p.uv[0].u, dv1 = p.uv[1].v - p.uv[0].v, du2 = p.uv[2].u - p.uv[0].u,
                 dv2 = p.uv[2].v - p.uv[0].v;
    return std::sqrt(std::abs(du1 * dv2 - du2 * dv1) * 0.5 / shape);
}

int uv_continue(Document& document, Id from, const Polygons& polygons) {
    // For each polygon the picture as a function of the place: uv = base + (p - origin) along two vectors in its plane.
    struct Lay {
        Vec3d origin, u, v;
        double base_u, base_v;
    };
    const auto lay_of = [](const Polygon& p, const std::array<TexelD, 3>& uv) -> std::optional<Lay> {
        const Vec3d a = to_double(p.at[0]), e1 = to_double(p.at[1]) - a, e2 = to_double(p.at[2]) - a;
        const double d11 = dot(e1, e1), d12 = dot(e1, e2), d22 = dot(e2, e2), det = d11 * d22 - d12 * d12;
        if (det < 1e-6) return std::nullopt;
        const auto gradient = [&](std::size_t i) {
            const double g1 = uv[1][i] - uv[0][i], g2 = uv[2][i] - uv[0][i];
            return e1 * ((g1 * d22 - g2 * d12) / det) + e2 * ((g2 * d11 - g1 * d12) / det);
        };
        return Lay{a, gradient(0), gradient(1), uv[0][0], uv[0][1]};
    };
    const Polygon* first = document.polygons().find(from);
    if (first == nullptr) return 0;
    std::array<TexelD, 3> uv;
    for (std::size_t i = 0; i < 3; ++i)
        uv[i] = {static_cast<double>(first->uv[i].u), static_cast<double>(first->uv[i].v)};
    std::map<Id, Lay> laid;
    if (const auto lay = lay_of(*first, uv)) laid.emplace(from, *lay);
    std::set<Id> wanted(polygons.begin(), polygons.end());
    wanted.erase(from);
    std::map<Edge, Polygons> index;
    for (const Id id : wanted)
        if (const Polygon* p = document.polygons().find(id))
            for (std::size_t i = 0; i < 3; ++i)
                index[edge_of({p->object, p->at[i]}, {p->object, p->at[(i + 1) % 3]})].push_back(id);
    std::deque<Id> open{from};
    int reached = 0;
    while (!open.empty()) {
        const Id id = open.front();
        open.pop_front();
        const auto known = laid.find(id);
        if (known == laid.end()) continue;
        const Polygon p = document.polygons()[id];
        const Vec3d n = unit(inward(p.at));
        for (std::size_t i = 0; i < 3; ++i) {
            const Edge edge = edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]});
            const auto neighbours = index.find(edge);
            if (neighbours == index.end()) continue;
            for (const Id next : neighbours->second) {
                if (laid.contains(next)) continue;
                const Polygon q = document.polygons()[next];
                const Vec3d m = unit(inward(q.at)), hinge = unit(to_double(edge.b.at) - to_double(edge.a.at));
                const Vec3d at = to_double(edge.a.at);
                // Directions across the hinge within each plane; unfolding takes one to the other.
                const Vec3d across_q = cross(m, hinge), across_p = cross(n, hinge);
                std::array<TexelD, 3> its;
                for (std::size_t c = 0; c < 3; ++c) {
                    const Vec3d d = to_double(q.at[c]) - at;
                    const Vec3d flat = at + hinge * dot(d, hinge) + across_p * dot(d, across_q);
                    const Vec3d r = flat - known->second.origin;
                    its[c] = {known->second.base_u + dot(r, known->second.u),
                              known->second.base_v + dot(r, known->second.v)};
                }
                Polygon& change = document.change<Polygon>(next);
                for (std::size_t c = 0; c < 3; ++c) change.uv[c] = {whole(its[c][0]), whole(its[c][1])};
                change.texture = p.texture;
                change.type = p.type;
                if (const auto lay = lay_of(q, its)) laid.emplace(next, *lay);
                ++reached;
                open.push_back(next);
            }
        }
    }
    return reached;
}

// ---- drawing and collision ------------------------------------------------------------------------------------------

void change_each(Document& document, const Polygons& polygons, const std::function<void(Polygon&)>& change) {
    for (const Id id : polygons)
        if (document.polygons().has(id)) change(document.change<Polygon>(id));
}

void set_texture(Document& document, const Polygons& polygons, Id texture) {
    change_each(document, polygons, [&](Polygon& p) {
        const bool had_none = !p.textured();
        p.texture = texture;
        if (texture == kNone) {
            p.type = fmt::PolygonType::Gouraud;
            return;
        }
        p.visible = true;
        if (p.type == fmt::PolygonType::Gouraud) p.type = fmt::PolygonType::TexturedGouraud;
        if (had_none && p.uv[0] == p.uv[1] && p.uv[1] == p.uv[2])
            lay_flat(p, document.origin_of(p), 1.0 / 16, {0.0, 0.0});
    });
}

void set_colour(Document& document, const Points& points, Rgb8 colour, double share) {
    each_corner(document, points, [&](Id id, unsigned corners) {
        if (!document.polygons()[id].visible) return;
        Polygon& p = document.change<Polygon>(id);
        const auto mix = [share](std::uint8_t from, std::uint8_t to) {
            return static_cast<std::uint8_t>(
                std::clamp(whole(from + (static_cast<double>(to) - from) * share), 0, 255));
        };
        for (std::size_t i = 0; i < 3; ++i)
            if ((corners >> i & 1) != 0)
                p.colours[i] = {mix(p.colours[i].r, colour.r), mix(p.colours[i].g, colour.g),
                                mix(p.colours[i].b, colour.b)};
    });
}

void light(Document& document, const Polygons& polygons, const Vec3d& towards, double around, double directed) {
    const Vec3d way = unit(towards);
    change_each(document, polygons, [&](Polygon& p) {
        const double value = around + directed * std::max(0.0, dot(facing(p), way));
        const auto byte = static_cast<std::uint8_t>(std::clamp(whole(value), 0, 255));
        p.colours = {Rgb8{byte, byte, byte}, Rgb8{byte, byte, byte}, Rgb8{byte, byte, byte}};
    });
}

std::optional<double> ray_triangle(const Vec3d& origin, const Vec3d& direction, const std::array<Vec3d, 3>& t,
                                   bool both_sides) {
    const Vec3d e1 = t[1] - t[0], e2 = t[2] - t[0], h = cross(direction, e2);
    const double det = dot(e1, h);
    // The cross product of the edges points into the solid: seen from the front the ray goes along it.
    if (std::abs(det) < 1e-9 || (!both_sides && det > 0.0)) return std::nullopt;
    const Vec3d s = origin - t[0];
    const double u = dot(s, h) / det;
    if (u < 0.0 || u > 1.0) return std::nullopt;
    const Vec3d q = cross(s, e1);
    const double v = dot(direction, q) / det;
    if (v < 0.0 || u + v > 1.0) return std::nullopt;
    const double distance = dot(e2, q) / det;
    return distance > 0.0 ? std::optional(distance) : std::nullopt;
}

}  // namespace blasto::editor
