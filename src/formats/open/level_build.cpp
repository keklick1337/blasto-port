#include "formats/open/level_build.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>
#include <unordered_map>

namespace blasto::open {
namespace {

using fmt::PolygonType;
using fmt::StaticPolygon;
using fmt::Vec3i;
using fmt::Vec3s;

constexpr std::int32_t kCellSize = 4096;
constexpr std::int32_t kMaxCells = 4096;     // as parse_blf
constexpr std::int64_t kFarthest = 0x7F000;  // the blocks are counted from 0x100000 below; far inside of that
// The lists of a cell are sorted by the first corner, and a query looks 0xA8C units up and down from its own height: a
// taller triangle would be missed there.
constexpr std::int32_t kTallest = 0xA8C;
constexpr std::int32_t kLongest = 16000;  // corners are 16-bit numbers from a block near by
constexpr double kNormalOne = 32768.0;

struct Vec3d {
    double x = 0, y = 0, z = 0;
};

Vec3d cross_of(const std::array<Vec3i, 3>& c) {
    const Vec3d a{double(c[1].x) - c[0].x, double(c[1].y) - c[0].y, double(c[1].z) - c[0].z};
    const Vec3d b{double(c[2].x) - c[0].x, double(c[2].y) - c[0].y, double(c[2].z) - c[0].z};
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

double dot(const Vec3s& n, const Vec3i& p) {
    return (double(n.x) * p.x + double(n.y) * p.y + double(n.z) * p.z) / kNormalOne;
}

// The stored normal still describes the triangle: the corners were rounded to whole units after it was computed, so
// they may lie up to about a unit beside the plane.
bool normal_fits(const Vec3s& n, const std::array<Vec3i, 3>& corners) {
    constexpr double kBeside = 2.0;
    if (n == Vec3s{}) return false;
    const Vec3d cross = cross_of(corners);
    if (cross.x * n.x + cross.y * n.y + cross.z * n.z < 0) return false;
    const double d = dot(n, corners[0]);
    return std::abs(dot(n, corners[1]) - d) <= kBeside && std::abs(dot(n, corners[2]) - d) <= kBeside;
}

// Gives the polygon a normal and a plane when it has none that fits. False: it has no area.
bool complete_plane(LoosePolygon& loose) {
    if (!normal_fits(loose.polygon.normal, loose.corners)) {
        const Vec3s computed = normal_of(loose.corners);
        // The disc has a few triangles without an area, with a normal of their own; the game ignores them.
        if (computed == Vec3s{}) return loose.polygon.normal != Vec3s{};
        loose.polygon.normal = computed;
        loose.has_plane = false;
    }
    if (!loose.has_plane) {
        // With the rounded normal, through the middle: the corners may lie beside the plane a little.
        loose.plane_distance =
            (dot(loose.polygon.normal, loose.corners[0]) + dot(loose.polygon.normal, loose.corners[1]) +
             dot(loose.polygon.normal, loose.corners[2])) /
            3;
        loose.has_plane = true;
    }
    return true;
}

// The plane word for polygons that count from `corner` (x and z of a cell; y counts from 0).
std::uint16_t plane_word(const LoosePolygon& loose, const Vec3i& corner) {
    const double distance = loose.plane_distance - dot(loose.polygon.normal, corner);
    return static_cast<std::uint16_t>(static_cast<std::int64_t>(std::floor(distance + 0.5)));
}

// The other direction. The word has 16 bits; of the distances it can mean the one at the polygon is right.
double plane_distance(const StaticPolygon& polygon, const std::array<Vec3i, 3>& corners, const Vec3i& corner) {
    const Vec3i local{corners[0].x - corner.x, corners[0].y, corners[0].z - corner.z};
    const double word = static_cast<std::int16_t>(polygon.plane_word);
    const double turns = std::floor((dot(polygon.normal, local) - word) / 65536.0 + 0.5);
    return word + turns * 65536.0 + dot(polygon.normal, corner);
}

int list_of(const StaticPolygon& polygon) {
    const int type = polygon.type == PolygonType::Gouraud ? 0 : polygon.type == PolygonType::TexturedGouraud ? 2 : 4;
    return type + (polygon.visible ? 0 : 1);
}

// What a copy has in common with the polygon it is of.
using CopyKey = std::array<std::int32_t, 11>;
struct CopyKeyHash {
    std::size_t operator()(const CopyKey& key) const {
        std::uint64_t h = 0;
        for (const std::int32_t v : key) h = (h ^ static_cast<std::uint32_t>(v)) * 0x9E3779B97F4A7C15ull, h ^= h >> 29;
        return static_cast<std::size_t>(h);
    }
};
CopyKey copy_key(const LoosePolygon& loose) {
    const StaticPolygon& p = loose.polygon;
    CopyKey key{};
    for (std::size_t i = 0; i < 3; ++i) {
        key[i * 3] = loose.corners[i].x;
        key[i * 3 + 1] = loose.corners[i].y;
        key[i * 3 + 2] = loose.corners[i].z;
    }
    key[9] = static_cast<std::int32_t>(p.flags) << 8 | static_cast<std::int32_t>(p.type);
    key[10] = p.instance << 16 | p.part << 8 | p.depth_layer << 4 | p.collision_skip;
    return key;
}

std::int32_t round_down(std::int64_t value, std::int32_t step) {
    const std::int64_t q = value >= 0 ? value / step : -((-value + step - 1) / step);
    return static_cast<std::int32_t>(q * step);
}

// Seen from above, triangle and square touch each other. [found from the files: 99.9 % of all copies]
bool reaches(const std::array<Vec3i, 3>& c, std::int64_t left, std::int64_t front, std::int64_t size) {
    const std::int64_t right = left + size, back = front + size;
    if (std::max({c[0].x, c[1].x, c[2].x}) < left || std::min({c[0].x, c[1].x, c[2].x}) > right ||
        std::max({c[0].z, c[1].z, c[2].z}) < front || std::min({c[0].z, c[1].z, c[2].z}) > back) {
        return false;
    }
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3i& a = c[i];
        const Vec3i& b = c[(i + 1) % 3];
        const Vec3i& other = c[(i + 2) % 3];
        const std::int64_t nx = -(std::int64_t{b.z} - a.z), nz = std::int64_t{b.x} - a.x;
        const auto side = [&](std::int64_t x, std::int64_t z) { return nx * (x - a.x) + nz * (z - a.z); };
        const std::int64_t inner = side(other.x, other.z);
        if (inner == 0) continue;  // upright: a line from above
        const std::array<std::int64_t, 4> square = {side(left, front), side(right, front), side(left, back),
                                                    side(right, back)};
        const auto outside = [&](std::int64_t s) { return inner > 0 ? s < 0 : s > 0; };
        if (std::all_of(square.begin(), square.end(), outside)) return false;
    }
    // An upright triangle: the square lies wholly on one side of its line.
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3i& a = c[i];
        const Vec3i& b = c[(i + 1) % 3];
        const Vec3i& other = c[(i + 2) % 3];
        const std::int64_t nx = -(std::int64_t{b.z} - a.z), nz = std::int64_t{b.x} - a.x;
        const auto side = [&](std::int64_t x, std::int64_t z) { return nx * (x - a.x) + nz * (z - a.z); };
        if ((nx == 0 && nz == 0) || side(other.x, other.z) != 0) continue;
        const std::array<std::int64_t, 4> square = {side(left, front), side(right, front), side(left, back),
                                                    side(right, back)};
        if (std::all_of(square.begin(), square.end(), [](std::int64_t s) { return s > 0; }) ||
            std::all_of(square.begin(), square.end(), [](std::int64_t s) { return s < 0; })) {
            return false;
        }
    }
    return true;
}

std::string place(const Vec3i& p) {
    return "(" + std::to_string(p.x) + ", " + std::to_string(p.y) + ", " + std::to_string(p.z) + ")";
}

std::int64_t length_squared(const Vec3i& a, const Vec3i& b) {
    const std::int64_t x = std::int64_t{a.x} - b.x, y = std::int64_t{a.y} - b.y, z = std::int64_t{a.z} - b.z;
    return x * x + y * y + z * z;
}

// Cuts a polygon at the middle of its longest edge.
std::array<LoosePolygon, 2> cut(const LoosePolygon& whole) {
    std::size_t edge = 0;
    for (std::size_t i = 1; i < 3; ++i) {
        if (length_squared(whole.corners[i], whole.corners[(i + 1) % 3]) >
            length_squared(whole.corners[edge], whole.corners[(edge + 1) % 3])) {
            edge = i;
        }
    }
    const std::size_t next = (edge + 1) % 3;
    const auto middle = [](auto a, auto b) { return static_cast<decltype(a)>((std::int64_t{a} + b) / 2); };
    const Vec3i &a = whole.corners[edge], &b = whole.corners[next];
    const Vec3i at{middle(a.x, b.x), middle(a.y, b.y), middle(a.z, b.z)};
    const auto &ca = whole.polygon.colours[edge], &cb = whole.polygon.colours[next];
    const auto &ta = whole.polygon.uv[edge], &tb = whole.polygon.uv[next];
    std::array<LoosePolygon, 2> parts = {whole, whole};
    for (std::size_t part = 0; part < 2; ++part) {
        const std::size_t corner = part == 0 ? next : edge;
        parts[part].corners[corner] = at;
        parts[part].polygon.colours[corner] = {middle(ca.r, cb.r), middle(ca.g, cb.g), middle(ca.b, cb.b)};
        parts[part].polygon.uv[corner] = {middle(ta.u, tb.u), middle(ta.v, tb.v)};
    }
    return parts;
}

bool too_big(const LoosePolygon& loose, bool was_built) {
    const auto& c = loose.corners;
    const auto extent = [&](std::int32_t Vec3i::* axis) {
        const auto [low, high] = std::minmax({c[0].*axis, c[1].*axis, c[2].*axis});
        return std::int64_t{high} - low;
    };
    if (extent(&Vec3i::x) > kLongest || extent(&Vec3i::z) > kLongest) return true;
    // What the disc has is left alone, though the game does not always find the tall ones.
    return !was_built && extent(&Vec3i::y) > kTallest && loose.polygon.type != PolygonType::Water &&
           loose.polygon.collides();
}

// The square of cells that holds everything; an existing one only grows, by whole cells.
bool fit_grid(fmt::Level& level, const std::vector<LoosePolygon>& polygons) {
    const bool fresh = level.columns <= 0 || level.rows <= 0;
    std::int64_t left = std::numeric_limits<std::int32_t>::max(), front = left, top = left;
    std::int64_t right = std::numeric_limits<std::int32_t>::min(), back = right, bottom = right;
    for (const LoosePolygon& loose : polygons) {
        for (const Vec3i& c : loose.corners) {
            left = std::min<std::int64_t>(left, c.x), right = std::max<std::int64_t>(right, c.x);
            front = std::min<std::int64_t>(front, c.z), back = std::max<std::int64_t>(back, c.z);
            if (!fresh && !loose.polygon.collides()) continue;  // scenery above the level: nobody gets there
            top = std::min<std::int64_t>(top, c.y), bottom = std::max<std::int64_t>(bottom, c.y);
        }
    }
    const auto cells = [](std::int64_t length) { return static_cast<std::int32_t>(length / kCellSize + 1); };
    if (fresh) {
        level.cell_width = level.cell_depth = kCellSize;
        level.columns = level.rows = 0;
        level.origin = {};
        if (polygons.empty()) {
            level.columns = level.rows = 2;
            level.cell_height = kCellSize;
            return true;
        }
        level.origin = {static_cast<std::int32_t>(left), static_cast<std::int32_t>(top),
                        static_cast<std::int32_t>(front)};
        level.columns = cells(right - left);
        level.rows = cells(back - front);
        // As in every file of the disc.
        level.columns += level.columns % 2;
        level.rows += level.rows % 2;
        level.cell_height = static_cast<std::int32_t>(bottom - top + 1);
        return std::int64_t{level.columns} * level.rows <= kMaxCells;
    }
    if (polygons.empty()) return true;
    const auto grow = [](std::int32_t& origin, std::int32_t& count, std::int32_t size, std::int64_t low,
                         std::int64_t high) {
        // A unit or two beside the grid is rounding (the disc has that too).
        constexpr std::int64_t kRounding = 200;
        if (low < origin - kRounding) {
            const std::int32_t more = -round_down(low - origin, size) / size;
            origin -= more * size;
            count += more;
        }
        const std::int64_t end = std::int64_t{origin} + std::int64_t{count} * size;
        if (high > end + kRounding) count += static_cast<std::int32_t>((high - end) / size + 1);
    };
    grow(level.origin.x, level.columns, level.cell_width, left, right);
    grow(level.origin.z, level.rows, level.cell_depth, front, back);
    // Only the height decides whether something is in the level.
    constexpr std::int64_t kHeightRounding = 1;
    if (top < level.origin.y - kHeightRounding || bottom > std::int64_t{level.origin.y} + level.cell_height + 1) {
        const std::int64_t end = std::max<std::int64_t>(std::int64_t{level.origin.y} + level.cell_height, bottom + 1);
        level.origin.y = static_cast<std::int32_t>(std::min<std::int64_t>(level.origin.y, top));
        level.cell_height = static_cast<std::int32_t>(end - level.origin.y);
    }
    return std::int64_t{level.columns} * level.rows <= kMaxCells;
}

}  // namespace

