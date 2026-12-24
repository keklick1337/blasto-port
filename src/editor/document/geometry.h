// Work on the triangles of a document. They have no points of their own in common: a corner is what stands at one place
// of one owner (the level or a moving object), and all triangles with a corner there move together.
//
// Everything here is called while a Document::Edit lives. Triangles keep their numbers when their shape changes.
#pragma once

#include "editor/document/document.h"

#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>

namespace blasto::editor {

struct Point {
    Id object = kNone;
    Vec3i at;  // in the coordinates of the owner
    bool operator<(const Point& o) const { return object != o.object ? object < o.object : VecLess{}(at, o.at); }
    bool operator==(const Point&) const = default;
};
struct Edge {
    Point a, b;  // a < b
    bool operator<(const Edge& o) const { return a == o.a ? b < o.b : a < o.a; }
    bool operator==(const Edge&) const = default;
};
Edge edge_of(Point a, Point b);

using Polygons = std::vector<Id>;
using Points = std::set<Point>;
using Edges = std::set<Edge>;

struct Vec3d {
    double x = 0.0, y = 0.0, z = 0.0;
};
inline Vec3d operator+(const Vec3d& a, const Vec3d& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3d operator-(const Vec3d& a, const Vec3d& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3d operator*(const Vec3d& a, double k) { return {a.x * k, a.y * k, a.z * k}; }
inline double dot(const Vec3d& a, const Vec3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3d cross(const Vec3d& a, const Vec3d& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(const Vec3d& v) { return std::sqrt(dot(v, v)); }
inline Vec3d unit(const Vec3d& v) {
    const double l = length(v);
    return l > 0.0 ? v * (1.0 / l) : Vec3d{};
}
using Matrix3 = std::array<double, 9>;  // row by row
Matrix3 turn_about(int axis, double degrees);
Matrix3 scaling(double x, double y, double z);
inline Vec3d operator*(const Matrix3& m, const Vec3d& v) {
    return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z,
            m[6] * v.x + m[7] * v.y + m[8] * v.z};
}

// The side a polygon is seen from: a unit vector away from the solid.
Vec3d facing(const Polygon& polygon);
double area(const Polygon& polygon);

// Which polygons have a corner at a place, kept up to date by the caller's making it anew.
class Corners {
public:
    explicit Corners(const Document& document);
    const Polygons& at(const Point& point) const;
    const std::map<Point, Polygons>& all() const { return by_point_; }

private:
    std::map<Point, Polygons> by_point_;
};

Points points_of(const Document& document, const Polygons& polygons);
Points points_of(const Edges& edges);
Edges edges_of(const Document& document, const Polygons& polygons);
// The edges of a set that only one of its polygons has.
Edges border_of(const Document& document, const Polygons& polygons);
Polygons polygons_with(const Document& document, const Points& all_of);  // every corner is among them
Polygons polygons_at(const Document& document, const Points& any_of);

// --- choosing
// ----------------------------------------------------------------------------------------------------------

// The other half of a four-sided face: shares the longest edge, lies in the same plane, has the same picture.
std::optional<Id> other_half(const Document& document, Id polygon);
// Everything that hangs together with the seed: over edges, `flat` only in the same plane, `same` only with the same
// picture and flags.
Polygons linked(const Document& document, const Polygons& seed, bool flat, bool same);

// --- shape
// -------------------------------------------------------------------------------------------------------------

// Moves, turns or sizes corners: p' = pivot + matrix * (p - pivot) + by, in the coordinates of the level. Pictures stay
// with the corners.
void transform_points(Document& document, const Points& points, const Matrix3& matrix, const Vec3d& pivot,
                      const Vec3d& by);
// Moves whole polygons away from what they touch.
void transform_polygons(Document& document, const Polygons& polygons, const Matrix3& matrix, const Vec3d& pivot,
                        const Vec3d& by);
Polygons duplicate(Document& document, const Polygons& polygons);
void remove(Document& document, const Polygons& polygons);
// The polygons move by `by` and walls close the gap along their border. The walls.
Polygons extrude(Document& document, const Polygons& polygons, const Vec3i& by);
// A wall from each edge to its copy. The walls; `moved` receives the new edges.
Polygons extrude(Document& document, const Edges& edges, const Vec3i& by, Edges* moved);
void flip(Document& document, const Polygons& polygons);
// Mirrors about a plane across the axis (0 x, 1 y, 2 z); the polygons stay visible from their fronts.
void mirror(Document& document, const Polygons& polygons, int axis, std::int32_t at);
// Each into four; neighbours that share a cut edge are cut too, so no gap opens. What stands in their place.
Polygons subdivide(Document& document, const Polygons& polygons);
// A new corner at the share `t` of the edge, in all polygons that have it.
Point split_edge(Document& document, const Edge& edge, double t = 0.5);
// Corners nearer than `distance` to each other become one. How many went.
int weld(Document& document, const Points& points, std::int32_t distance);
// All to one place; polygons without area go.
void merge(Document& document, const Points& points, const Vec3i& at);
// A face through 3 or 4 corners, seen from the side `towards` is on.
Polygons fill(Document& document, const std::vector<Point>& corners, const Vec3d& towards, const Polygon& like);
// Corners on whole multiples of the step.
void snap_points(Document& document, const Points& points, std::int32_t step);

// --- new shapes
// ----------------------------------------------------------------------------------------------------------

struct Shape {
    Id object = kNone;         // owner; the coordinates below are those of the level
    Polygon like;              // material: type, picture, colours, flags
    double texels = 1.0 / 16;  // of the picture for each unit
};
// A level rectangle, in squares of at most the size of a cell. `up`: seen from above, else from below.
Polygons add_plane(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, bool up = true);
// An upright one from `a` to `b` along the ground, `height` up; seen from the left of a -> b.
Polygons add_wall(Document& document, const Shape& shape, const Vec3i& a, const Vec3i& b, std::int32_t height);
// `inside`: a room, seen from within.
Polygons add_box(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, bool inside = false);
// Rises along +x, +z, -x, -z (turns 0..3) from the height of `from` to that of `to`, closed at the sides.
Polygons add_ramp(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, int turns);
Polygons add_stairs(Document& document, const Shape& shape, const Vec3i& from, const Vec3i& to, int turns, int steps);
Polygons add_cylinder(Document& document, const Shape& shape, const Vec3i& foot, std::int32_t radius,
                      std::int32_t height, int sides);

// --- texture coordinates
// -------------------------------------------------------------------------------------------------

using TexelD = std::array<double, 2>;
// Flat on each polygon: walls upright, floors along x and z, `texels` for each unit, counted from the origin of the
// level, so that neighbours fit together.
void uv_planar(Document& document, const Polygons& polygons, double texels, TexelD offset = {0.0, 0.0});
// The rectangle the polygons cover together comes to lie on that of the picture.
void uv_fit(Document& document, const Polygons& polygons, TexelD from, TexelD to);
// Turned by degrees and scaled about the middle of what they cover, then moved.
void uv_transform(Document& document, const Polygons& polygons, TexelD move, double degrees, TexelD scale);
// The picture of the first goes on over the others, unfolded about the edges they share. How many were reached.
int uv_continue(Document& document, Id from, const Polygons& polygons);
struct UvBox {
    TexelD low{0.0, 0.0}, high{0.0, 0.0};
};
UvBox uv_box(const Document& document, const Polygons& polygons);
double texel_density(const Polygon& polygon);

// --- drawing and collision
// -------------------------------------------------------------------------------------------------

void change_each(Document& document, const Polygons& polygons, const std::function<void(Polygon&)>& change);
void set_texture(Document& document, const Polygons& polygons, Id texture);
// The colour of the corners at these places.
void set_colour(Document& document, const Points& points, Rgb8 colour, double share = 1.0);
// Light from a direction and all around, worked out from the way the polygons face; 128 = the picture as it is.
void light(Document& document, const Polygons& polygons, const Vec3d& towards, double around, double directed);

// --- a ray
// -------------------------------------------------------------------------------------------------------------------

struct Hit {
    Id polygon = kNone;
    double distance = 0.0;  // in lengths of the direction
};
// Whether the ray meets the triangle; from behind only with `both_sides`.
std::optional<double> ray_triangle(const Vec3d& origin, const Vec3d& direction, const std::array<Vec3d, 3>& triangle,
                                   bool both_sides);

inline Vec3d to_double(const Vec3i& v) {
    return {static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z)};
}
Vec3i rounded(const Vec3d& v);

}  // namespace blasto::editor
