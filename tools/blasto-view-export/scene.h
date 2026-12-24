#pragma once

#include "formats/blasto/blf.h"
#include "formats/blasto/bof.h"
#include "formats/blasto/nmc.h"
#include "formats/blasto/texture.h"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Triangles of a model or a level in one space, for the software renderer.
// Coordinates are the game's: x right, y down, z forward.
namespace blasto::view_export {

using Vec3 = std::array<float, 3>;

struct Vertex {
    Vec3 position{};
    std::array<float, 3> colour{};  // 1.0 = unchanged
    std::array<float, 2> uv{};      // in texels
};

struct Triangle {
    std::array<Vertex, 3> v;
    int texture = -1;
    bool translucent = false;
};

struct Picture {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

struct Scene {
    std::vector<Triangle> triangles;
    std::vector<Picture> pictures;
    Vec3 background{0.0f, 0.0f, 0.0f};
};

// The name is made safe for a file: "PIX/TELE" becomes "PIX_TELE".
Picture picture_of(const fmt::Texture& texture);

Scene model_scene(const fmt::StaticModel& model);

// `lit`: shade with a light from the front, since the colours of these models expect the game's lights.
Scene skin_scene(const fmt::SkinModel& model, int frame, bool lit, const std::optional<Picture>& environment);

// Finds a picture by name in other files, for the names a level has no picture for.
using TextureLookup = std::function<std::optional<Picture>(const std::string&)>;

// `markers`: also the invisible polygons, in flat translucent colours by their surface.
Scene level_scene(const fmt::Level& level, const TextureLookup& lookup, bool objects, bool markers);

struct Camera {
    Vec3 eye{};
    Vec3 target{};
    float fov_degrees = 60.0f;  // vertical
};

// Looks at the whole scene from a direction (degrees; pitch down).
Camera frame_scene(const Scene& scene, float yaw, float pitch, float fov_degrees);

struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba;
};

struct Fog {
    bool on = false;
    float start = 0;
    float length = 1024;
};

Image render(const Scene& scene, const Camera& camera, int width, int height, const Fog& fog, bool cull);

}  // namespace blasto::view_export
