#include "editor/document/file_polygons.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <set>

namespace blasto::editor {
namespace {

constexpr std::int32_t kCell = 4096;
constexpr std::int64_t kBlockBase = 0x100000;

std::int32_t block_origin(std::int64_t at) {
    return static_cast<std::int32_t>(((at + kBlockBase) & ~std::int64_t{0x3FFF}) - kBlockBase);
}

std::int32_t floor_div(std::int64_t a, std::int64_t b) {
    return static_cast<std::int32_t>(a >= 0 ? a / b : -((b - 1 - a) / b));
}

std::int16_t clamp16(std::int64_t v) {
    return static_cast<std::int16_t>(std::clamp<std::int64_t>(v, std::numeric_limits<std::int16_t>::min(),
                                                              std::numeric_limits<std::int16_t>::max()));
}

// Which of the lists of a cell a polygon belongs to, in the order of the file.
int list_of(const fmt::StaticPolygon& p) {
    const int type = p.type == fmt::PolygonType::Gouraud ? 0 : p.type == fmt::PolygonType::TexturedGouraud ? 2 : 4;
    return type + (p.visible ? 0 : 1);
}

void sort_and_number(std::vector<fmt::StaticPolygon>& polygons) {
    std::stable_sort(polygons.begin(), polygons.end(), [](const fmt::StaticPolygon& a, const fmt::StaticPolygon& b) {
        const int x = list_of(a), y = list_of(b);
        return x != y ? x < y : a.vertices[0].y < b.vertices[0].y;
    });
    for (std::size_t i = 0; i < polygons.size(); ++i) polygons[i].index = static_cast<std::uint32_t>(i);
}

// Whether a triangle and a rectangle share more than an edge, seen from above.
bool touches(const std::array<Vec3i, 3>& t, std::int64_t x0, std::int64_t z0, std::int64_t x1, std::int64_t z1) {
    std::int64_t low_x = t[0].x, high_x = t[0].x, low_z = t[0].z, high_z = t[0].z;
    for (const Vec3i& v : t) {
        low_x = std::min<std::int64_t>(low_x, v.x), high_x = std::max<std::int64_t>(high_x, v.x);
        low_z = std::min<std::int64_t>(low_z, v.z), high_z = std::max<std::int64_t>(high_z, v.z);
    }
    if (high_x < x0 || low_x > x1 || high_z < z0 || low_z > z1) return false;
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3i &a = t[i], &b = t[(i + 1) % 3], &c = t[(i + 2) % 3];
        const std::int64_t nx = std::int64_t{b.z} - a.z, nz = std::int64_t{a.x} - b.x;
        const auto side = [&](std::int64_t x, std::int64_t z) { return nx * (x - a.x) + nz * (z - a.z); };
        const std::int64_t inner = side(c.x, c.z);
        if (inner == 0) continue;  // upright: a line from above
        const std::int64_t sign = inner > 0 ? 1 : -1;
        if (std::max({side(x0, z0) * sign, side(x1, z0) * sign, side(x0, z1) * sign, side(x1, z1) * sign}) < 0)
            return false;
    }
    return true;
}

}  // namespace

Polygon polygon_from_file(const fmt::StaticPolygon& from, const Vec3i& origin) {
    Polygon p;
    for (std::size_t i = 0; i < 3; ++i) {
        p.at[i] = Vec3i{from.vertices[i].x, from.vertices[i].y, from.vertices[i].z} + origin;
        p.colours[i] = from.colours[i];
        p.uv[i] = {from.uv[i].u, from.uv[i].v};
    }
    p.type = from.type;
    p.visible = from.visible;
    p.translucent = from.translucent;
    p.flags = from.flags;
    p.instance = from.instance;
    p.part = from.part;
    p.depth_layer = from.depth_layer;
    p.texture = from.texture;
    return p;
}

