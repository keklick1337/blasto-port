// Where the picture sits in the window. Pure arithmetic, so the pointer and the tests use the same numbers.
#pragma once

#include <algorithm>
#include <cmath>
#include <string_view>

namespace sh::frame {

struct PictureRect {
    int x = 0, y = 0, w = 0, h = 0;
    float aspect() const { return h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 1.f; }
    bool operator==(const PictureRect&) const = default;
};

// The largest rectangle of `aspect` (width / height) in the window, centred, between black bars. 0: all of it.
inline PictureRect fit_picture(int window_w, int window_h, float aspect) {
    if (window_w <= 0 || window_h <= 0) return {};
    if (aspect <= 0.f) return {0, 0, window_w, window_h};
    int w = window_w, h = static_cast<int>(std::lround(static_cast<float>(window_w) / aspect));
    if (h > window_h) {
        h = window_h;
        w = std::min(window_w, static_cast<int>(std::lround(static_cast<float>(window_h) * aspect)));
    }
    return {(window_w - w) / 2, (window_h - h) / 2, w, h};
}

// "4:3", "16:9", "1.6"; "auto" and anything unreadable are 0, the window's own.
float parse_aspect(std::string_view text);

}  // namespace sh::frame
