#pragma once

#include "formats/blasto/level_files.h"
#include "formats/common/status.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// convert/levels.json: which levels there are and how they hang together (docs/FORMATS.md, "The list of levels").
// A mod's file is merged into it, by the names of the levels and the numbers of the links.
namespace blasto::open {

struct LevelEntry {
    std::int32_t number = 0;         // in scripts and saves
    std::string name;                // of its files; up to 8 characters
    std::vector<std::string> title;  // shown when it begins; empty: nothing
    std::string sounds;              // the level whose music and sounds it has; "": its own
    std::optional<fmt::MapPlacement> map;

    bool operator==(const LevelEntry&) const = default;
};

struct LevelList {
    std::vector<LevelEntry> levels;
    std::vector<fmt::LevelLink> links;

    bool operator==(const LevelList&) const = default;
};

std::string write_level_list(const LevelList& list);
sh::Result<LevelList> read_level_list(std::string_view json);

// Numbers from here on are not remembered when the player comes back (SavedLevel in the game's state).
inline constexpr std::int32_t kMostLevelNumbers = 1000;

}  // namespace blasto::open