Vec3s file_normal(const std::array<Vec3i, 3>& at) {
    const auto difference = [&](std::size_t a, std::size_t b) {
        return std::array<double, 3>{static_cast<double>(at[a].x) - at[b].x, static_cast<double>(at[a].y) - at[b].y,
                                     static_cast<double>(at[a].z) - at[b].z};
    };
    const auto a = difference(1, 0), b = difference(2, 0);
    const std::array<double, 3> n{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
    const double length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (length < 0.5) return {};
    const auto part = [&](double v) { return clamp16(std::llround(v / length * 32767.0)); };
    return {part(n[0]), part(n[1]), part(n[2])};
}

std::vector<Polygon> split_to_fit(const Polygon& polygon, const TextureSize& size) {
    std::vector<Polygon> done, open{polygon};
    const Texel picture = polygon.textured() ? size(polygon.texture) : Texel{};
    while (!open.empty()) {
        const Polygon p = open.back();
        open.pop_back();
        std::size_t longest = 3;
        double most = 0.0;
        // Coordinates may be moved by whole pictures; what is left must have room in 8 bits.
        const auto span = [&](std::int32_t Texel::* axis, std::int32_t whole) {
            const auto [low, high] = std::minmax({p.uv[0].*axis, p.uv[1].*axis, p.uv[2].*axis});
            const std::int32_t start = whole > 0 ? low - floor_div(low, whole) * whole : low;
            return start + high - low;
        };
        const bool texels = polygon.textured() && done.size() + open.size() < 4096 && picture.u > 0 && picture.v > 0 &&
                            (span(&Texel::u, picture.u) > 255 || span(&Texel::v, picture.v) > 255);
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3i &a = p.at[i], &b = p.at[(i + 1) % 3];
            const double x = std::abs(static_cast<double>(a.x) - b.x), y = std::abs(static_cast<double>(a.y) - b.y),
                         z = std::abs(static_cast<double>(a.z) - b.z);
            const double length = x * x + y * y + z * z;
            const bool too_long = x > kMostAcross || z > kMostAcross || y > kMostUpright;
            if ((too_long || (texels && length > 32.0 * 32.0)) && length > most) most = length, longest = i;
        }
        if (longest == 3) {
            done.push_back(p);
            continue;
        }
        const std::size_t a = longest, b = (longest + 1) % 3;
        Polygon first = p, second = p;
        const auto half = [](std::int64_t x, std::int64_t y) { return floor_div(x + y, 2); };
        const Vec3i middle{half(p.at[a].x, p.at[b].x), half(p.at[a].y, p.at[b].y), half(p.at[a].z, p.at[b].z)};
        const Texel uv{half(p.uv[a].u, p.uv[b].u), half(p.uv[a].v, p.uv[b].v)};
        const auto mix = [](std::uint8_t x, std::uint8_t y) { return static_cast<std::uint8_t>((x + y + 1) / 2); };
        const Rgb8 colour{mix(p.colours[a].r, p.colours[b].r), mix(p.colours[a].g, p.colours[b].g),
                          mix(p.colours[a].b, p.colours[b].b)};
        first.at[b] = second.at[a] = middle;
        first.uv[b] = second.uv[a] = uv;
        first.colours[b] = second.colours[a] = colour;
        open.push_back(second);
        open.push_back(first);
    }
    return done;
}

