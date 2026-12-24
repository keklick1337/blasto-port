#pragma once

#include "formats/blasto/data_view.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace blasto::open {

// The size texture coordinates count in. A coordinate has 8 bits, so a bigger picture (they may have any size) counts
// as one of at most 256 x 256.
struct PictureSize {
    std::uint16_t width = 0;
    std::uint16_t height = 0;
};

// Halves until both fit.
PictureSize texel_size(std::uint32_t width, std::uint32_t height);
// From the header of a PNG; nothing for other files.
std::optional<PictureSize> png_size(fmt::Bytes png);

// A picture as a file refers to it.
struct Picture {
    std::string uri;
    PictureSize size;
};

// Asked by name for pictures that a level uses without having them, or for the size of new ones.
using FindPicture = std::function<std::optional<Picture>(std::string_view name)>;

}  // namespace blasto::open
