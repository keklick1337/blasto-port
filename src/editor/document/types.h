// What the editor works on. A level's file keeps its triangles by cell, with copies of a triangle in every other cell
// it reaches; here each is there once, in the coordinates of the level, and has a number that never changes.
#pragma once

#include "formats/blasto/blf.h"
#include "formats/blasto/nmc.h"

#include <array>
#include <compare>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace blasto::editor {

using fmt::Rgb8;
using fmt::Vec3i;
using fmt::Vec3s;

// The place of a thing in its table. A removed thing leaves its place empty, so a number means the same thing for as
// long as the document is open, through undo and redo.
using Id = std::int32_t;
inline constexpr Id kNone = -1;

enum class Kind : std::uint8_t { Placement, Object, Start, Waypoint, Mark, Link, Polygon, Texture };
inline constexpr std::size_t kKinds = 8;

struct Ref {
    Kind kind = Kind::Placement;
    Id id = kNone;

    explicit operator bool() const { return id != kNone; }
    auto operator<=>(const Ref&) const = default;
};

struct Texel {
    std::int32_t u = 0;
    std::int32_t v = 0;

    bool operator==(const Texel&) const = default;
};

// A triangle of the level or of one of its moving objects.
struct Polygon {
    std::array<Vec3i, 3> at;  // coordinates of the level, or relative to the object
    Id object = kNone;        // the object it belongs to
    fmt::PolygonType type = fmt::PolygonType::Gouraud;
    bool visible = true;  // false: a wall or trigger nobody sees, without colours and texture
    bool translucent = false;
    std::uint16_t flags = 0;  // fmt::polygon_flags
    std::uint8_t instance = 0;
    std::uint8_t part = 0;
    std::uint8_t depth_layer = 0;
    std::array<Rgb8, 3> colours{Rgb8{128, 128, 128}, Rgb8{128, 128, 128}, Rgb8{128, 128, 128}};
    // Texels of the picture, which repeats. They may lie outside of 0..255; the file's cannot, so they are moved by
    // whole pictures on the way there.
    std::array<Texel, 3> uv{};
    Id texture = kNone;  // of Document::textures()
    // Where it is in the file the document was made from: what nobody touches goes back as it was. -1: made here.
    std::int32_t source = -1;

    int effect() const { return static_cast<std::int16_t>(flags) >> fmt::polygon_flags::kEffectShift; }
    int surface() const { return flags & fmt::polygon_flags::kSurfaceMask; }
    void set_effect(int effect);  // 0..64
    void set_surface(int surface);
    bool textured() const { return visible && fmt::is_textured(type) && texture != kNone; }
    bool water() const { return type == fmt::PolygonType::Water; }

    bool operator==(const Polygon&) const = default;
};

// A moving object: door, lift, platform. Its triangles are among the polygons of the document.
struct Object {
    std::string name;
    std::string script;
    std::int32_t activation_distance = 0;
    std::int32_t first_mark = 0;
    std::int32_t mark_count = 0;
    Vec3i position;
    std::vector<std::string> effect_names;
    std::int32_t source = -1;  // number in the file

    bool operator==(const Object&) const = default;
};

struct Mark {
    Vec3i position;
    bool operator==(const Mark&) const = default;
};

struct Link {
    Vec3i position;
    std::int32_t id = 0;
    bool operator==(const Link&) const = default;
};

struct Waypoint {
    Vec3i position;
    std::int32_t yaw = 0;
    bool used() const { return position != Vec3i{} || yaw != 0; }
    bool operator==(const Waypoint&) const = default;
};

struct Start {
    Vec3i position;
    std::int32_t yaw = 0;
    bool operator==(const Start&) const = default;
};

struct Placement {
    std::string object;
    std::string script;
    std::uint64_t present = 0;
    std::array<std::int32_t, fmt::kPlacementParameters> parameters{};

    bool has(std::size_t n) const { return (present >> n & 1) != 0; }
    std::int32_t get(std::size_t n) const { return parameters[n]; }
    void set(std::size_t n, std::int32_t value) {
        present |= std::uint64_t{1} << n;
        parameters[n] = value;
    }
    void clear(std::size_t n) {
        present &= ~(std::uint64_t{1} << n);
        parameters[n] = 0;
    }
    Vec3i position() const { return {parameters[0], parameters[1], parameters[2]}; }
    void move_to(const Vec3i& at) { set(0, at.x), set(1, at.y), set(2, at.z); }
    std::int32_t yaw() const { return parameters[3]; }

    bool operator==(const Placement&) const = default;
};

struct TextureEntry {
    std::string name;                             // in the level's list; the game finds the picture by it
    std::shared_ptr<const fmt::Texture> picture;  // null: the level's own file has none

    std::uint16_t width() const { return picture ? picture->width : 0; }
    std::uint16_t height() const { return picture ? picture->height : 0; }
    bool operator==(const TextureEntry&) const = default;
};

// Everything of a level there is only once.
struct Environment {
    std::string background;
    Vec3i background_colour;
    std::int32_t draw_distance = 0;
    fmt::LevelLights lights;
    fmt::HorizonPlane horizon;
    fmt::UnderwaterTint underwater;
    std::array<std::int32_t, 2> unused_environment{};
    std::array<std::int16_t, 64> visible_groups{};
    std::array<std::int16_t, 52> values{};
    std::int32_t version = 0x12;
    std::vector<std::string> effect_names;  // 64
    // Of the list of levels (convert/levels.json).
    std::vector<std::string> title;  // lines shown when it begins
    std::string sounds;              // the level whose sounds and music it has; "": its own

    bool operator==(const Environment&) const = default;
};

inline Vec3i operator+(const Vec3i& a, const Vec3i& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3i operator-(const Vec3i& a, const Vec3i& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
struct VecLess {
    bool operator()(const Vec3i& a, const Vec3i& b) const {
        return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z;
    }
};

}  // namespace blasto::editor
