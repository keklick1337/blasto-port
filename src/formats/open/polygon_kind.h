#pragma once

#include "formats/blasto/static_polygon.h"
#include "formats/open/report.h"

#include <compare>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::open {

// All that a polygon of a level has besides its corners. In a glTF file it is the name of the material, because a name
// comes through every modeller: "pix/tele metal no_collision fx:SIGN:2:1" (docs/FORMATS.md, "Names of materials").
struct PolygonKind {
    fmt::PolygonType type = fmt::PolygonType::Gouraud;
    bool visible = true;
    bool translucent = false;
    std::int16_t texture = -1;
    std::uint16_t flags = 0;  // without kUnreadFlag
    std::uint8_t instance = 0;
    std::uint8_t part = 0;
    std::uint8_t depth_layer = 0;
    std::uint8_t collision_skip = 0;

    auto operator<=>(const PolygonKind&) const = default;
};

// On most polygons of the disc, read by nothing; it would only make the names longer.
inline constexpr std::uint16_t kUnreadFlag = 0x0080;

// Names in the names of materials and nodes: words are separated by spaces, so a space in a name becomes '~'.
std::string escaped_name(std::string_view name);
std::string unescaped_name(std::string_view word);
// "door.001" -> "door": Blender numbers a name that is there already.
std::string_view without_copy_number(std::string_view name);

PolygonKind kind_of(const fmt::StaticPolygon& polygon);
void apply_kind(const PolygonKind& kind, fmt::StaticPolygon& polygon);

// The name of the material. `effects`: the level's or the model's effect_names.
std::string kind_name(const PolygonKind& kind, std::span<const std::string> textures,
                      std::span<const std::string> effects);

// A name read back. `kind.texture` and the effect in `kind.flags` are left open: the caller looks the names up, and
// makes room for new ones.
struct ParsedKind {
    PolygonKind kind;
    std::string texture;               // "" for "colour" and "wall"; "#3" is number 3 of the list
    std::string effect;                // "" = none; "#12" is number 12
    std::vector<std::string> unknown;  // words that mean nothing
};
ParsedKind parse_kind(std::string_view name);

// The number behind '#', or -1.
int listed_number(std::string_view word);

}  // namespace blasto::open
