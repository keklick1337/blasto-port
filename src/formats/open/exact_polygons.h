#pragma once

#include "formats/blasto/blo.h"
#include "formats/open/exact_part.h"
#include "formats/open/level_build.h"

#include <vector>

// Polygons in the exact part of a file: which triangle of the meshes, and the numbers that a mesh cannot hold.
namespace blasto::open {

// `triangle`: its number among all triangles of the meshes; an invisible polygon may be a copy of a visible one.
void write_exact_polygon(ByteWriter& out, std::uint32_t triangle, const fmt::StaticPolygon& polygon);
// A list of a cell or a model. `triangles`: the polygons of the meshes. False when it is damaged.
bool read_exact_polygons(const fmt::DataView& view, std::int64_t& at, const std::vector<LoosePolygon>& triangles,
                         const fmt::Vec3i& block, std::vector<fmt::StaticPolygon>& out);

std::vector<LoosePolygon> loose_of(const fmt::StaticModel& model);
// `order`: as MeshWriter::add gave it for loose_of(model).
void write_exact_polygons(ByteWriter& out, const fmt::StaticModel& model, const std::vector<std::uint32_t>& order);

}  // namespace blasto::open