void make_invisible(StaticPolygon& polygon) {
    polygon.visible = false;
    polygon.colours = {};
    polygon.uv = {};
    polygon.texture = -1;
    polygon.translucent = false;
}

std::optional<std::string> set_vertices(StaticPolygon& polygon, const std::array<Vec3i, 3>& corners,
                                        const Vec3i& centre) {
    for (std::size_t c = 0; c < 3; ++c) {
        const Vec3i v{corners[c].x - centre.x, corners[c].y - centre.y, corners[c].z - centre.z};
        constexpr std::int32_t kMost = 32767;
        if (std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)}) > kMost) {
            return "a corner lies more than 32767 units from its centre";
        }
        polygon.vertices[c] = {static_cast<std::int16_t>(v.x), static_cast<std::int16_t>(v.y),
                               static_cast<std::int16_t>(v.z)};
    }
    return std::nullopt;
}

std::int32_t cell_block(std::int32_t origin, std::int32_t cell_size, std::int32_t number) {
    constexpr std::int64_t kBias = 0x100000;
    const std::int64_t corner = std::int64_t{origin} + std::int64_t{cell_size} * number;
    return static_cast<std::int32_t>(((corner + kBias) & ~std::int64_t{0x3FFF}) - kBias);
}

Vec3s normal_of(const std::array<Vec3i, 3>& corners) {
    const Vec3d n = cross_of(corners);
    const double length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (length == 0) return {};
    const auto part = [length](double v) { return static_cast<std::int16_t>(std::lround(v / length * 32767.0)); };
    return {part(n.x), part(n.y), part(n.z)};
}

