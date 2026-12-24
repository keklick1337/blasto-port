#include "import/converters.h"

#include "formats/blasto/texture.h"
#include "formats/common/json.h"
#include "formats/png/sh_png.h"

#include <algorithm>
#include <set>

namespace blasto::import {
namespace {

constexpr int kPngLevel = 6;

std::string without_extension(const std::string& path) { return path.substr(0, path.rfind('.')); }

std::string two_digits(std::size_t number) { return (number < 10 ? "0" : "") + std::to_string(number); }

}  // namespace

sh::Result<void> TextureExport::add(const std::string& path, const std::string& source, const fmt::Texture& texture) {
    const std::size_t palettes = std::max<std::size_t>(1, texture.palettes.size());
    Entry entry{path, source, texture.name, texture.width, texture.height, texture.bits, texture.palettes.size()};
    entry.vram_x = texture.vram_x;
    entry.vram_y = texture.vram_y;
    for (std::size_t p = 0; p < palettes; ++p) {
        const fmt::TextureClasses classes = fmt::classify(texture, p);
        entry.holes |= classes.holes;
        entry.translucent |= classes.translucent;
        entry.solid |= classes.solid;
        sh::png::Image image{texture.width, texture.height, sh::png::ColorType::Rgba, fmt::to_rgba8(texture, p)};
        const auto png = sh::png::encode(image, kPngLevel);
        if (!png) {
            output_.skip(source, path + ": " + png.error());
            return sh::Result<void>::ok();
        }
        const std::string suffix = p == 0 ? ".png" : "." + std::to_string(p) + ".png";
        if (const auto written = output_.write("textures/" + path + suffix, png.value()); !written) {
            return written;
        }
    }
    const std::lock_guard lock(mutex_);
    entries_.push_back(std::move(entry));
    return sh::Result<void>::ok();
}

sh::Result<void> TextureExport::add_model(const std::string& path, const std::vector<fmt::Texture>& textures) {
    for (std::size_t i = 0; i < textures.size(); ++i) {
        const auto added = add(without_extension(path) + "/" + two_digits(i), path, textures[i]);
        if (!added) {
            return added;
        }
    }
    return sh::Result<void>::ok();
}

sh::Result<void> TextureExport::convert_tim(const std::string& path, Bytes file) {
    const auto texture = fmt::parse_tim_texture(file, "");
    if (texture) return add(without_extension(path), path, texture.value());
    output_.skip(path, texture.error());
    return sh::Result<void>::ok();
}

sh::Result<void> TextureExport::add_level(const std::string& path, const fmt::Level& level) {
    std::set<std::string> used;
    for (const fmt::Texture& texture : level.textures) {
        if (texture.width == 0) {
            continue;  // in another file
        }
        const std::string name = fmt::texture_file_name(texture.name);
        if (!used.insert(name).second) {
            output_.skip(path, "a second texture named " + name);
            continue;
        }
        if (const auto added = add(without_extension(path) + "/" + name, path, texture); !added) {
            return added;
        }
    }
    return sh::Result<void>::ok();
}

sh::Result<void> TextureExport::finish() {
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) { return a.path < b.path; });
    sh::json::Writer json(true);
    json.begin_array();
    for (const Entry& entry : entries_) {
        json.inline_next().begin_object();
        json.member("path", entry.path).member("source", entry.source);
        if (!entry.name.empty()) {
            json.member("name", entry.name);
        }
        json.member("width", entry.width).member("height", entry.height).member("bits", entry.bits);
        json.member("palettes", entry.palettes);
        json.member("holes", entry.holes).member("translucent", entry.translucent).member("solid", entry.solid);
        if (entry.vram_x != 0 || entry.vram_y != 0) {
            json.key("vram").begin_array().value(entry.vram_x).value(entry.vram_y).end_array();
        }
        json.end_object();
    }
    json.end_array();
    return output_.write("textures/index.json", json.str());
}

std::optional<open::Picture> TextureExport::find(std::string_view name) const {
    const auto picture = [](const Entry& entry) {
        return open::Picture{
            "../textures/" + entry.path + ".png",
            open::PictureSize{static_cast<std::uint16_t>(entry.width), static_cast<std::uint16_t>(entry.height)}};
    };
    const auto of_level = std::ranges::find_if(entries_, [&](const Entry& entry) {
        return entry.name == name && entry.path.find("/BLF/") != std::string::npos;
    });
    if (of_level != entries_.end()) return picture(*of_level);
    const auto loose = std::ranges::find_if(entries_, [&](const Entry& entry) {
        return entry.source.ends_with(".TIM") && entry.path.substr(entry.path.rfind('/') + 1) == name;
    });
    return loose != entries_.end() ? std::optional(picture(*loose)) : std::nullopt;
}

}  // namespace blasto::import
