#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// The small files around the levels (docs/FORMATS.md, "Small files").
namespace blasto::fmt {

// The number of a level in the scripts, in BLFHEAD.BLH and in the saves. "" where the game has no level.
inline constexpr std::array<std::string_view, 50> kLevelNames = {
    "SPORT1",   "SPORT2",   "SPORT3",   "BABES", "",        "",         "",         "DESERT1",  "DESRTANT", "DESRTSWM",
    "",         "",         "CITY1",    "",      "CITY3",   "SPIRE1",   "",         "FORT1",    "",         "",
    "",         "FORT5",    "",         "FORT7", "FORT8",   "DES2ANT1", "DES2ANT2", "DES2SWM1", "DES2SWM2", "DES2SWM3",
    "TEST1",    "TEST2",    "SWP2DES1", "",      "FRT7TO1", "",         "",         "SPR2FRT",  "JET2CIT",  "CIT2JET",
    "CIT2SEWR", "SEW2SPIR", "",         "",      "FRT2RCV", "FRT2LCV",  "FRT2THN",  "SP3TOSWP", "DES2CIT",  "SWPTOEND"};

// LEVELS.LK: which level follows which.
struct LevelLink {
    std::int32_t number = 0;  // of the line
    std::string from;
    std::string to;
    std::int32_t link_id = 0;   // LinkPoint::id where the two meet
    std::int32_t distance = 0;  // the next level is loaded this near to the point; at most 32000

    bool operator==(const LevelLink&) const = default;
};
sh::Result<std::vector<LevelLink>> parse_level_links(Bytes file);

// PRELOAD/FILELIST: names of files to load at the start, without the "filelist" and "End" lines.
std::vector<std::string> parse_file_list(Bytes file);

// MAPS/MAPINFO: how a level lies on its paper map (MAPS/MAP<level + 1>A.TIM and B.TIM).
struct MapPlacement {
    std::int32_t level = 0;    // number of the level
    std::int32_t scale_x = 0;  // world units for a map pixel, 4096 = 1
    std::int32_t offset_x = 0;
    std::int32_t scale_y = 0;
    std::int32_t offset_y = 0;
    std::int32_t quarter_turns = 0;

    bool operator==(const MapPlacement&) const = default;
};
sh::Result<std::vector<MapPlacement>> parse_map_info(Bytes file);

// KEYDEMOS/KEY<level + 1>_1.KEY: the buttons of every tick of a demo, in the pad's bit order.
sh::Result<std::vector<std::uint16_t>> parse_key_demo(Bytes file);

// ANIMDAT.STE: for the 14 animation streams of the player, where the frames start in the BOF file they come from.
// 0: the stream has none.
sh::Result<std::vector<std::int32_t>> parse_animation_streams(Bytes file);

}  // namespace blasto::fmt