fmt::StaticPolygon polygon_to_file(const Polygon& p, const Vec3i& origin, const Vec3i& plane_origin,
                                   const TextureSize& size) {
    fmt::StaticPolygon out;
    out.type = p.type;
    out.visible = p.visible;
    out.normal = file_normal(p.at);
    out.flags = p.flags;
    out.instance = p.instance;
    out.part = p.part;
    out.depth_layer = p.depth_layer;
    for (std::size_t i = 0; i < 3; ++i) {
        const Vec3i v = p.at[i] - origin;
        out.vertices[i] = {clamp16(v.x), clamp16(v.y), clamp16(v.z)};
    }
    // The game works out `(n . p >> 12) - plane`: the plane is what that gives at the corners.
    const Vec3s n = out.collision_normal();
    std::int64_t sum = 0;
    for (const Vec3i& at : p.at) {
        const Vec3i v = at - plane_origin;
        sum += (std::int64_t{n.x} * v.x + std::int64_t{n.y} * v.y + std::int64_t{n.z} * v.z) >> 12;
    }
    out.plane_word = static_cast<std::uint16_t>(static_cast<std::int16_t>(floor_div(sum + 1, 3)) & 0xFFFC);
    if (!p.visible) return out;
    out.colours = p.colours;
    out.translucent = p.translucent;
    if (!fmt::is_textured(p.type)) return out;
    out.texture = static_cast<std::int16_t>(p.texture);
    const Texel picture = size(p.texture);
    const auto start = [&](std::int32_t Texel::* axis, std::int32_t whole) {
        const std::int32_t low = std::min({p.uv[0].*axis, p.uv[1].*axis, p.uv[2].*axis});
        const std::int32_t high = std::max({p.uv[0].*axis, p.uv[1].*axis, p.uv[2].*axis});
        return whole > 0 && (low < 0 || high > 255) ? floor_div(low, whole) * whole : 0;
    };
    const std::int32_t u = start(&Texel::u, picture.u), v = start(&Texel::v, picture.v);
    for (std::size_t i = 0; i < 3; ++i) {
        out.uv[i] = {static_cast<std::uint8_t>(std::clamp(p.uv[i].u - u, 0, 255)),
                     static_cast<std::uint8_t>(std::clamp(p.uv[i].v - v, 0, 255))};
    }
    return out;
}

fmt::StaticModel model_from_polygons(const std::vector<Polygon>& polygons, const TextureSize& size) {
    fmt::StaticModel model;
    model.uses_level_textures = true;
    model.effect_names.resize(16);
    for (const Polygon& p : polygons)
        for (const Polygon& piece : split_to_fit(p, size))
            model.polygons.push_back(polygon_to_file(piece, {}, {}, size));
    sort_and_number(model.polygons);
    const fmt::Bounds bounds = fmt::bounds_of(model.polygons);
    model.box_min = bounds.min;
    model.box_size = bounds.max - bounds.min;
    return model;
}

void CellBuilder::start(const std::vector<fmt::LevelCell>& cells, const std::vector<Vec3i>& reach) {
    if (level_.cell_width <= 0) level_.cell_width = kCell;
    if (level_.cell_depth <= 0) level_.cell_depth = kCell;
    source_columns_ = level_.columns;
    std::int32_t left = 0, before = 0, right = level_.columns, behind = level_.rows;
    for (const Vec3i& v : reach) {
        const std::int32_t c = floor_div(std::int64_t{v.x} - level_.origin.x, level_.cell_width);
        const std::int32_t r = floor_div(std::int64_t{v.z} - level_.origin.z, level_.cell_depth);
        left = std::min(left, c), right = std::max(right, c + 1);
        before = std::min(before, r), behind = std::max(behind, r + 1);
    }
    shift_column_ = -left, shift_row_ = -before;
    level_.columns = right - left;
    level_.rows = behind - before;
    level_.origin.x += left * level_.cell_width;
    level_.origin.z += before * level_.cell_depth;
    level_.cells.assign(static_cast<std::size_t>(level_.columns) * static_cast<std::size_t>(level_.rows), {});
    changed_.assign(level_.cells.size(), false);
    for (std::int32_t r = 0; r < level_.rows; ++r) {
        for (std::int32_t c = 0; c < level_.columns; ++c) {
            fmt::LevelCell& cell = level_.cells[static_cast<std::size_t>(r * level_.columns + c)];
            cell.column = c;
            cell.row = r;
            cell.origin_x = block_origin(std::int64_t{level_.origin.x} + std::int64_t{c} * level_.cell_width);
            cell.origin_z = block_origin(std::int64_t{level_.origin.z} + std::int64_t{r} * level_.cell_depth);
        }
    }
    for (std::size_t i = 0; i < cells.size(); ++i) {
        fmt::LevelCell& cell = level_.cells[place(static_cast<std::int32_t>(i))];
        cell.textures = cells[i].textures;
        cell.polygons.reserve(cells[i].polygons.size());
    }
}

