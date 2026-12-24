// What is chosen in a level, and moving, turning and sizing it as one thing.
#pragma once

#include "editor/document/document.h"
#include "editor/document/geometry.h"

#include <optional>
#include <set>
#include <vector>

namespace blasto::editor {

// Things, or parts of the geometry: a tool works on what its mode shows, so both can be there at once.
struct Selection {
    std::set<Ref> things;  // everything but polygons
    std::set<Id> polygons;
    Edges edges;
    Points points;

    bool empty() const { return things.empty() && no_geometry(); }
    bool no_geometry() const { return polygons.empty() && edges.empty() && points.empty(); }
    void clear() { *this = {}; }
    void clear_geometry() { polygons.clear(), edges.clear(), points.clear(); }
    Polygons polygon_list() const { return {polygons.begin(), polygons.end()}; }
    // The corners that move: of the polygons, the edges and the single ones.
    Points corners(const Document& document) const;
    // Leaves out what is no longer there.
    void prune(const Document& document);
};

struct Bounds {
    Vec3d low{1e30, 1e30, 1e30}, high{-1e30, -1e30, -1e30};
    bool valid() const { return low.x <= high.x; }
    void add(const Vec3d& at);
    void add(const Bounds& other) {
        if (other.valid()) add(other.low), add(other.high);
    }
    Vec3d middle() const { return (low + high) * 0.5; }
    Vec3d size() const { return high - low; }
};
// `with_polygons`: an object is as large as its polygons, else a point.
Bounds bounds_of(const Document& document, const Selection& selection, bool with_polygons = true);

struct TransformOptions {
    bool path_goes_along = true;  // the marks of a moving object keep their place relative to it
    bool attached = true;         // corners take along the polygons beside the chosen ones
};

// A change of place that is worked out from where everything stood at the beginning, however often it is applied: a
// drag of the mouse, or one command.
class Transform {
public:
    Transform(const Document& document, const Selection& selection, const TransformOptions& options);

    bool empty() const { return things_.empty() && corners_.empty() && objects_.empty(); }
    // p' = pivot + matrix * (p - pivot) + by. `turn`: how far about the upright axis, in degrees as turn_about(1, ...)
    // counts, for what has only a yaw.
    void apply(Document& document, const Matrix3& matrix, const Vec3d& pivot, const Vec3d& by, double turn = 0.0) const;

private:
    struct Thing {
        Ref ref;
        Vec3i at;
        std::int32_t yaw = 0;
    };
    struct Corner {
        Id polygon = kNone;
        std::uint8_t corner = 0;
        Vec3i at;  // of the level
        Vec3i origin;
    };
    struct WholeObject {
        Id object = kNone;
        Vec3i at;
        std::vector<Corner> corners;  // `at` relative to the object
    };
    std::vector<Thing> things_;
    std::vector<Corner> corners_;
    std::vector<WholeObject> objects_;
};

// The yaw of a thing after a turn, 0..4095.
std::int32_t turned_yaw(std::int32_t yaw, double degrees);

}  // namespace blasto::editor
