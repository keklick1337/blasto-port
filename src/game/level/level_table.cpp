#include "game/level/level_table.h"

#include "engine/log/sh_log.h"
#include "game/data_files.h"

#include <algorithm>

namespace blasto {
namespace {

constexpr const char* kLinkFile = "convert/raw/LEVEL1/LEVELLNK/LEVELS.LK";
constexpr const char* kMapFile = "convert/raw/LEVEL1/MAPS/MAPINFO";

}  // namespace

LevelTable::LevelTable(const DataSource& data) {
    if (!data.read) return;
    bool found = false;
    if (const auto text = data.read("convert/levels.json")) {
        auto list = open::read_level_list(*text);
        if (list) {
            list_ = std::move(list.value());
            found = true;
        } else {
            SH_LOG_ERROR(MAP, "convert/levels.json: %s", list.error().c_str());
        }
    }
    for (std::size_t i = 0; !found && i < fmt::kLevelNames.size(); ++i) {
        if (fmt::kLevelNames[i].empty()) continue;
        open::LevelEntry& level = list_.levels.emplace_back();
        level.number = static_cast<s32>(i);
        level.name = fmt::kLevelNames[i];
    }
    if (!found || is_from_mod(data, kLinkFile)) {
        const auto file = data.read(kLinkFile);
        auto links = file ? fmt::parse_level_links(bytes_of(*file)) : sh::Result<std::vector<fmt::LevelLink>>::fail("");
        if (links) list_.links = std::move(links.value());
    }
    if (!found || is_from_mod(data, kMapFile)) {
        const auto file = data.read(kMapFile);
        const auto maps =
            file ? fmt::parse_map_info(bytes_of(*file)) : sh::Result<std::vector<fmt::MapPlacement>>::fail("");
        if (!maps) return;
        for (open::LevelEntry& level : list_.levels) {
            const auto map = std::ranges::find(maps.value(), level.number, &fmt::MapPlacement::level);
            if (map != maps.value().end()) level.map = *map;
        }
    }
}

const open::LevelEntry* LevelTable::find(s32 level_id) const {
    const auto it = std::ranges::find(list_.levels, level_id, &open::LevelEntry::number);
    return it != list_.levels.end() ? &*it : nullptr;
}

std::string_view LevelTable::name(s32 level_id) const {
    const open::LevelEntry* level = find(level_id);
    return level != nullptr ? std::string_view(level->name) : std::string_view();
}

s32 LevelTable::number(std::string_view name) const {
    const auto it = std::ranges::find(list_.levels, name, &open::LevelEntry::name);
    return it != list_.levels.end() ? it->number : -1;
}

}  // namespace blasto
