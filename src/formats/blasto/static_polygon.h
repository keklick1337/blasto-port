#pragma once

#include "formats/blasto/data_view.h"
#include "formats/blasto/vec.h"

#include <array>
#include <cstdint>
#include <vector>

// The triangles of levels (BLF) and static models (BLO): one record serves drawing and collision
// (docs/FORMATS.md, "Static polygons").
namespace blasto::fmt {

// The polygon types of the original that occur in the files. The number is the index into its size and draw tables.
enum class PolygonType : std::uint8_t {
    Gouraud = 1,          // coloured
    TexturedGouraud = 3,  // textured, vertex colours scale the texture
    Water = 17,           // levels: a water surface; drawn like TexturedGouraud, never part of the collision
};
inline constexpr std::array<PolygonType, 3> kStaticPolygonTypes = {PolygonType::Gouraud, PolygonType::TexturedGouraud,
                                                                   PolygonType::Water};
inline constexpr std::int64_t kPolygonTypes = 20;  // entries of the count tables in the files

constexpr bool is_textured(PolygonType type) { return type != PolygonType::Gouraud; }
// Bytes of a record in the file.
constexpr std::int64_t static_polygon_bytes(PolygonType type) { return is_textured(type) ? 56 : 44; }
// An invisible polygon (a collision wall or a trigger) is the first 32 bytes of the record alone.
inline constexpr std::int64_t kMarkerBytes = 32;

// Bits of StaticPolygon::flags. Bit 0x0080 is set on most polygons and read by nothing.
namespace polygon_flags {
inline constexpr std::uint16_t kSurfaceMask = 0x000F;
inline constexpr std::uint16_t kPassesProjectiles = 0x0010;  // ignored by collision queries of kind 1
inline constexpr std::uint16_t kNearCamera = 0x0020;         // under the player: the camera comes lower and closer
inline constexpr std::uint16_t kEffectMarker = 0x0040;       // an invisible polygon that an effect script may use
inline constexpr std::uint16_t kNoCollision = 0x0100;
inline constexpr std::uint16_t kCurrent = 0x0200;  // pushes swimmers; `instance` numbers the direction in the scripts
inline constexpr int kEffectShift = 10;
}  // namespace polygon_flags

// The surface field: what the player stands on or touches. It is also the last digit of the footstep and landing
// sounds. The names come from the textures that carry the numbers; the comments say what the code does with them.
namespace surface {
inline constexpr std::uint8_t kDefault = 0;
inline constexpr std::uint8_t kTile = 1;
inline constexpr std::uint8_t kRock = 2;
inline constexpr std::uint8_t kUnsafe = 4;    // no place to come back to after a death
inline constexpr std::uint8_t kPassable = 5;  // its height is reported, nothing stops at it (a water surface)
inline constexpr std::uint8_t kCrusher = 6;   // as kUnsafe
inline constexpr std::uint8_t kLava = 7;      // hurts, as kUnsafe
inline constexpr std::uint8_t kMetal = 9;
inline constexpr std::uint8_t kConveyor = 10;   // as kUnsafe; pushes and plays a sound when touched
inline constexpr std::uint8_t kWaterfall = 11;  // a stronger kCurrent
inline constexpr std::uint8_t kSand = 12;
inline constexpr std::uint8_t kGrass = 13;
inline constexpr std::uint8_t kNoCollision = 14;
inline constexpr std::uint8_t kHurts = 15;  // not in the files of the disc
}  // namespace surface

struct StaticPolygon {
    PolygonType type = PolygonType::Gouraud;
    bool visible = true;      // false: a marker, without colours and texture
    std::uint32_t index = 0;  // position among all polygons of the cell or model, in file order
    std::array<Vec3s, 3> vertices;
    Vec3s normal;                  // as stored: 32768 = 1.0. The game shifts it right by 3 when it loads.
    std::uint16_t plane_word = 0;  // plane distance; the game replaces the two low bits by the class below
    std::uint16_t flags = 0;
    std::uint8_t instance = 0;        // which copy of the effect script this polygon belongs to
    std::uint8_t part = 0;            // the group number the effect script addresses its polygons by
    std::uint8_t depth_layer = 0;     // 0..15: pushed back by 32 steps of the ordering table each
    std::uint8_t collision_skip = 0;  // polygons the collision scan may skip after this one
    // Visible polygons:
    std::array<Rgb8, 3> colours;  // 128 = the texture unchanged; without a texture 255 = full
    bool translucent = false;     // additive
    // Textured polygons:
    std::array<Uv8, 3> uv;
    std::int16_t texture = -1;  // into the level's texture list, or the model's textures

    std::uint8_t surface_type() const { return static_cast<std::uint8_t>(flags & polygon_flags::kSurfaceMask); }
    // 1..64: the effect script (its name is effect_names[effect - 1]) that animates this polygon; 0: none.
    int effect() const { return static_cast<std::int16_t>(flags) >> polygon_flags::kEffectShift; }

    // The normal as the collision uses it: 4096 = 1.0.
    Vec3s collision_normal() const {
        return {static_cast<std::int16_t>(normal.x >> 3), static_cast<std::int16_t>(normal.y >> 3),
                static_cast<std::int16_t>(normal.z >> 3)};
    }
    // A degenerate normal, the flag, or a surface that has none: no collision.
    bool collides() const;
    // [800595F4] The plane word after loading: bit 0 = the plane counts as floor or ceiling, bit 1 = as wall.
    std::uint16_t loaded_plane_word() const;

    bool operator==(const StaticPolygon&) const = default;
};

// Reads one record. The caller checks view.overrun().
StaticPolygon read_static_polygon(const DataView& view, std::int64_t at, PolygonType type, bool visible);

// The bounds of all polygons, in the coordinates of the file.
struct Bounds {
    Vec3i min;
    Vec3i max;
};
Bounds bounds_of(const std::vector<StaticPolygon>& polygons);

}  // namespace blasto::fmt
