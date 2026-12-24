#include "app/game/save_picture.h"

#include "formats/png/sh_png.h"

#include <algorithm>
#include <array>

namespace blasto::app {

std::vector<std::uint8_t> save_picture(const sh::frame::Image& frame) {
    const int w = std::min(frame.width, frame.height * 4 / 3), h = std::min(frame.height, frame.width * 3 / 4);
    if (w < kSavePictureW || h < kSavePictureH) return {};
    const int left = (frame.width - w) / 2, top = (frame.height - h) / 2;
    sh::png::Image out;
    out.width = kSavePictureW;
    out.height = kSavePictureH;
    out.color_type = sh::png::ColorType::Rgb;
    out.pixels.reserve(static_cast<std::size_t>(kSavePictureW * kSavePictureH * 3));
    for (int y = 0; y < kSavePictureH; ++y) {
        const int y0 = top + y * h / kSavePictureH, y1 = top + (y + 1) * h / kSavePictureH;
        for (int x = 0; x < kSavePictureW; ++x) {
            const int x0 = left + x * w / kSavePictureW, x1 = left + (x + 1) * w / kSavePictureW;
            std::array<unsigned, 3> sum{};
            for (int sy = y0; sy < y1; ++sy) {
                const std::uint8_t* from = &frame.rgba[static_cast<std::size_t>((sy * frame.width + x0) * 4)];
                for (int sx = x0; sx < x1; ++sx, from += 4)
                    for (std::size_t c = 0; c < 3; ++c) sum[c] += from[c];
            }
            const auto count = static_cast<unsigned>((y1 - y0) * (x1 - x0));
            for (const unsigned c : sum) out.pixels.push_back(static_cast<std::uint8_t>(c / count));
        }
    }
    auto bytes = sh::png::encode(out, 6);
    return bytes ? std::move(bytes.value()) : std::vector<std::uint8_t>{};
}

}  // namespace blasto::app
