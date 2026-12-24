#pragma once

#include "formats/blasto/blf.h"
#include "formats/common/status.h"
#include "formats/open/report.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

// What the build tool of the original did with a level: which polygon lies in which cell, the invisible copies, the
// order of the lists, normals and plane distances. An editor works on loose polygons and lets this make the cells
// (docs/FORMATS.md, "How a level is built").
namespace blasto::open {

// A polygon by itself, in the coordinates of the level (of a model: relative to its centre).
struct LoosePolygon {
    fmt::StaticPolygon polygon;  // `vertices`, `index` and `plane_word` are not used here
    std::array<fmt::Vec3i, 3> corners;
    // Distance of its plane from the origin of the level, as the file had it. Used as long as `polygon.normal` fits the
    // corners: a polygon that was not moved keeps its numbers.
    double plane_distance = 0;
    bool has_plane = false;
};

// Every polygon once. A cell also holds invisible copies of the visible polygons that reach into it from other cells;
// they are left out, and a wall that lies in several cells comes once. `numbers` receives, for each cell and each
// polygon in it, the number of the loose one.
std::vector<LoosePolygon> loose_polygons(const fmt::Level& level,
                                         std::vector<std::vector<std::uint32_t>>* numbers = nullptr);

// Puts polygons into the cells of the level, whose old ones are thrown away. The grid grows when it has to; a level
// without one gets one. Computes what is missing or no longer true. Fails when a polygon cannot be held: too far away
// or too big. Polygons too tall for the collision are cut.
sh::Result<void> build_cells(fmt::Level& level, std::vector<LoosePolygon> polygons, Report* report = nullptr);

// loose_polygons + build_cells: after a change inside the cells. To move or remove polygons, work on the loose ones:
// the copies of a polygon in other cells do not move along with it.
sh::Result<void> rebuild_level(fmt::Level& level, Report* report = nullptr);

// The same for a model: order by type, numbers, normals, planes, and the box when the polygons left it. The box of a
// few models is not the size of their polygons: `measured` is what that size was when the box was right.
sh::Result<void> rebuild_model(fmt::StaticModel& model, Report* report = nullptr, fmt::Vec3i measured = {});
fmt::Vec3i measured_size(const fmt::StaticModel& model);
// Equal but for the rounding of the original's build tool.
bool is_about(const fmt::Vec3i& size, const fmt::Vec3i& other);

// The vertices of a model's polygon around its centre; a text when they are too far from it.
std::optional<std::string> set_vertices(fmt::StaticPolygon& polygon, const std::array<fmt::Vec3i, 3>& corners,
                                        const fmt::Vec3i& centre);

// A normal of the file (32767 = 1.0) for these corners; zero for a triangle without an area.
fmt::Vec3s normal_of(const std::array<fmt::Vec3i, 3>& corners);

// What is left of a polygon that only stops things.
void make_invisible(fmt::StaticPolygon& polygon);

// The corner the vertices of a cell count from. [the build tool: a multiple of 0x4000 below the corner of the cell]
std::int32_t cell_block(std::int32_t origin, std::int32_t cell_size, std::int32_t number);

}  // namespace blasto::open
