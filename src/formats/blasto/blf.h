#pragma once

#include "formats/blasto/blo.h"
#include "formats/blasto/static_polygon.h"
#include "formats/blasto/texture.h"
#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <vector>

// BLF: a level's geometry, textures, collision and moving objects (docs/FORMATS.md, "BLF").
namespace blasto::fmt {

// A square of the level's grid. The game loads the 10 x 10 cells around the player.
struct LevelCell {
    std::int32_t column = 0;  // along x
    std::int32_t row = 0;     // along z
    // Add it to the vertices of `polygons` to get level coordinates (y is not offset). It is the cell's corner rounded
    // down to a multiple of 0x4000, so neighbouring cells share it.
    std::int32_t origin_x = 0;
    std::int32_t origin_z = 0;
    // For each type of kStaticPolygonTypes in turn: the visible polygons, then the invisible ones.
    std::vector<StaticPolygon> polygons;
    // The level textures stored in this cell, as indices into Level::textures.
    std::vector<std::int16_t> textures;

    bool operator==(const LevelCell&) const = default;
};

// A moving object of the level (door, platform, lift): a static model with a script.
struct LevelObject {
    std::string name;                      // the name placements use (NMC)
    std::string script;                    // the default script
    std::int32_t activation_distance = 0;  // added to the size of the object; above 20000: always active
    std::int32_t first_mark = 0;           // its path: these of Level::marks
    std::int32_t mark_count = 0;
    Vec3i position;                        // level coordinates; the vertices of `model` are relative to it
    StaticModel model;
};

// Where two levels touch: points with the same id in both levels are the same place.
struct LinkPoint {
    Vec3i position;
    std::int32_t id = 0;

    bool operator==(const LinkPoint&) const = default;
};

struct Level {
    std::int32_t columns = 0;     // cells along x
    std::int32_t rows = 0;        // cells along z
    Vec3i origin;                 // corner of cell (0, 0)
    std::int32_t cell_width = 0;  // 4096
    std::int32_t cell_height = 0;
    std::int32_t cell_depth = 0;   // 4096
    std::vector<LevelCell> cells;  // columns * rows, row by row; an empty cell has no polygons

    // The names polygons use. A name may have no picture here: the game looks a texture up by its name among all it
    // has loaded, also those of neighbouring levels and of LEVEL1/PRELOAD.
    std::vector<std::string> texture_names;
    std::vector<Texture> textures;  // parallel to texture_names; width 0 = no picture in this file

    std::vector<std::string> effect_names;  // 64 slots; StaticPolygon::effect() - 1 is the index
    std::vector<Vec3i> marks;               // numbered points for scripts
    std::vector<LinkPoint> links;
    std::vector<LevelObject> objects;

    const LevelCell* cell(std::int32_t column, std::int32_t row) const;
};

sh::Result<Level> parse_blf(Bytes file);

// BLFHEAD.BLH: for each level number the bytes of the BLF file between its header and the first cell. The game needs
// it to read a level's directory in one go; the port does not.
sh::Result<std::vector<std::int32_t>> parse_blh(Bytes file);

}  // namespace blasto::fmt