std::size_t CellBuilder::place(std::int32_t source_cell) const {
    const std::int32_t column = source_cell % source_columns_ + shift_column_;
    const std::int32_t row = source_cell / source_columns_ + shift_row_;
    return static_cast<std::size_t>(row * level_.columns + column);
}

void CellBuilder::keep(std::int32_t source_cell, const fmt::StaticPolygon& polygon) {
    level_.cells[place(source_cell)].polygons.push_back(polygon);
}

void CellBuilder::changed(std::int32_t source_cell) { changed_[place(source_cell)] = true; }

void CellBuilder::put(std::int32_t column, std::int32_t row, const Polygon& polygon) {
    const std::size_t at = static_cast<std::size_t>(row * level_.columns + column);
    fmt::LevelCell& cell = level_.cells[at];
    cell.polygons.push_back(polygon_to_file(
        polygon, {cell.origin_x, 0, cell.origin_z},
        {level_.origin.x + column * level_.cell_width, 0, level_.origin.z + row * level_.cell_depth}, size_));
    changed_[at] = true;
}

void CellBuilder::add(const Polygon& polygon) {
    for (const Polygon& p : split_to_fit(polygon, size_)) {
        const auto cell_of = [](std::int64_t at, std::int64_t origin, std::int64_t size, std::int32_t count) {
            return std::clamp(floor_div(at - origin, size), 0, count - 1);
        };
        std::int64_t x = 0, z = 0;
        for (const Vec3i& v : p.at) x += v.x, z += v.z;
        const std::int32_t home_column = cell_of(floor_div(x, 3), level_.origin.x, level_.cell_width, level_.columns);
        const std::int32_t home_row = cell_of(floor_div(z, 3), level_.origin.z, level_.cell_depth, level_.rows);
        put(home_column, home_row, p);
        const bool collides = !p.water() && ((p.flags & fmt::polygon_flags::kNoCollision) == 0 || p.effect() != 0) &&
                              p.surface() != fmt::surface::kNoCollision;
        if (!collides) continue;
        Polygon copy = p;
        copy.visible = false;
        const auto [x0, x1] = std::minmax({p.at[0].x, p.at[1].x, p.at[2].x});
        const auto [z0, z1] = std::minmax({p.at[0].z, p.at[1].z, p.at[2].z});
        for (std::int32_t r = cell_of(z0, level_.origin.z, level_.cell_depth, level_.rows);
             r <= cell_of(z1, level_.origin.z, level_.cell_depth, level_.rows); ++r) {
            for (std::int32_t c = cell_of(x0, level_.origin.x, level_.cell_width, level_.columns);
                 c <= cell_of(x1, level_.origin.x, level_.cell_width, level_.columns); ++c) {
                if (c == home_column && r == home_row) continue;
                const std::int64_t left = std::int64_t{level_.origin.x} + std::int64_t{c} * level_.cell_width;
                const std::int64_t top = std::int64_t{level_.origin.z} + std::int64_t{r} * level_.cell_depth;
                if (touches(p.at, left, top, left + level_.cell_width, top + level_.cell_depth)) put(c, r, copy);
            }
        }
    }
}

void CellBuilder::finish() {
    for (std::size_t i = 0; i < level_.cells.size(); ++i) {
        if (!changed_[i]) continue;
        fmt::LevelCell& cell = level_.cells[i];
        sort_and_number(cell.polygons);
        std::set<std::int16_t> used;
        for (const fmt::StaticPolygon& p : cell.polygons)
            if (p.visible && fmt::is_textured(p.type) && p.texture >= 0) used.insert(p.texture);
        cell.textures.assign(used.begin(), used.end());
    }
}

}  // namespace blasto::editor
