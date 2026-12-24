#pragma once

#include "formats/blasto/blf.h"
#include "formats/blasto/nmc.h"
#include "game/state/types.h"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// The files of the levels, read once and then shared by everything: a cache, never part of the state.
namespace blasto {

struct DataSource;
class LevelTable;

// One polygon as the collision sees it. Its number is the one of the polygon in the file (StaticPolygon::index).
struct CollisionTriangle {
    Vec3s normal{};  // 4096 = 1. It points into the solid side: a floor has a positive y
    u16 plane = 0;   // distance; bit 0 = tested as floor or ceiling, bit 1 = tested as wall
    std::array<Vec3s, 3> vertices{};
    u16 flags = 0;  // fmt::polygon_flags; kNoCollision is set on degenerate triangles too
    u8 id = 0;      // which copy of the tagged object
    u8 part = 0;

    s32 surface() const { return flags & 0xF; }
    s32 tag() const { return static_cast<s16>(flags) >> 10; }  // 0 = none
    bool operator==(const CollisionTriangle&) const = default;
};
CollisionTriangle prepare_triangle(const fmt::StaticPolygon& polygon);  // [800595F4]

// The triangles of a cell or a rigid model. The query looks through type 1 visible, type 1 invisible, type 3 visible
// and type 3 invisible in turn: list n is starts[n] .. starts[n + 1], sorted by the y of the first vertex. Water
// follows and is never tested.
struct TriangleLists {
    std::vector<CollisionTriangle> triangles;
    std::array<s32, 5> starts{};
};
TriangleLists make_triangle_lists(const std::vector<fmt::StaticPolygon>& polygons);

struct LevelGeometry {
    std::string name;  // of its files, "SPORT1"
    fmt::Level file;
    std::vector<TriangleLists> cells;  // parallel to file.cells
};

class GeometryCache {
public:
    GeometryCache(const DataSource& data, const LevelTable& table) : data_(data), table_(table) {}

    // Null when the level has no file or it is damaged; error() tells why.
    std::shared_ptr<const LevelGeometry> level(s32 level_id);
    // Null for a level without a placement file: the parts between the levels.
    std::shared_ptr<const fmt::LevelPlacement> placement(s32 level_id);
    // The level or its placements come from a mod.
    bool of_mod(s32 level_id) const;
    // The triangles of a rigid model of the model cache, which keeps the model at its address.
    const TriangleLists& rigid(const fmt::StaticModel& model);
    const std::string& error() const { return error_; }

private:
    const DataSource& data_;
    const LevelTable& table_;
    std::map<s32, std::shared_ptr<const LevelGeometry>> levels_;
    std::map<s32, std::shared_ptr<const fmt::LevelPlacement>> placements_;
    std::unordered_map<const fmt::StaticModel*, TriangleLists> rigid_;
    std::string error_;
};

// The levels of the disc; those of a world, with the ones of mods, are in its LevelTable. "" for a number without one.
std::string_view level_name(s32 level_id);
s32 level_id_from_name(std::string_view name);  // [80055888] -1 = none

}  // namespace blasto
