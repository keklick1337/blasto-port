#pragma once

#include "formats/blasto/data_view.h"
#include "formats/blasto/vec.h"
#include "formats/common/status.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// NMC: what stands where in a level: start points, waypoints, placed things with their parameters, fog and lights
// (docs/FORMATS.md, "NMC").
namespace blasto::fmt {

inline constexpr std::size_t kPlacementParameters = 36;

// Numbers of the placement parameters with a meaning of their own; the rest are the script's.
namespace placement_parameter {
inline constexpr std::size_t kX = 0;
inline constexpr std::size_t kY = 1;
inline constexpr std::size_t kZ = 2;
inline constexpr std::size_t kYaw = 3;
inline constexpr std::size_t kVisibilityGroup = 11;
inline constexpr std::size_t kLoadPriority = 22;
// Flags: a set bit without a value.
inline constexpr std::size_t kFirstFlag = 23;
inline constexpr std::size_t kLastFlag = 30;
inline constexpr std::size_t kActivationRadius = 31;
}  // namespace placement_parameter

struct Placement {
    std::string object;  // a LevelObject of the level, or an entry of the character table (CHARDEF.GP)
    std::string script;
    std::uint64_t present = 0;                                    // bit n: parameter n is given
    std::array<std::int32_t, kPlacementParameters> parameters{};  // 0 when absent; always 0 for the flags

    bool has(std::size_t parameter) const { return (present >> parameter & 1) != 0; }
    Vec3i position() const { return {parameters[0], parameters[1], parameters[2]}; }

    bool operator==(const Placement&) const = default;
};

// A numbered place for scripts (paths of enemies). All zero: not used.
struct Waypoint {
    Vec3i position;
    std::int32_t yaw = 0;

    bool operator==(const Waypoint&) const = default;
};

struct StartPoint {
    Vec3i position;
    std::int32_t yaw = 0;

    bool operator==(const StartPoint&) const = default;
};

// Three directional lights for the models with bones. The game skips this record and takes the lights
// from its own state; the third one is replaced by each actor's own.
struct LevelLights {
    std::array<Vec3s, 3> directions;
    std::array<std::array<std::uint16_t, 3>, 3> colours{};  // r, g, b of each

    bool operator==(const LevelLights&) const = default;
};

// How a translucent polygon mixes with the picture behind it (the PlayStation's ABR field).
enum class BlendMode : std::uint8_t {
    Average = 0,     // (back + colour) / 2
    Add = 1,         // back + colour
    Subtract = 2,    // back - colour
    AddQuarter = 3,  // back + colour / 4
};

// [800A2C3C] An endless textured plane around the camera, far behind everything else: the lava, the clouds or the
// lights far below the level. Texture: "LAVA".
struct HorizonPlane {
    bool enabled = false;
    std::int32_t y = 0;
    Rgb8 colour;  // fades to black with the distance
    bool translucent = false;
    BlendMode blend = BlendMode::Add;
    std::int32_t scroll_shift = 0;  // the texture moves by (frame * 16 >> scroll_shift) % 32 texels along both axes

    bool operator==(const HorizonPlane&) const = default;
};

// [800A2F14] The colour laid over the screen while the camera is below the water surface.
struct UnderwaterTint {
    Rgb8 colour;
    BlendMode blend = BlendMode::Average;

    bool operator==(const UnderwaterTint&) const = default;
};

struct LevelPlacement {
    std::int32_t version = 0;        // 0x12 on the disc
    std::string background;          // LEVEL1/TIM/BGROUNDS/<name>.TIM; "BLACK" and "NULL": none
    Vec3i background_colour;         // also the colour of the fog
    std::int32_t draw_distance = 0;  // fog starts here; 0 in the file means 3500
    LevelLights lights;
    HorizonPlane horizon;
    UnderwaterTint underwater;
    std::array<std::int32_t, 2> unused_environment{};  // tags 20 and 21: stored by the game, read by nothing
    // Visibility groups that are shown from the start (0: unused slot).
    std::array<std::int16_t, 64> visible_groups{};
    std::vector<Waypoint> waypoints;  // 256
    std::array<std::int16_t, 52> values{};  // of the scripts: when a jet of flames burns, a bit for each half second
    std::array<StartPoint, 3> starts;
    std::vector<Placement> placements;  // in file order; the game keeps them in a list from the last to the first

    bool operator==(const LevelPlacement&) const = default;
};

sh::Result<LevelPlacement> parse_nmc(Bytes file);
// The file again, with a record for everything.
std::vector<std::uint8_t> write_nmc(const LevelPlacement& level);

}  // namespace blasto::fmt