std::vector<LoosePolygon> loose_polygons(const fmt::Level& level, std::vector<std::vector<std::uint32_t>>* numbers) {
    std::vector<LoosePolygon> out;
    struct Known {
        std::vector<std::pair<std::int32_t, std::uint32_t>> visible;  // cell and number
        std::vector<std::uint32_t> walls;
        std::int32_t cell = -1;  // the one whose copies are being counted
        std::size_t seen = 0;
    };
    std::unordered_map<CopyKey, Known, CopyKeyHash> known;
    const auto make = [&](const fmt::LevelCell& cell, const StaticPolygon& polygon) {
        LoosePolygon loose;
        loose.polygon = polygon;
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3s& v = polygon.vertices[i];
            loose.corners[i] = {v.x + cell.origin_x, v.y, v.z + cell.origin_z};
        }
        return loose;
    };
    const auto keep = [&](const fmt::LevelCell& cell, LoosePolygon loose) {
        const Vec3i corner{level.origin.x + cell.column * level.cell_width, 0,
                           level.origin.z + cell.row * level.cell_depth};
        loose.plane_distance = plane_distance(loose.polygon, loose.corners, corner);
        loose.has_plane = true;
        loose.polygon.vertices = {};
        loose.polygon.index = 0;
        loose.polygon.plane_word = 0;
        out.push_back(std::move(loose));
        return static_cast<std::uint32_t>(out.size() - 1);
    };
    if (numbers != nullptr) numbers->assign(level.cells.size(), {});
    const auto each = [&](bool visible, auto&& use) {
        for (std::size_t c = 0; c < level.cells.size(); ++c) {
            const fmt::LevelCell& cell = level.cells[c];
            if (numbers != nullptr) (*numbers)[c].resize(cell.polygons.size());
            for (std::size_t p = 0; p < cell.polygons.size(); ++p) {
                if (cell.polygons[p].visible != visible) continue;
                LoosePolygon loose = make(cell, cell.polygons[p]);
                Known& same = known[copy_key(loose)];
                const std::uint32_t number = use(static_cast<std::int32_t>(c), same, std::move(loose));
                if (numbers != nullptr) (*numbers)[c][p] = number;
            }
        }
    };
    each(true, [&](std::int32_t here, Known& same, LoosePolygon loose) {
        const std::uint32_t number = keep(level.cells[static_cast<std::size_t>(here)], std::move(loose));
        same.visible.emplace_back(here, number);
        return number;
    });
    each(false, [&](std::int32_t here, Known& same, LoosePolygon loose) {
        if (same.cell != here) same.cell = here, same.seen = 0;
        std::size_t left = same.seen++;
        for (const auto& [cell, number] : same.visible) {
            // A polygon has no copy in its own cell.
            if (cell != here && left-- == 0) return number;
        }
        if (left >= same.walls.size()) {
            same.walls.push_back(keep(level.cells[static_cast<std::size_t>(here)], std::move(loose)));
        }
        return same.walls[left];
    });
    return out;
}

