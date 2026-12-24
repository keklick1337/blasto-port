// Between the editor's triangles and those of the file: 16 bits relative to a block, planes, copies for the collision,
// lists by cell (docs/FORMATS.md, "BLF").
#pragma once

#include "editor/document/types.h"

#include <functional>
#include <vector>

namespace blasto::editor {

// The size of a texture; 0, 0 when it is not known.
using TextureSize = std::function<Texel(Id)>;

Polygon polygon_from_file(const fmt::StaticPolygon& polygon, const Vec3i& origin);

// The normal as the files have it: it points into the solid, 32768 = 1. Zero for a triangle without area.
Vec3s file_normal(const std::array<Vec3i, 3>& at);

// The limits of a triangle in the file. The collision looks at lists sorted by the height of the first corner and stops
// 2700 above and below; texture coordinates have 8 bits.
inline constexpr std::int32_t kMostAcross = 4096;
inline constexpr std::int32_t kMostUpright = 2600;
// Cuts what is larger into pieces. Every edge that is too long is cut in its middle, so neighbours stay closed.
std::vector<Polygon> split_to_fit(const Polygon& polygon, const TextureSize& size);

// One that fits, with its corners relative to `origin`. The collision counts the distance of its plane from another
// point: the corner of the cell (docs/FORMATS.md, "Collision"); of an object from its own middle.
fmt::StaticPolygon polygon_to_file(const Polygon& polygon, const Vec3i& origin, const Vec3i& plane_origin,
                                   const TextureSize& size);

fmt::StaticModel model_from_polygons(const std::vector<Polygon>& polygons, const TextureSize& size);

// Fills the cells of a level: what is kept comes as it was, what is new goes into the cell of its middle, with an
// invisible copy in every other one it touches.
class CellBuilder {
public:
    CellBuilder(fmt::Level& level, TextureSize size) : level_(level), size_(std::move(size)) {}

    // Makes the grid: that of `cells`, larger where `reach` leaves it.
    void start(const std::vector<fmt::LevelCell>& cells, const std::vector<Vec3i>& reach);
    void keep(std::int32_t source_cell, const fmt::StaticPolygon& polygon);
    void changed(std::int32_t source_cell);
    void add(const Polygon& polygon);
    void finish();

private:
    std::size_t place(std::int32_t source_cell) const;
    void put(std::int32_t column, std::int32_t row, const Polygon& polygon);

    fmt::Level& level_;
    TextureSize size_;
    std::int32_t source_columns_ = 0;
    std::int32_t shift_column_ = 0, shift_row_ = 0;  // cells added on the left and before
    std::vector<bool> changed_;
};

}  // namespace blasto::editor
