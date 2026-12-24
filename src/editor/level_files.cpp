#include "editor/level_files.h"

#include "editor/document/geometry.h"
#include "editor/panels/mod_files.h"
#include "engine/mods/manifest.h"
#include "engine/mods/load_order.h"
#include "formats/common/json.h"
#include "formats/open/level.h"
#include "formats/open/placement.h"
#include "game/level/geometry.h"
#include "game/level/level_table.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <system_error>

namespace blasto::editor {

namespace fs = std::filesystem;
using Status = sh::Result<void>;

namespace {

struct LevelPicture {
    std::string path, name;
    open::PictureSize size;
};
// The pictures of the levels of the disc.
std::vector<LevelPicture> level_pictures(const DataSource& data) {
    std::vector<LevelPicture> out;
    const auto text = data.read("textures/index.json");
    if (!text) return out;
    const auto index = sh::json::parse(*text);
    if (!index || !index.value().is_array()) return out;
    for (const auto& item : index.value().array()) {
        const auto *path = item.find("path"), *name = item.find("name"), *width = item.find("width"),
                   *height = item.find("height");
        if (path == nullptr || name == nullptr || width == nullptr || height == nullptr) continue;
        if (!path->string().starts_with("LEVEL1/BLF/")) continue;
        out.push_back({path->string(),
                       name->string(),
                       {static_cast<std::uint16_t>(width->integer()), static_cast<std::uint16_t>(height->integer())}});
    }
    return out;
}

// The file only says how large the pictures of its own are; those of other levels are asked for by their name.
void size_the_others(const DataSource& data, std::shared_ptr<const fmt::Level>& level) {
    const auto unknown = [](const fmt::Texture& t) { return t.width == 0; };
    if (std::ranges::none_of(level->textures, unknown)) return;
    std::map<std::string, open::PictureSize> sizes;
    for (LevelPicture& p : level_pictures(data)) sizes.try_emplace(std::move(p.name), p.size);
    auto changed = std::make_shared<fmt::Level>(*level);
    for (std::size_t i = 0; i < changed->textures.size() && i < changed->texture_names.size(); ++i) {
        fmt::Texture& t = changed->textures[i];
        const auto known = sizes.find(changed->texture_names[i]);
        if (!unknown(t) || known == sizes.end()) continue;
        t.name = known->first;
        t.width = known->second.width, t.height = known->second.height;
    }
    level = std::move(changed);
}

}  // namespace

sh::Result<LevelFiles> load_level(const DataSource& data, const std::string& name) {
    using R = sh::Result<LevelFiles>;
    const LevelTable table(data);
    GeometryCache cache(data, table);
    const s32 number = table.number(name);
    if (number < 0) return R::fail("no level " + name);
    LevelFiles out;
    const auto geometry = cache.level(number);
    if (!geometry) return R::fail(cache.error());
    out.level = std::shared_ptr<const fmt::Level>(geometry, &geometry->file);
    size_the_others(data, out.level);
    if (const auto placement = cache.placement(number))
        out.placement = *placement;
    else
        out.placement = empty_placement();
    return R::ok(std::move(out));
}

sh::Result<std::map<std::string, std::string>> write_level_files(const DataSource& data, const std::string& name,
                                                                 const fmt::Level& level,
                                                                 const fmt::LevelPlacement& placement) {
    using R = sh::Result<std::map<std::string, std::string>>;
    // Where the pictures are: those of the level itself, of others by their name.
    std::map<std::string, std::string> own, others;
    for (LevelPicture& p : level_pictures(data))
        (p.path.starts_with("LEVEL1/BLF/" + name + "/") ? own : others).try_emplace(std::move(p.name), p.path);
    // Pictures a mod added are in no index.
    for (const std::string& picture : level.texture_names) {
        const std::string path = "LEVEL1/BLF/" + name + "/" + fmt::texture_file_name(picture);
        if (!own.contains(picture) && data.read("textures/" + path + ".png")) own.emplace(picture, path);
    }
    fmt::Level out = level;
    std::map<std::string, open::PictureSize> sizes;
    out.textures.resize(out.texture_names.size());
    for (std::size_t i = 0; i < out.textures.size(); ++i) {
        fmt::Texture& t = out.textures[i];
        if (t.width == 0) continue;
        sizes[out.texture_names[i]] = {t.width, t.height};
        if (!own.contains(out.texture_names[i])) t.width = t.height = 0;  // asked for below
    }
    open::LevelWriteOptions options;
    options.name = name;
    options.texture_folder = "../textures/LEVEL1/BLF/" + name + "/";
    options.find_picture = [&](std::string_view wanted) -> std::optional<open::Picture> {
        const auto path = others.find(std::string(wanted));
        const auto size = sizes.find(std::string(wanted));
        if (path == others.end() || size == sizes.end()) return std::nullopt;
        return open::Picture{"../textures/" + path->second + ".png", size->second};
    };
    const auto glb = open::write_level(out, options);
    if (!glb) return R::fail(glb.error());
    std::map<std::string, std::string> files;
    files["convert/levels/" + name + ".glb"].assign(glb.value().begin(), glb.value().end());
    files["convert/levels/" + name + ".json"] = open::write_placement(placement);
    return R::ok(std::move(files));
}

fmt::Level empty_level() {
    fmt::Level level;
    level.columns = level.rows = 8;
    level.cell_width = level.cell_height = level.cell_depth = 4096;
    level.cells.resize(64);
    for (std::int32_t i = 0; i < 64; ++i) {
        auto& cell = level.cells[static_cast<std::size_t>(i)];
        cell.column = i % 8, cell.row = i / 8;
        cell.origin_x = cell.column * 4096 & ~0x3FFF, cell.origin_z = cell.row * 4096 & ~0x3FFF;
    }
    level.effect_names.resize(64);
    return level;
}

fmt::LevelPlacement empty_placement() {
    fmt::LevelPlacement p = open::new_placement();
    p.background = "BLACK";
    return p;
}

std::unique_ptr<Document> new_document(const std::string& name) {
    auto document =
        std::make_unique<Document>(name, std::make_shared<const fmt::Level>(empty_level()), empty_placement());
    // Without banks of its own it would be silent, the weapons too.
    document->describe({name}, "SPORT1");
    Document::Edit edit(*document, "new level");
    document->change_environment().draw_distance = 6500;  // as far as the wide levels of the disc
    // Something to stand on.
    Shape floor;
    floor.like.colours.fill({96, 104, 118});
    floor.like.set_surface(fmt::surface::kTile);
    constexpr std::int32_t kMiddle = 16384, kHalf = 4096;
    add_plane(*document, floor, {kMiddle - kHalf, 0, kMiddle - kHalf}, {kMiddle + kHalf, 0, kMiddle + kHalf});
    document->change<Start>(0) = {{kMiddle, -200, kMiddle - 2048}, 0};
    return document;
}

DataSource with_files(DataSource below, std::map<std::string, std::string> files) {
    const auto own = std::make_shared<const std::map<std::string, std::string>>(std::move(files));
    const auto edited = [own](const std::string& path) -> const std::string* {
        for (const std::string& name : {path, "convert/" + path})
            if (const auto it = own->find(name); it != own->end()) return &it->second;
        return nullptr;
    };
    DataSource source = below;
    source.read = [edited, read = below.read](const std::string& path) {
        const std::string* text = edited(path);
        return text != nullptr ? std::optional(*text) : read(path);
    };
    source.from_mod = [edited, from_mod = below.from_mod](const std::string& path) {
        return edited(path) != nullptr || (from_mod && from_mod(path));
    };
    return source;
}

std::shared_ptr<const fmt::Texture> picture_by_name(const DataSource& data, const std::string& name, int width,
                                                    int height) {
    const LevelTable table(data);
    GeometryCache cache(data, table);
    for (const open::LevelEntry& level : table.levels()) {
        const auto geometry = cache.level(level.number);
        if (!geometry) continue;
        const fmt::Level& file = geometry->file;
        for (std::size_t i = 0; i < file.texture_names.size() && i < file.textures.size(); ++i)
            if (file.texture_names[i] == name && file.textures[i].width != 0)
                return std::make_shared<const fmt::Texture>(file.textures[i]);
    }
    if (width <= 0 || height <= 0) return nullptr;
    auto size = std::make_shared<fmt::Texture>();
    size->name = name;
    size->width = static_cast<std::uint16_t>(width), size->height = static_cast<std::uint16_t>(height);
    return size;
}

std::string usual_script(const Document& document, const Knowledge& knowledge, const std::string& object) {
    std::map<std::string, int> count;
    document.placements().each([&](Id, const Placement& p) {
        if (p.object == object && !p.script.empty()) ++count[p.script];
    });
    const auto most =
        std::max_element(count.begin(), count.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (most != count.end()) return most->first;
    return knowledge.script(object) != nullptr ? object : std::string();
}

Status make_mod(const fs::path& mods, const std::string& id, const std::string& name) {
    std::error_code ec;
    const fs::path root = mods / id;
    if (fs::exists(root, ec)) return Status::fail("there is already a folder " + root.string());
    fs::create_directories(root, ec);
    if (ec) return Status::fail("cannot make " + root.string() + ": " + ec.message());
    sh::mods::Manifest m;
    m.id = id;
    m.name = name.empty() ? id : name;
    m.version = {1, 0, 0, {}};
    m.version_text = "1.0.0";
    m.min_engine_version = sh::mods::kEngineVersion;
    m.requires_restart = false;
    m.requires_restart_named = true;
    return write_whole_file(root / sh::mods::kManifestFile, bytes_of(sh::mods::write_manifest_json(m)));
}

}  // namespace blasto::editor