sh::Result<void> build_cells(fmt::Level& level, std::vector<LoosePolygon> polygons, Report* report) {
    using Out = sh::Result<void>;
    std::size_t flat = 0, cuts = 0;
    for (std::size_t i = 0; i < polygons.size();) {
        const bool was_built = polygons[i].has_plane && normal_fits(polygons[i].polygon.normal, polygons[i].corners);
        for (const Vec3i& c : polygons[i].corners) {
            if (std::abs(std::int64_t{c.x}) > kFarthest || std::abs(std::int64_t{c.z}) > kFarthest ||
                std::abs(std::int64_t{c.y}) > 0x7FFF) {
                return Out::fail("a polygon at " + place(c) + " is too far from the middle: a level reaches from " +
                                 std::to_string(-kFarthest) + " to " + std::to_string(kFarthest) +
                                 " units in width and from -32767 to 32767 in height");
            }
        }
        if (!complete_plane(polygons[i])) {
            polygons[i] = std::move(polygons.back());
            polygons.pop_back();
            ++flat;
            continue;
        }
        if (too_big(polygons[i], was_built)) {
            std::array<LoosePolygon, 2> parts = cut(polygons[i]);
            for (LoosePolygon& part : parts) part.has_plane = part.has_plane && was_built;
            polygons[i] = std::move(parts[0]);
            polygons.push_back(std::move(parts[1]));
            ++cuts;
            constexpr std::size_t kMostCuts = 200'000;
            if (cuts > kMostCuts) return Out::fail("the polygons are far too big; divide them");
            continue;
        }
        ++i;
    }
    if (report != nullptr && flat != 0) {
        report->note(std::to_string(flat) + " triangles without an area were left out");
    }
    if (report != nullptr && cuts != 0) {
        report->note(std::to_string(cuts) + " cuts through triangles higher than " + std::to_string(kTallest) +
                     " units, which the collision would miss");
    }
    if (!fit_grid(level, polygons)) {
        return Out::fail("the level would have " + std::to_string(level.columns) + " x " + std::to_string(level.rows) +
                         " cells of 4096 units; at most " + std::to_string(kMaxCells) + " are possible");
    }
    level.cells.assign(static_cast<std::size_t>(level.columns) * static_cast<std::size_t>(level.rows), {});
    for (std::int32_t row = 0; row < level.rows; ++row) {
        for (std::int32_t column = 0; column < level.columns; ++column) {
            fmt::LevelCell& cell = level.cells[static_cast<std::size_t>(row * level.columns + column)];
            cell.column = column;
            cell.row = row;
            cell.origin_x = cell_block(level.origin.x, level.cell_width, column);
            cell.origin_z = cell_block(level.origin.z, level.cell_depth, row);
        }
    }

    const auto put = [&](std::int32_t column, std::int32_t row, const LoosePolygon& loose, bool visible) {
        fmt::LevelCell& cell = level.cells[static_cast<std::size_t>(row * level.columns + column)];
        StaticPolygon polygon = loose.polygon;
        for (std::size_t i = 0; i < 3; ++i) {
            polygon.vertices[i] = {static_cast<std::int16_t>(loose.corners[i].x - cell.origin_x),
                                   static_cast<std::int16_t>(loose.corners[i].y),
                                   static_cast<std::int16_t>(loose.corners[i].z - cell.origin_z)};
        }
        polygon.plane_word =
            plane_word(loose, {level.origin.x + column * level.cell_width, 0, level.origin.z + row * level.cell_depth});
        if (!visible) make_invisible(polygon);
        cell.polygons.push_back(polygon);
    };
    const auto cell_of = [](std::int64_t place, std::int32_t origin, std::int32_t size, std::int32_t count) {
        return std::clamp(round_down(place - origin, size) / size, 0, count - 1);
    };
    for (const LoosePolygon& loose : polygons) {
        const auto& c = loose.corners;
        // The cell of its centre draws it.
        const std::int32_t home_column = cell_of(round_down(std::int64_t{c[0].x} + c[1].x + c[2].x, 3) / 3,
                                                 level.origin.x, level.cell_width, level.columns);
        const std::int32_t home_row = cell_of(round_down(std::int64_t{c[0].z} + c[1].z + c[2].z, 3) / 3, level.origin.z,
                                              level.cell_depth, level.rows);
        const std::int32_t first_column =
            cell_of(std::min({c[0].x, c[1].x, c[2].x}) - 1, level.origin.x, level.cell_width, level.columns);
        const std::int32_t last_column =
            cell_of(std::max({c[0].x, c[1].x, c[2].x}), level.origin.x, level.cell_width, level.columns);
        const std::int32_t first_row =
            cell_of(std::min({c[0].z, c[1].z, c[2].z}) - 1, level.origin.z, level.cell_depth, level.rows);
        const std::int32_t last_row =
            cell_of(std::max({c[0].z, c[1].z, c[2].z}), level.origin.z, level.cell_depth, level.rows);
        for (std::int32_t row = first_row; row <= last_row; ++row) {
            for (std::int32_t column = first_column; column <= last_column; ++column) {
                const bool home = column == home_column && row == home_row;
                if (home ||
                    reaches(c, std::int64_t{level.origin.x} + std::int64_t{column} * level.cell_width,
                            std::int64_t{level.origin.z} + std::int64_t{row} * level.cell_depth, level.cell_width)) {
                    put(column, row, loose, home && loose.polygon.visible);
                }
            }
        }
    }
    for (fmt::LevelCell& cell : level.cells) {
        std::stable_sort(cell.polygons.begin(), cell.polygons.end(),
                         [](const StaticPolygon& a, const StaticPolygon& b) {
                             return std::pair(list_of(a), a.vertices[0].y) < std::pair(list_of(b), b.vertices[0].y);
                         });
        std::uint32_t index = 0;
        for (StaticPolygon& polygon : cell.polygons) {
            polygon.index = index++;
            if (polygon.texture >= 0) cell.textures.push_back(polygon.texture);
        }
        std::sort(cell.textures.begin(), cell.textures.end());
        cell.textures.erase(std::unique(cell.textures.begin(), cell.textures.end()), cell.textures.end());
        constexpr std::size_t kMostInACell = 0x7FFF;
        if (cell.polygons.size() > kMostInACell) {
            return Out::fail("cell (" + std::to_string(cell.column) + ", " + std::to_string(cell.row) + ") has " +
                             std::to_string(cell.polygons.size()) + " polygons; at most " +
                             std::to_string(kMostInACell) + " are possible");
        }
    }
    return Out::ok();
}

