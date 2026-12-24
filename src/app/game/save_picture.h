// The small picture beside a saved game.
#pragma once

#include "render/frame/renderer.h"

#include <cstdint>
#include <vector>

namespace blasto::app {

inline constexpr int kSavePictureW = 192, kSavePictureH = 144;

// The middle of a finished frame, 4:3, as a PNG. Empty when there is nothing to show.
std::vector<std::uint8_t> save_picture(const sh::frame::Image& frame);

}  // namespace blasto::app
