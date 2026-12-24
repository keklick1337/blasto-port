#include "formats/blasto/blo.h"
#include "formats/blasto/bof.h"
#include "formats/blasto/level_files.h"
#include "formats/blasto/nmc.h"
#include "formats/common/json.h"
#include "formats/open/key_demo.h"
#include "formats/open/level.h"
#include "formats/open/level_list.h"
#include "formats/open/placement.h"
#include "formats/open/skin_model.h"
#include "formats/open/static_model.h"
#include "import/converters.h"

#include <algorithm>
#include <array>

namespace blasto::import {
namespace {

using Done = sh::Result<void>;

// "LEVEL1/BLO/DOOR.BLO" -> "DOOR"
std::string name_of(std::string_view path) {
    path.remove_prefix(path.rfind('/') + 1);
    return std::string(path.substr(0, path.rfind('.')));
}

std::string pictures_of(std::string_view path) {
    return "../textures/" + std::string(path.substr(0, path.rfind('.'))) + "/";
}

}  // namespace

bool OpenExport::handles(std::string_view path) {
    constexpr std::array<std::string_view, 6> kExtensions = {".BLF", ".NMC", ".BLO", ".BOF", ".KEY", ".STE"};
    return std::ranges::any_of(kExtensions, [&](std::string_view extension) { return path.ends_with(extension); });
}

Done OpenExport::convert(const std::string& path, Bytes file) {
    const auto skip = [&](const std::string& reason) {
        output_.skip(path, reason);
        return Done::ok();
    };
    const std::string name = name_of(path);
    // The game looks into PRELOAD last.
    const auto is_second = [&](const char* directory) {
        const std::string first = std::string("LEVEL1/") + directory + "/" + name + "." + directory;
        return path != first && archive_.has(first);
    };
    const auto write_model = [&](const sh::Result<std::vector<std::uint8_t>>& glb) {
        return glb ? output_.write("models/" + name + ".glb", glb.value()) : Done::fail(path + ": " + glb.error());
    };
    const open::WriteOptions options{pictures_of(path), name, {}};
    if (path.ends_with(".BLF")) {
        auto level = fmt::parse_blf(file);
        if (!level) return skip(level.error());
        if (auto done = textures_.add_level(path, level.value()); !done) return done;
        const auto forget_pixels = [](std::vector<fmt::Texture>& textures) {
            for (fmt::Texture& texture : textures) texture.indices = {}, texture.palettes = {}, texture.direct = {};
        };
        forget_pixels(level.value().textures);
        for (fmt::LevelObject& object : level.value().objects) forget_pixels(object.model.textures);
        const std::lock_guard lock(mutex_);
        levels_.emplace(path, std::move(level.value()));
        return Done::ok();
    }
    if (path.ends_with(".BOF")) {
        const auto model = fmt::parse_bof(file);
        if (!model) return skip(model.error());
        if (auto done = textures_.add_model(path, model.value().textures); !done) return done;
        return is_second("BOF") ? Done::ok() : write_model(open::write_skin_model(model.value(), options));
    }
    if (path.ends_with(".BLO")) {
        const auto model = fmt::parse_blo(file);
        if (!model) return skip(model.error());
        if (auto done = textures_.add_model(path, model.value().textures); !done) return done;
        return is_second("BLO") ? Done::ok() : write_model(open::write_static_model(model.value(), options));
    }
    if (path.ends_with(".NMC")) {
        const auto placement = fmt::parse_nmc(file);
        if (!placement) return skip(placement.error());
        return output_.write("levels/" + name + ".json", open::write_placement(placement.value()));
    }
    if (path.ends_with(".STE")) {
        const auto streams = fmt::parse_animation_streams(file);
        if (!streams) return skip(streams.error());
        sh::json::Writer json(true);
        json.begin_object().key("frames_at").begin_array();
        for (const std::int32_t offset : streams.value()) json.value(offset);
        json.end_array().end_object();
        return output_.write("tables/animation_streams.json", json.str());
    }
    const auto demo = fmt::parse_key_demo(file);
    if (!demo) return skip(demo.error());
    return output_.write("demos/" + name + ".json", open::write_key_demo(demo.value()));
}

std::vector<Task> OpenExport::level_tasks() {
    std::vector<Task> tasks;
    for (const auto& [path, level] : levels_) {
        std::uint64_t polygons = 1;
        for (const fmt::LevelCell& cell : level.cells) polygons += cell.polygons.size();
        tasks.push_back({path, polygons, [this, &path, &level] { return write_level(path, level); }});
    }
    return tasks;
}

Done OpenExport::write_level(const std::string& path, const fmt::Level& level) {
    const std::string name = name_of(path);
    const auto glb = open::write_level(
        level, {pictures_of(path), name, [this](std::string_view picture) { return textures_.find(picture); }});
    return glb ? output_.write("levels/" + name + ".glb", glb.value()) : Done::fail(path + ": " + glb.error());
}

Done OpenExport::write_level_list(const std::map<std::int32_t, std::vector<std::string>>& titles) {
    const auto link_file = archive_.read("LEVEL1/LEVELLNK/LEVELS.LK"), map_file = archive_.read("LEVEL1/MAPS/MAPINFO");
    if (!link_file || !map_file) return Done::fail(!link_file ? link_file.error() : map_file.error());
    auto links = fmt::parse_level_links(link_file.value());
    const auto maps = fmt::parse_map_info(map_file.value());
    if (!links || !maps) return Done::fail(!links ? links.error() : maps.error());
    open::LevelList list;
    list.links = std::move(links.value());
    for (std::size_t i = 0; i < fmt::kLevelNames.size(); ++i) {
        const std::string path = "LEVEL1/BLF/" + std::string(fmt::kLevelNames[i]) + ".BLF";
        if (fmt::kLevelNames[i].empty() || !archive_.has(path)) continue;
        open::LevelEntry& level = list.levels.emplace_back();
        level.number = static_cast<std::int32_t>(i);
        level.name = fmt::kLevelNames[i];
        if (const auto title = titles.find(level.number); title != titles.end()) level.title = title->second;
        const auto map = std::ranges::find(maps.value(), level.number, &fmt::MapPlacement::level);
        if (map != maps.value().end()) level.map = *map;
    }
    return output_.write("levels.json", open::write_level_list(list));
}

}  // namespace blasto::import