sh::Result<void> rebuild_level(fmt::Level& level, Report* report) {
    return build_cells(level, loose_polygons(level), report);
}

Vec3i measured_size(const fmt::StaticModel& model) {
    if (model.polygons.empty()) return {};
    const fmt::Bounds bounds = fmt::bounds_of(model.polygons);
    return {bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y, bounds.max.z - bounds.min.z};
}

bool is_about(const Vec3i& size, const Vec3i& other) {
    constexpr std::int32_t kRounding = 2;
    return std::abs(size.x - other.x) <= kRounding && std::abs(size.y - other.y) <= kRounding &&
           std::abs(size.z - other.z) <= kRounding;
}

sh::Result<void> rebuild_model(fmt::StaticModel& model, Report* report, Vec3i measured) {
    std::vector<StaticPolygon> kept;
    std::size_t flat = 0;
    for (StaticPolygon& polygon : model.polygons) {
        LoosePolygon loose{polygon, {}, 0, false};
        for (std::size_t i = 0; i < 3; ++i) {
            loose.corners[i] = {polygon.vertices[i].x, polygon.vertices[i].y, polygon.vertices[i].z};
        }
        const bool fits = normal_fits(polygon.normal, loose.corners);
        if (!complete_plane(loose)) {
            ++flat;
            continue;
        }
        polygon.normal = loose.polygon.normal;
        // Only a word that is there can be right: a level's object made by hand has none.
        if (!fits || polygon.plane_word == 0) polygon.plane_word = plane_word(loose, {});
        kept.push_back(polygon);
    }
    if (report != nullptr && flat != 0) {
        report->note(std::to_string(flat) + " triangles without an area were left out");
    }
    if (kept.empty()) return sh::Result<void>::fail("the model has no polygons");
    std::stable_sort(kept.begin(), kept.end(),
                     [](const StaticPolygon& a, const StaticPolygon& b) { return a.type < b.type; });
    for (std::size_t i = 0; i < kept.size(); ++i) kept[i].index = static_cast<std::uint32_t>(i);
    model.polygons = std::move(kept);
    const Vec3i size = measured_size(model);
    if (!is_about(size, model.box_size) && !is_about(size, measured)) {
        model.box_size = size;
        if (!model.uses_level_textures) {
            const fmt::Bounds bounds = fmt::bounds_of(model.polygons);
            model.box_min = {bounds.min.x + model.position.x, bounds.min.y + model.position.y,
                             bounds.min.z + model.position.z};
        }
    }
    return sh::Result<void>::ok();
}

}  // namespace blasto::open
