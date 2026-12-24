#include "formats/open/picture.h"

#include <algorithm>
#include <array>
#include <limits>

namespace blasto::open {

PictureSize texel_size(std::uint32_t width, std::uint32_t height) {
    while (width > 256 || height > 256) {
        width = std::max(1u, width / 2);
        height = std::max(1u, height / 2);
    }
    return {static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height)};
}

std::optional<PictureSize> png_size(fmt::Bytes png) {
    constexpr std::array<std::uint8_t, 8> kSignature = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (png.size() < 24 || !std::equal(kSignature.begin(), kSignature.end(), png.begin())) return std::nullopt;
    const auto number = [&](std::size_t at) {
        return std::uint32_t{png[at]} << 24 | std::uint32_t{png[at + 1]} << 16 | std::uint32_t{png[at + 2]} << 8 |
               png[at + 3];
    };
    const std::uint32_t width = number(16), height = number(20);
    if (width == 0 || height == 0 || width > 1u << 16 || height > 1u << 16) return std::nullopt;
    return texel_size(width, height);
}

}  // namespace blasto::open
