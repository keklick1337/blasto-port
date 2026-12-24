// Letters as outlines: made from a small picture of the console's font by following its edge and fitting straight lines
// and curves to it, or given as points. They are filled at the size they are shown at, so they stay sharp on any
// screen.
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace blasto::view {

struct ShapePoint {
    float x = 0.f, y = 0.f;
};

// Closed lines; a place inside an odd number of them is inside the letter. y points down.
struct LetterShape {
    std::vector<std::vector<ShapePoint>> contours;
    bool empty() const { return contours.empty(); }
};

// Follows the edge of the pixels for which `inside` holds. One pixel is one unit. The method is the one of Peter
// Selinger's "Potrace: a polygon-based tracing algorithm" (2003).
LetterShape trace_shape(int width, int height, const std::function<bool(int x, int y)>& inside);

// A corner of a hand-made letter; a round one is replaced by a curve between the middles of its two sides.
struct ShapeCorner {
    float x = 0.f, y = 0.f;
    bool round = false;
};
void add_contour(LetterShape& shape, std::span<const ShapeCorner> corners);

// How much of each pixel is covered, 0..255, row by row. The shape's (left, top) is the corner of the first pixel.
// `grow` makes the shape bolder by that many units on every side.
std::vector<std::uint8_t> fill_shape(const LetterShape& shape, float left, float top, float scale_x, float scale_y,
                                     int width, int height, float grow = 0.f);

}  // namespace blasto::view
