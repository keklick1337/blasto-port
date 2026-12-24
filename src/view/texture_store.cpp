#include "view/texture_store.h"

#include "engine/log/sh_log.h"
#include "formats/blasto/texture.h"
#include "formats/open/picture.h"
#include "formats/png/sh_png.h"
#include "i18n/mini_json.h"

#include <algorithm>
#include <array>
#include <cctype>

namespace blasto::view {

namespace {

std::string upper(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

// Where the original's names of TIM files are looked for. What is always loaded comes first.
constexpr std::array<std::string_view, 6> kFolders = {"LEVEL1/PRELOAD/", "LEVEL1/TIM/", "LEVEL1/TIM/ENV/",
                                                      "LEVEL1/TIM/FRONTEND/", "LEVEL1/TIM/BGROUNDS/", "LEVEL1/MAPS/"};

// Pictures of levels and models are tiles whose coordinates may run past an edge when a script moves them.
bool is_tile(const std::string& path) {
    return path.find("/BLF/") != std::string::npos || path.find("/BOF/") != std::string::npos ||
           path.find("/BLO/") != std::string::npos || path == "LEVEL1/PRELOAD/LAVA";
}

}  // namespace

TextureStore::TextureStore(sh::gfx::Textures& textures, ReadFile read) : textures_(textures), read_(std::move(read)) {}

TextureStore::~TextureStore() { clear(); }

void TextureStore::clear() {
    for (const Entry& e : entries_)
        if (e.texture.id) textures_.destroy(e.texture.id);
    entries_.clear();
    by_path_.clear();
    by_name_.clear();
    by_level_name_.clear();
    reported_.clear();
    missing_.clear();
    indexed_ = false;
}

int TextureStore::reload() {
    int count = 0;
    missing_.clear();
    reported_.clear();
    for (Entry& e : entries_) {
        if (!e.loaded) continue;
        if (!e.texture.id) {  // there was none: perhaps there is one now
            e.loaded = false;
            continue;
        }
        if (const std::optional<Pixels> image = pixels(e.path))
            count += textures_.replace(e.texture.id, image->width, image->height, image->rgba) ? 1 : 0;
    }
    return count;
}

void TextureStore::read_index() {
    indexed_ = true;
    const std::optional<std::string> text = read_("convert/textures/index.json");
    if (!text) {
        SH_WARN("[TEXTURES] convert/textures/index.json is missing: no imported data");
        return;
    }
    auto parsed = sh::i18n::json::parse(*text);
    if (!parsed) {
        SH_WARN("[TEXTURES] index.json: %s", parsed.error().c_str());
        return;
    }
    for (const auto& item : parsed.value().items) {
        const auto* path = item.find("path");
        const auto* name = item.find("name");
        const auto* width = item.find("width");
        const auto* height = item.find("height");
        if (!path || !width || !height) continue;
        const auto flag = [&item](const char* key) {
            const auto* v = item.find(key);
            return v && v->boolean;
        };
        Entry e;
        e.path = path->string;
        e.texture.width = static_cast<std::uint16_t>(width->integer);
        e.texture.height = static_cast<std::uint16_t>(height->integer);
        e.texture.holes = flag("holes");
        e.texture.translucent = flag("translucent");
        e.texture.solid = flag("solid");
        e.repeat = is_tile(e.path);
        const std::size_t index = entries_.size();
        by_path_.emplace(upper(e.path), index);
        if (e.path.find("/BLF/") != std::string::npos && name) by_level_name_.emplace(name->string, index);
        entries_.push_back(std::move(e));
    }
    for (auto it = kFolders.rbegin(); it != kFolders.rend(); ++it) {
        for (std::size_t i = 0; i < entries_.size(); ++i) {
            const std::string path = upper(entries_[i].path);
            if (path.starts_with(*it) && path.find('/', it->size()) == std::string::npos)
                by_name_[path.substr(it->size())] = i;
        }
    }
}

std::optional<TextureStore::Pixels> TextureStore::pixels(const std::string& path) const {
    const std::optional<std::string> file = read_("convert/textures/" + path + ".png");
    if (!file) {
        SH_WARN("[TEXTURES] %s.png is missing", path.c_str());
        return std::nullopt;
    }
    auto image = sh::png::decode_rgba8({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
    if (!image) {
        SH_WARN("[TEXTURES] %s.png: %s", path.c_str(), image.error().c_str());
        return std::nullopt;
    }
    return Pixels{static_cast<int>(image.value().width), static_cast<int>(image.value().height),
                  std::move(image.value().pixels)};
}

bool TextureStore::known(const std::string& path) {
    if (!indexed_) read_index();
    const std::string key = upper(path);
    if (by_path_.contains(key)) return true;
    if (missing_.contains(key)) return false;
    if (!read_("convert/textures/" + path + ".png")) {
        missing_.insert(key);
        return false;
    }
    const std::optional<Pixels> image = pixels(path);
    if (!image) {
        missing_.insert(key);
        return false;
    }
    Entry e;
    e.path = path;
    // The size the original would give it: coordinates have 8 bits.
    const open::PictureSize size =
        open::texel_size(static_cast<std::uint32_t>(image->width), static_cast<std::uint32_t>(image->height));
    e.texture.width = size.width;
    e.texture.height = size.height;
    for (std::size_t i = 3; i < image->rgba.size(); i += 4) {
        const std::uint8_t alpha = image->rgba[i];
        (alpha == fmt::kAlphaHole    ? e.texture.holes
         : alpha == fmt::kAlphaSolid ? e.texture.solid
                                     : e.texture.translucent) = true;
    }
    e.repeat = is_tile(path);
    by_path_.emplace(key, entries_.size());
    entries_.push_back(std::move(e));
    return true;
}

Texture TextureStore::load(std::size_t index) {
    Entry& e = entries_[index];
    if (e.loaded) return e.texture;
    e.loaded = true;
    const std::optional<Pixels> image = pixels(e.path);
    if (!image) return e.texture;
    sh::gfx::TextureOptions options;
    options.wrap_u = options.wrap_v = e.repeat ? sh::gfx::Wrap::Repeat : sh::gfx::Wrap::Clamp;
    options.name = e.path;
    e.texture.id = textures_.create(image->width, image->height, image->rgba, options);
    return e.texture;
}

Texture TextureStore::by_path(const std::string& path) {
    return known(path) ? load(by_path_.at(upper(path))) : Texture{};
}

bool TextureStore::has(const std::string& path) { return known(path); }

Texture TextureStore::find(std::string_view name) {
    if (!indexed_) read_index();
    const auto it = by_name_.find(upper(name));
    if (it != by_name_.end()) return load(it->second);
    if (name.empty() || reported_.contains(std::string(name))) return {};
    for (const std::string_view folder : kFolders) {
        const std::string path = std::string(folder) + std::string(name);
        if (known(path)) return by_path(path);
    }
    if (reported_.emplace(std::string(name), true).second)
        SH_WARN("[TEXTURES] no picture is called '%.*s'", static_cast<int>(name.size()), name.data());
    return {};
}

Texture TextureStore::level_texture(std::string_view level, std::string_view name) {
    if (!indexed_) read_index();
    const std::string own = "LEVEL1/BLF/" + std::string(level) + "/" + fmt::texture_file_name(name);
    if (known(own)) return by_path(own);
    if (const auto it = by_level_name_.find(std::string(name)); it != by_level_name_.end()) return load(it->second);
    if (const auto it = by_name_.find(upper(name)); it != by_name_.end()) return load(it->second);
    if (!name.empty() && reported_.emplace(std::string(name), true).second)
        SH_LOG("[TEXTURES] %.*s: no picture for '%.*s'", static_cast<int>(level.size()), level.data(),
               static_cast<int>(name.size()), name.data());
    return {};
}

}  // namespace blasto::view
