#include "formats/open/named_lists.h"

#include "formats/blasto/texture.h"
#include "formats/common/json.h"

#include <algorithm>

namespace blasto::open {

std::string picture_number(std::size_t index) { return (index < 10 ? "0" : "") + std::to_string(index); }

std::vector<std::string> picture_names(const std::vector<fmt::Texture>& textures) {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < textures.size(); ++i) {
        names.push_back(textures[i].name.empty() ? picture_number(i) : textures[i].name);
    }
    return names;
}

void add_new_pictures(const std::vector<std::string>& names, const std::vector<PictureSize>& sizes,
                      std::vector<fmt::Texture>& textures) {
    for (std::size_t i = textures.size(); i < names.size(); ++i) {
        fmt::Texture& texture = textures.emplace_back();
        texture.name = names[i];
        texture.width = sizes[i].width != 0 ? sizes[i].width : kUnknownSize.width;
        texture.height = sizes[i].height != 0 ? sizes[i].height : kUnknownSize.height;
        texture.bits = 8;
    }
}

std::string extras_text(const std::string& extras, std::string_view key) {
    if (extras.empty()) return {};
    const auto parsed = sh::json::parse(extras);
    const auto* value = parsed ? parsed.value().find(key) : nullptr;
    return value != nullptr && value->is_string() ? value->string() : std::string();
}

std::vector<std::string> name_words(std::string_view name) {
    name = without_copy_number(name);
    std::vector<std::string> out;
    std::size_t at = 0;
    while ((at = name.find_first_not_of(' ', at)) != std::string_view::npos) {
        const std::size_t end = std::min(name.find(' ', at), name.size());
        out.emplace_back(name.substr(at, end - at));
        at = end;
    }
    return out;
}

std::string kind_words(const sh::gltf::ReadMaterial& material) {
    const std::string whole = extras_text(material.extras, "blasto");
    const std::string_view name = without_copy_number(material.name);
    constexpr std::size_t kShortestCut = 50;
    return whole.size() > name.size() && name.size() >= kShortestCut && whole.starts_with(name) ? whole : material.name;
}

std::string picture_name(const sh::gltf::ReadImage& image) {
    std::string_view name = image.uri.empty() ? image.name : image.uri;
    if (const auto slash = name.find_last_of("/\\"); slash != std::string_view::npos) name.remove_prefix(slash + 1);
    name = without_copy_number(name);
    if (const auto dot = name.rfind('.'); dot != std::string_view::npos && name.size() - dot <= 5) {
        const std::string_view extension = name.substr(dot + 1);
        if (extension == "png" || extension == "PNG" || extension == "jpg" || extension == "jpeg") {
            name = without_copy_number(name.substr(0, dot));
        }
    }
    return std::string(name);
}

int NamedLists::texture(std::string_view name, bool add, fmt::Bytes picture) {
    if (const int number = listed_number(name); number >= 0) {
        if (static_cast<std::size_t>(number) < textures_.size()) return number;
        return -1;
    }
    // A picture's file has another spelling than its name in the list ("pix/tele", "pix_tele.png").
    const std::string file = fmt::texture_file_name(name);
    const auto exact = std::find(textures_.begin(), textures_.end(), name);
    const auto found =
        exact != textures_.end() ? exact : std::find_if(textures_.begin(), textures_.end(), [&](const std::string& t) {
            return fmt::texture_file_name(t) == file;
        });
    if (found != textures_.end()) {
        const auto index = static_cast<std::size_t>(found - textures_.begin());
        if (sizes_[index].width == 0) {
            if (const auto known = find_ ? find_(*found) : std::nullopt; known && known->size.width != 0) {
                sizes_[index] = known->size;
            } else if (const auto size = png_size(picture)) {
                sizes_[index] = *size;
            }
        }
        return static_cast<int>(index);
    }
    if (!add) return -1;
    constexpr std::size_t kMost = 4096;  // as parse_blf
    if (textures_.size() >= kMost) return -1;
    PictureSize size;
    if (const auto known = find_ ? find_(name) : std::nullopt; known && known->size.width != 0) {
        size = known->size;
    } else if (const auto inside = png_size(picture)) {
        size = *inside;
    } else if (report_ != nullptr) {
        report_->note("the size of the picture \"" + std::string(name) + "\" is not known; 64 x 64 is assumed");
    }
    textures_.emplace_back(name);
    sizes_.push_back(size);
    return static_cast<int>(textures_.size()) - 1;
}

