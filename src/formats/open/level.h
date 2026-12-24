#pragma once

#include "formats/blasto/blf.h"
#include "formats/common/status.h"
#include "formats/open/options.h"

#include <cstdint>
#include <vector>

// convert/levels/<NAME>.glb: the geometry of a level, its collision, moving objects, marks and link points as glTF 2.0
// binary (docs/FORMATS.md, "Level geometry").
namespace blasto::open {

using LevelWriteOptions = WriteOptions;
using LevelReadOptions = ReadOptions;

// Everything of the level but the pixels of its pictures, their depth and LevelCell::textures: read(write(level)) has
// the same polygons in the same order with the same numbers.
sh::Result<std::vector<std::uint8_t>> write_level(const fmt::Level& level, const LevelWriteOptions& options);

// Reads a file of write_level as it is. Of any other glTF the cells, the collision and all other numbers are computed
// from what is there; the error says what cannot be used.
sh::Result<fmt::Level> read_level(fmt::Bytes glb, const LevelReadOptions& options = {});

}  // namespace blasto::open
