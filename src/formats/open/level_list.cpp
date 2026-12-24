#include "formats/open/level_list.h"

#include "formats/open/json_fields.h"

#include <algorithm>

namespace blasto::open {
namespace {

constexpr std::size_t kLongestName = 8, kLongestLine = 80, kMostLines = 8;

void read_map(const JsonFields& level, const sh::json::Value& value, LevelEntry& entry) {
    const JsonFields fields(value, level.errors(), {"scale", "offset", "quarter_turns"});
    fmt::MapPlacement map;
    map.level = entry.number;
    std::array<std::int32_t, 2> scale{}, offset{};
    fields.integers("scale", scale);
    fields.integers("offset", offset);
    fields.integer("quarter_turns", map.quarter_turns);
    map.scale_x = scale[0], map.scale_y = scale[1];
    map.offset_x = offset[0], map.offset_y = offset[1];
    entry.map = map;
}

}  // namespace

std::string write_level_list(const LevelList& list) {
    sh::json::Writer json(true);
    json.begin_object().key("levels").begin_array();
    for (const LevelEntry& level : list.levels) {
        json.inline_next().begin_object().member("number", level.number).member("name", level.name);
        if (!level.title.empty()) {
            json.key("title").begin_array();
            for (const std::string& line : level.title) json.value(line);
            json.end_array();
        }
        if (!level.sounds.empty()) json.member("sounds", level.sounds);
        if (level.map) {
            json.key("map").begin_object();
            write_list(json, "scale", {level.map->scale_x, level.map->scale_y});
            write_list(json, "offset", {level.map->offset_x, level.map->offset_y});
            json.member("quarter_turns", level.map->quarter_turns).end_object();
        }
        json.end_object();
    }
    json.end_array().key("links").begin_array();
    for (const fmt::LevelLink& link : list.links) {
        json.inline_next().begin_object().member("number", link.number).member("from", link.from);
        json.member("to", link.to).member("link_id", link.link_id).member("distance", link.distance).end_object();
    }
    json.end_array().end_object();
    return json.take();
}

sh::Result<LevelList> read_level_list(std::string_view text) {
    using Out = sh::Result<LevelList>;
    const auto parsed = sh::json::parse(text);
    if (!parsed) return Out::fail(parsed.error());
    JsonErrors errors;
    const JsonFields root(parsed.value(), errors, {"levels", "links"});
    LevelList list;
    if (const auto* levels = root.find("levels"); levels != nullptr && levels->is_array()) {
        for (const sh::json::Value& value : levels->array()) {
            const JsonFields fields(value, errors, {"number", "name", "title", "sounds", "map"});
            LevelEntry entry;
            fields.need("number"), fields.need("name");
            fields.integer("number", entry.number);
            fields.text("name", entry.name, kLongestName);
            fields.text("sounds", entry.sounds, 12);
            if (entry.number < 0 || entry.number >= kMostLevelNumbers) errors.add(value, "number must be 0 to 999");
            if (entry.name.empty() || entry.name.find_first_of("/\\. ") != std::string::npos) {
                errors.add(value, "\"" + entry.name + "\" cannot be the name of a level");
            }
            const auto same = std::find_if(list.levels.begin(), list.levels.end(), [&](const LevelEntry& other) {
                return other.number == entry.number || other.name == entry.name;
            });
            if (same != list.levels.end()) {
                errors.add(value, entry.name + " has the number or the name of " + same->name + " (" +
                                      std::to_string(same->number) + ")");
            }
            if (const auto* title = fields.find("title"); title != nullptr) {
                if (!title->is_array() || title->array().size() > kMostLines) {
                    errors.add(*title, "title must be a list of at most 8 lines");
                } else {
                    for (const sh::json::Value& line : title->array()) {
                        entry.title.push_back(line.string().substr(0, kLongestLine));
                    }
                }
            }
            if (const auto* map = fields.find("map")) read_map(fields, *map, entry);
            list.levels.push_back(std::move(entry));
        }
    }
    if (const auto* links = root.find("links"); links != nullptr && links->is_array()) {
        for (const sh::json::Value& value : links->array()) {
            const JsonFields fields(value, errors, {"number", "from", "to", "link_id", "distance"});
            fmt::LevelLink link;
            fields.integer("number", link.number);
            fields.text("from", link.from, kLongestName);
            fields.text("to", link.to, kLongestName);
            fields.integer("link_id", link.link_id);
            fields.integer("distance", link.distance);
            constexpr std::int32_t kFarthest = 32000;  // as parse_level_links
            link.distance = std::min(link.distance, kFarthest);
            list.links.push_back(std::move(link));
        }
    }
    return errors.ok() ? Out::ok(std::move(list)) : Out::fail(errors.message());
}

}  // namespace blasto::open