int NamedLists::texture_of(const sh::gltf::ReadFile& file, const sh::gltf::ReadMaterial& material,
                           std::string_view word) {
    if (material.image >= 0) {
        // The picture counts, not what the material was once called.
        const sh::gltf::ReadImage& image = file.images[static_cast<std::size_t>(material.image)];
        const std::string name = picture_name(image);
        const int found = name.empty() ? -1 : texture(name, true, image.bytes);
        if (found >= 0) return found;
    }
    return word.empty() ? -1 : texture(word, false, {});
}

MaterialUse NamedLists::use_of(const sh::gltf::ReadFile& file, const sh::gltf::ReadMaterial& material,
                               std::vector<std::string>& effects) {
    const ParsedKind parsed = parse_kind(kind_words(material));
    const auto note = [&](const std::string& text) {
        if (report_ != nullptr) report_->note("material \"" + material.name + "\": " + text);
    };
    MaterialUse out;
    out.kind = parsed.kind;
    for (const std::string& word : parsed.unknown) note("\"" + word + "\" means nothing");

    // Our invisible polygons have no picture, but "wall" is also what one calls the material of a wall.
    if (!out.kind.visible && material.image >= 0) {
        out.kind.visible = true;
        note("\"wall\" means invisible, but it has a picture and is shown");
    }
    int texture = -1;
    if (out.kind.visible) {
        texture = texture_of(file, material, parsed.texture);
        if (texture < 0 && !parsed.texture.empty()) note("it has no picture, so only its colour is shown");
    }
    if (texture >= 0) {
        out.kind.texture = static_cast<std::int16_t>(texture);
        if (out.kind.type == fmt::PolygonType::Gouraud) out.kind.type = fmt::PolygonType::TexturedGouraud;
        const PictureSize size = sizes_[static_cast<std::size_t>(texture)];
        out.size = size.width != 0 && size.height != 0 ? size : kUnknownSize;
    } else if (out.kind.visible && fmt::is_textured(out.kind.type)) {
        if (out.kind.type == fmt::PolygonType::Water) note("a water surface needs a picture");
        out.kind.type = fmt::PolygonType::Gouraud;
    }
    out.factor = {material.base_color[0], material.base_color[1], material.base_color[2]};

    if (!parsed.effect.empty()) {
        int slot = listed_number(parsed.effect);
        if (slot < 0) {
            const auto known = std::find(effects.begin(), effects.end(), parsed.effect);
            const auto free = std::find(effects.begin(), effects.end(), std::string());
            constexpr std::size_t kMostEffects = 31;  // the number has 6 bits with a sign
            const auto last = effects.begin() + static_cast<std::ptrdiff_t>(std::min(effects.size(), kMostEffects));
            if (known != effects.end()) {
                slot = static_cast<int>(known - effects.begin());
            } else if (free < last) {
                *free = parsed.effect;
                slot = static_cast<int>(free - effects.begin());
            } else {
                note("there are too many effects already");
            }
        }
        if (slot >= 0) {
            out.kind.flags =
                static_cast<std::uint16_t>((out.kind.flags & ((1 << fmt::polygon_flags::kEffectShift) - 1)) |
                                           (slot + 1) << fmt::polygon_flags::kEffectShift);
        }
    }
    return out;
}

std::vector<MaterialUse> NamedLists::uses_of(const sh::gltf::ReadFile& file, const std::vector<int>& meshes,
                                             std::vector<std::string>& effects) {
    std::vector<bool> used(file.materials.size());
    for (const int mesh : meshes) {
        if (mesh < 0 || static_cast<std::size_t>(mesh) >= file.meshes.size()) continue;
        for (const sh::gltf::ReadPrimitive& part : file.meshes[static_cast<std::size_t>(mesh)].primitives) {
            if (part.material >= 0) used[static_cast<std::size_t>(part.material)] = true;
        }
    }
    std::vector<MaterialUse> out(file.materials.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        if (used[i]) out[i] = use_of(file, file.materials[i], effects);
    }
    return out;
}

}  // namespace blasto::open
