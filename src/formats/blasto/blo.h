#pragma once

#include "formats/blasto/static_polygon.h"
#include "formats/blasto/texture.h"
#include "formats/common/status.h"

#include <string>
#include <vector>

// BLO: a model without bones, stand-alone (LEVEL1/BLO/*.BLO) or at the end of a level file as one of its moving
// objects (docs/FORMATS.md, "BLO").
namespace blasto::fmt {

struct StaticModel {
    Vec3i box_size;
    Vec3i box_min;   // stand-alone models; in a level's object this is the level's own origin
    Vec3i position;  // the centre the vertices are relative to; for a level's object its place in the level
    // The polygons' texture numbers go to the level's texture list instead of `textures`.
    bool uses_level_textures = false;
    std::vector<std::string> effect_names;           // 16 slots, "" = unused; StaticPolygon::effect() - 1 is the index
    std::vector<StaticPolygon> polygons;             // by type, in file order
    std::vector<Texture> textures;                   // named by the caller: the file has only indices of the build tool
    std::vector<std::int16_t> texture_name_indices;  // parallel to textures: index into the level's texture list
    std::int64_t file_bytes = 0;                     // the size the header states
};

sh::Result<StaticModel> parse_blo(Bytes file);

}  // namespace blasto::fmt
