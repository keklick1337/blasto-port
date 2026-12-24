#pragma once

#include <cstdint>

namespace blasto::fmt {

// A position or offset of the simulation, in world units (docs/FORMATS.md, "Coordinates").
struct Vec3i {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t z = 0;

    bool operator==(const Vec3i&) const = default;
};

// A vertex or a normal as the files store it. Normals: 4096 = 1.0.
struct Vec3s {
    std::int16_t x = 0;
    std::int16_t y = 0;
    std::int16_t z = 0;

    bool operator==(const Vec3s&) const = default;
};

// Three PlayStation angles, 4096 = 360 degrees.
using Angles = Vec3s;

struct Rgb8 {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    bool operator==(const Rgb8&) const = default;
};

// Texel position inside a texture.
struct Uv8 {
    std::uint8_t u = 0;
    std::uint8_t v = 0;

    bool operator==(const Uv8&) const = default;
};

}  // namespace blasto::fmt
