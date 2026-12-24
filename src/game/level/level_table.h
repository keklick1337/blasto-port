#pragma once

#include "formats/blasto/level_files.h"
#include "formats/open/level_list.h"
#include "game/state/types.h"

#include <span>
#include <string_view>
#include <vector>

// The levels of a world: those of the disc and what mods add. Read once from convert/levels.json; without that file
// they are the disc's own, with LEVELS.LK and MAPINFO beside them. A cache, never part of the state.
namespace blasto {

struct DataSource;

class LevelTable {
public:
    explicit LevelTable(const DataSource& data);

    std::string_view name(s32 level_id) const;  // "" for a number without a level
    s32 number(std::string_view name) const;    // [80055888] -1 = none
    const open::LevelEntry* find(s32 level_id) const;
    std::span<const open::LevelEntry> levels() const { return list_.levels; }
    const std::vector<fmt::LevelLink>& links() const { return list_.links; }

private:
    open::LevelList list_;
};

}  // namespace blasto
