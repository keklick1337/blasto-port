#include "formats/open/polygon_kind.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <utility>

namespace blasto::open {
namespace {

namespace flags = fmt::polygon_flags;
using fmt::PolygonType;

constexpr std::string_view kNoTexture = "colour", kInvisible = "wall";

constexpr std::array<std::string_view, 16> kSurfaces = {
    "",         "tile",  "rock",     "surface3",  "unsafe", "passable", "crusher", "lava",
    "surface8", "metal", "conveyor", "waterfall", "sand",   "grass",    "ghost",   "hurts"};

struct FlagName {
    std::uint16_t flag;
    std::string_view name;
};
constexpr std::array<FlagName, 5> kFlags = {{{flags::kPassesProjectiles, "shot_through"},
                                             {flags::kNearCamera, "near_camera"},
                                             {flags::kEffectMarker, "marker"},
                                             {flags::kNoCollision, "no_collision"},
                                             {flags::kCurrent, "current"}}};

bool plain(std::string_view name) {
    return !name.empty() && name.front() != '#' && name != kNoTexture && name != kInvisible &&
           std::none_of(name.begin(), name.end(), [](char c) {
               return c == '~' || c == ':' || static_cast<unsigned char>(c) < ' ' ||
                      static_cast<unsigned char>(c) > '~';
           });
}

// The name, or "#3" when it does not lead back to the same entry.
std::string listed(std::span<const std::string> names, std::size_t index) {
    if (index < names.size() && plain(names[index]) &&
        std::find(names.begin(), names.end(), names[index]) == names.begin() + static_cast<std::ptrdiff_t>(index)) {
        return escaped_name(names[index]);
    }
    return "#" + std::to_string(index);
}

template <typename T>
bool number(std::string_view text, T& out, int most) {
    int value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size() || value < 0 || value > most) return false;
    out = static_cast<T>(value);
    return true;
}

}  // namespace

std::string escaped_name(std::string_view name) {
    std::string out(name);
    std::replace(out.begin(), out.end(), ' ', '~');
    return out;
}

std::string unescaped_name(std::string_view word) {
    std::string out(word);
    std::replace(out.begin(), out.end(), '~', ' ');
    return out;
}

std::string_view without_copy_number(std::string_view name) {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    if (name.size() > 4 && name[name.size() - 4] == '.' && std::all_of(name.end() - 3, name.end(), digit)) {
        name.remove_suffix(4);
    }
    return name;
}

PolygonKind kind_of(const fmt::StaticPolygon& p) {
    return {p.type,     p.visible, p.translucent, p.texture,       static_cast<std::uint16_t>(p.flags & ~kUnreadFlag),
            p.instance, p.part,    p.depth_layer, p.collision_skip};
}

void apply_kind(const PolygonKind& kind, fmt::StaticPolygon& p) {
    p.type = kind.type;
    p.visible = kind.visible;
    p.translucent = kind.translucent;
    p.texture = kind.texture;
    p.flags = kind.flags;
    p.instance = kind.instance;
    p.part = kind.part;
    p.depth_layer = kind.depth_layer;
    p.collision_skip = kind.collision_skip;
}

std::string kind_name(const PolygonKind& kind, std::span<const std::string> textures,
                      std::span<const std::string> effects) {
    std::string name(!kind.visible ? kInvisible : kNoTexture);
    if (kind.visible && kind.texture >= 0) name = listed(textures, static_cast<std::size_t>(kind.texture));
    const auto add = [&name](std::string_view word) {
        if (!word.empty()) name.append(1, ' ').append(word);
    };
    if (kind.type == PolygonType::Water) add("water");
    // Without a picture the first word does not tell these from polygons that never had one.
    if (kind.type == PolygonType::TexturedGouraud && (!kind.visible || kind.texture < 0)) add("textured");
    add(kSurfaces[kind.flags & flags::kSurfaceMask]);
    for (const FlagName& flag : kFlags) {
        if ((kind.flags & flag.flag) != 0) add(flag.name);
    }
    const int effect = static_cast<std::int16_t>(kind.flags) >> flags::kEffectShift;
    const std::string ids = ":" + std::to_string(kind.instance) + ":" + std::to_string(kind.part);
    if (effect > 0) {
        add("fx:" + listed(effects, static_cast<std::size_t>(effect - 1)) + ids);
    } else if (effect < 0) {
        add("fx:#" + std::to_string((effect & 0x3F) - 1) + ids);
    } else if (kind.instance != 0 || kind.part != 0) {
        add("id" + ids);
    }
    if (kind.depth_layer != 0) add("layer:" + std::to_string(kind.depth_layer));
    if (kind.collision_skip != 0) add("skip:" + std::to_string(kind.collision_skip));
    if (kind.translucent) add("add");
    return name;
}

int listed_number(std::string_view word) {
    int out = -1;
    if (word.size() < 2 || word.front() != '#' || !number(word.substr(1), out, 0x7FFF)) return -1;
    return out;
}

ParsedKind parse_kind(std::string_view name) {
    name = without_copy_number(name);
    ParsedKind out;
    PolygonKind& kind = out.kind;
    bool first = true;
    std::size_t at = 0;
    while ((at = name.find_first_not_of(' ', at)) != std::string_view::npos) {
        const std::size_t end = std::min(name.find(' ', at), name.size());
        const std::string_view word = name.substr(at, end - at);
        at = end;
        if (std::exchange(first, false)) {
            if (word == kInvisible) {
                kind.visible = false;
            } else if (word != kNoTexture) {
                out.texture = unescaped_name(word);
                kind.type = PolygonType::TexturedGouraud;
            }
            continue;
        }
        if (word == "water") {
            kind.type = PolygonType::Water;
            continue;
        }
        if (word == "textured") {
            kind.type = PolygonType::TexturedGouraud;
            continue;
        }
        if (word == "add") {
            kind.translucent = true;
            continue;
        }
        if (const auto it = std::find(kSurfaces.begin() + 1, kSurfaces.end(), word); it != kSurfaces.end()) {
            kind.flags = static_cast<std::uint16_t>((kind.flags & ~flags::kSurfaceMask) | (it - kSurfaces.begin()));
            continue;
        }
        if (const auto it = std::find_if(kFlags.begin(), kFlags.end(), [&](const auto& f) { return f.name == word; });
            it != kFlags.end()) {
            kind.flags |= it->flag;
            continue;
        }
        if (word.starts_with("layer:") && number(word.substr(6), kind.depth_layer, 15)) continue;
        if (word.starts_with("skip:") && number(word.substr(5), kind.collision_skip, 15)) continue;
        // fx:NAME, fx:NAME:instance, fx:NAME:instance:part, id:instance:part
        if (word.starts_with("fx:") || word.starts_with("id:")) {
            std::string_view rest = word.substr(3);
            bool good = true;
            if (word.starts_with("fx:")) {
                out.effect = unescaped_name(rest.substr(0, rest.find(':')));
                good = !out.effect.empty();
                rest = rest.find(':') == std::string_view::npos ? std::string_view{} : rest.substr(rest.find(':') + 1);
            }
            if (!rest.empty()) good = number(rest.substr(0, rest.find(':')), kind.instance, 255) && good;
            if (const auto colon = rest.find(':'); colon != std::string_view::npos) {
                good = number(rest.substr(colon + 1), kind.part, 255) && good;
            }
            if (good) continue;
        }
        out.unknown.emplace_back(word);
    }
    return out;
}

}  // namespace blasto::open
