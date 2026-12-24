#include "view/hud/letter_shapes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace blasto::view {

namespace {

struct Node {
    int x = 0, y = 0;
};
constexpr long cross(Node a, Node b) { return static_cast<long>(a.x) * b.y - static_cast<long>(a.y) * b.x; }

using Loop = std::vector<Node>;  // corners of pixels, one step apart

std::vector<Loop> edge_loops(int width, int height, const std::function<bool(int, int)>& inside) {
    const auto at = [&](int x, int y) { return x >= 0 && y >= 0 && x < width && y < height && inside(x, y); };
    // Edges that leave a corner to the right, down, left, up, with the inside on their right hand.
    constexpr std::array<Node, 4> kStep = {{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};
    const auto edge = [&](int x, int y, int way) {
        switch (way) {
            case 0:
                return at(x, y) && !at(x, y - 1);
            case 1:
                return at(x - 1, y) && !at(x, y);
            case 2:
                return at(x - 1, y - 1) && !at(x - 1, y);
            default:
                return at(x, y - 1) && !at(x - 1, y - 1);
        }
    };
    std::vector<std::array<bool, 4>> used(static_cast<std::size_t>((width + 1) * (height + 1)));
    const auto mark = [&](int x, int y) -> std::array<bool, 4>& {
        return used[static_cast<std::size_t>(y * (width + 1) + x)];
    };
    std::vector<Loop> loops;
    for (int y = 0; y <= height; ++y) {
        for (int x = 0; x <= width; ++x) {
            if (!edge(x, y, 0) || mark(x, y)[0]) continue;
            Loop loop;
            Node p{x, y};
            int way = 0;
            do {
                mark(p.x, p.y)[static_cast<std::size_t>(way)] = true;
                loop.push_back(p);
                p = {p.x + kStep[static_cast<std::size_t>(way)].x, p.y + kStep[static_cast<std::size_t>(way)].y};
                // Two pixels that touch at a corner only stay apart.
                for (const int turn : {1, 0, 3}) {
                    if (edge(p.x, p.y, (way + turn) % 4)) {
                        way = (way + turn) % 4;
                        break;
                    }
                }
            } while (p.x != x || p.y != y || way != 0);
            loops.push_back(std::move(loop));
        }
    }
    return loops;
}

class Tracer {
public:
    explicit Tracer(const Loop& loop) : loop_(loop), n_(static_cast<int>(loop.size())) {}

    std::vector<ShapePoint> polygon() {
        if (n_ < 4) return {};
        find_reach();
        sum_up();
        const std::vector<int> corners = best_polygon();
        return adjust(corners);
    }

private:
    Node node(int i) const { return loop_[static_cast<std::size_t>(((i % n_) + n_) % n_)]; }

    // reach_[i]: how far a straight line can follow the loop from i, half a pixel off at most.
    void find_reach() {
        reach_.resize(static_cast<std::size_t>(n_));
        for (int i = 0; i < n_; ++i) {
            std::array<Node, 2> limit{};
            std::array<bool, 4> ways{};
            const Node from = node(i);
            int k = i + 1;
            for (; k < i + n_; ++k) {
                const Node a = node(k - 1), b = node(k);
                ways[static_cast<std::size_t>(b.x > a.x ? 0 : b.y > a.y ? 1 : b.x < a.x ? 2 : 3)] = true;
                if (ways[0] && ways[1] && ways[2] && ways[3]) break;
                const Node cur{b.x - from.x, b.y - from.y};
                if (cross(limit[0], cur) < 0 || cross(limit[1], cur) > 0) break;
                if (std::abs(cur.x) <= 1 && std::abs(cur.y) <= 1) continue;
                Node off{cur.x + (cur.y >= 0 && (cur.y > 0 || cur.x < 0) ? 1 : -1),
                         cur.y + (cur.x <= 0 && (cur.x < 0 || cur.y < 0) ? 1 : -1)};
                if (cross(limit[0], off) >= 0) limit[0] = off;
                off = {cur.x + (cur.y <= 0 && (cur.y < 0 || cur.x < 0) ? 1 : -1),
                       cur.y + (cur.x >= 0 && (cur.x > 0 || cur.y < 0) ? 1 : -1)};
                if (cross(limit[1], off) <= 0) limit[1] = off;
            }
            reach_[static_cast<std::size_t>(i)] = k - 1;
        }
    }

    bool straight(int i, int j) const {
        if (j - i > n_ - 3) return false;
        const int from = ((i - 1) % n_ + n_) % n_;
        return from + (j - i + 2) <= reach_[static_cast<std::size_t>(from)] || j - i <= 1;
    }

    struct Sums {
        double x = 0, y = 0, xx = 0, xy = 0, yy = 0;
    };
    void sum_up() {
        sums_.assign(static_cast<std::size_t>(2 * n_ + 2), {});
        for (int i = 0; i <= 2 * n_; ++i) {
            const Sums& s = sums_[static_cast<std::size_t>(i)];
            const double x = node(i).x, y = node(i).y;
            sums_[static_cast<std::size_t>(i) + 1] = {s.x + x, s.y + y, s.xx + x * x, s.xy + x * y, s.yy + y * y};
        }
    }
    Sums between(int i, int j) const {  // i <= j < 2n, both included
        const Sums &a = sums_[static_cast<std::size_t>(i)], &b = sums_[static_cast<std::size_t>(j) + 1];
        return {b.x - a.x, b.y - a.y, b.xx - a.xx, b.xy - a.xy, b.yy - a.yy};
    }

    double penalty(int i, int j) const {
        const Sums s = between(i, j);
        const double k = j - i + 1;
        const Node p = node(i), q = node(j);
        const double px = (p.x + q.x) / 2.0, py = (p.y + q.y) / 2.0, ey = q.x - p.x, ex = -(q.y - p.y);
        const double a = (s.xx - 2 * s.x * px) / k + px * px, b = (s.xy - s.x * py - s.y * px) / k + px * py,
                     c = (s.yy - 2 * s.y * py) / k + py * py;
        return std::sqrt(std::max(0.0, ex * ex * a + 2 * ex * ey * b + ey * ey * c));
    }

    // The fewest lines, and of those the closest ones.
    std::vector<int> best_polygon() const {
        std::vector<int> best;
        double best_cost = std::numeric_limits<double>::max();
        const int starts = std::min(n_, reach_[0] + 1);
        std::vector<double> cost(static_cast<std::size_t>(n_) + 1);
        std::vector<int> count(cost.size()), before(cost.size());
        for (int start = 0; start < starts; ++start) {
            cost[0] = 0;
            count[0] = 0;
            for (int j = 1; j <= n_; ++j) {
                auto& c = cost[static_cast<std::size_t>(j)];
                auto& m = count[static_cast<std::size_t>(j)];
                m = std::numeric_limits<int>::max();
                for (int i = j - 1; i >= 0; --i) {
                    if (!straight(start + i, start + j)) break;
                    const int lines = count[static_cast<std::size_t>(i)] + 1;
                    if (lines > m) continue;
                    const int from = (start + i) % n_;
                    const double sum = cost[static_cast<std::size_t>(i)] + penalty(from, from + j - i);
                    if (lines < m || sum < c) {
                        m = lines;
                        c = sum;
                        before[static_cast<std::size_t>(j)] = i;
                    }
                }
            }
            const auto end = static_cast<std::size_t>(n_);
            const std::size_t lines = static_cast<std::size_t>(count[end]);
            if (!best.empty() && (lines > best.size() || (lines == best.size() && cost[end] >= best_cost))) continue;
            best_cost = cost[end];
            best.assign(lines, 0);
            int j = n_;
            for (std::size_t i = lines; i-- > 0;) {
                j = before[static_cast<std::size_t>(j)];
                best[i] = (start + j) % n_;
            }
        }
        std::sort(best.begin(), best.end());
        return best;
    }

    // Each corner moves to where the lines through the points of its two sides meet, but not far.
    std::vector<ShapePoint> adjust(const std::vector<int>& corners) const {
        const std::size_t m = corners.size();
        struct Line {
            double cx = 0, cy = 0, dx = 0, dy = 0;
        };
        std::vector<Line> lines(m);
        for (std::size_t i = 0; i < m; ++i) {
            const int from = corners[i];
            int to = corners[(i + 1) % m];
            if (to <= from) to += n_;
            const Sums s = between(from, to);
            const double k = to - from + 1;
            const double x = s.x / k, y = s.y / k;
            const double a = s.xx / k - x * x, b = s.xy / k - x * y, c = s.yy / k - y * y;
            const double l = (a + c + std::sqrt((a - c) * (a - c) + 4 * b * b)) / 2;
            double dx = b, dy = l - a;
            if (std::abs(a - l) < std::abs(c - l)) dx = l - c, dy = b;
            const double length = std::hypot(dx, dy);
            lines[i] = {x, y, length > 0 ? dx / length : 0, length > 0 ? dy / length : 0};
        }
        std::vector<ShapePoint> out(m);
        for (std::size_t i = 0; i < m; ++i) {
            const Node at = node(corners[i]);
            // The least sum of squared distances from both lines, inside the pixel around the corner.
            double qxx = 0, qxy = 0, qyy = 0, rx = 0, ry = 0;
            for (const Line* l : {&lines[(i + m - 1) % m], &lines[i]}) {
                const double nx = -l->dy, ny = l->dx, d = nx * (l->cx - at.x) + ny * (l->cy - at.y);
                qxx += nx * nx, qxy += nx * ny, qyy += ny * ny, rx += nx * d, ry += ny * d;
            }
            const double keep = 1e-3;  // for two lines of the same direction
            qxx += keep, qyy += keep;
            const double det = qxx * qyy - qxy * qxy;
            const double x = (rx * qyy - ry * qxy) / det, y = (ry * qxx - rx * qxy) / det;
            out[i] = {static_cast<float>(at.x + std::clamp(x, -0.5, 0.5)),
                      static_cast<float>(at.y + std::clamp(y, -0.5, 0.5))};
        }
        return out;
    }

    const Loop& loop_;
    int n_;
    std::vector<int> reach_;
    std::vector<Sums> sums_;
};

ShapePoint mix(float t, ShapePoint a, ShapePoint b) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }

void add_curve(std::vector<ShapePoint>& out, ShapePoint a, ShapePoint b, ShapePoint c, ShapePoint d) {
    constexpr int kSteps = 10;
    for (int i = 1; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / kSteps;
        const ShapePoint ab = mix(t, a, b), bc = mix(t, b, c), cd = mix(t, c, d);
        out.push_back(mix(t, mix(t, ab, bc), mix(t, bc, cd)));
    }
}

// `sharpness` of a corner between its neighbours' middles: 1 and more is left a corner.
template <class Sharpness>
std::vector<ShapePoint> smooth(const std::vector<ShapePoint>& corners, Sharpness sharpness) {
    std::vector<ShapePoint> out;
    const std::size_t m = corners.size();
    for (std::size_t j = 0; j < m; ++j) {
        const ShapePoint before = corners[(j + m - 1) % m], at = corners[j], after = corners[(j + 1) % m];
        const ShapePoint start = mix(0.5f, before, at), end = mix(0.5f, at, after);
        const float a = sharpness(j, before, at, after);
        if (a >= 1.f) {
            out.push_back(at);
            out.push_back(end);
        } else {
            const float t = 0.5f + 0.5f * std::clamp(a, 0.55f, 1.f);
            add_curve(out, start, mix(t, before, at), mix(t, after, at), end);
        }
    }
    return out;
}

}  // namespace

LetterShape trace_shape(int width, int height, const std::function<bool(int x, int y)>& inside) {
    LetterShape shape;
    for (const Loop& loop : edge_loops(width, height, inside)) {
        const std::vector<ShapePoint> polygon = Tracer(loop).polygon();
        if (polygon.size() < 3) continue;
        shape.contours.push_back(smooth(polygon, [](std::size_t, ShapePoint a, ShapePoint b, ShapePoint c) {
            const float width_of = std::abs(c.x - a.x) + std::abs(c.y - a.y);
            const float area = std::abs((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
            const float away = width_of > 0.f ? area / width_of : 4.f;  // of the corner from the line past it
            return away > 1.f ? (1.f - 1.f / away) / 0.75f : 0.f;
        }));
    }
    return shape;
}

void add_contour(LetterShape& shape, std::span<const ShapeCorner> corners) {
    std::vector<ShapePoint> points;
    for (const ShapeCorner& c : corners) points.push_back({c.x, c.y});
    shape.contours.push_back(smooth(
        points, [&](std::size_t i, ShapePoint, ShapePoint, ShapePoint) { return corners[i].round ? 0.75f : 1.f; }));
}

std::vector<std::uint8_t> fill_shape(const LetterShape& shape, float left, float top, float scale_x, float scale_y,
                                     int width, int height, float grow) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    struct Segment {
        float x0, y0, x1, y1;
    };
    std::vector<Segment> segments;
    for (const auto& contour : shape.contours) {
        for (std::size_t i = 0; i < contour.size(); ++i) {
            const ShapePoint a = contour[i], b = contour[(i + 1) % contour.size()];
            segments.push_back(
                {(a.x - left) * scale_x, (a.y - top) * scale_y, (b.x - left) * scale_x, (b.y - top) * scale_y});
        }
    }
    // Rows of a pixel, each with the exact share of its width.
    constexpr int kRows = 16;
    std::vector<float> share(static_cast<std::size_t>(width));
    std::vector<float> crossings;
    std::vector<std::array<float, 2>> spans;
    const float wider = grow * scale_x;
    for (int y = 0; y < height; ++y) {
        std::fill(share.begin(), share.end(), 0.f);
        for (int r = 0; r < kRows; ++r) {
            const float line = static_cast<float>(y) + (static_cast<float>(r) + 0.5f) / kRows;
            spans.clear();
            // A bolder shape: the union of the shape moved around a circle.
            const int turns = grow > 0.f ? 12 : 1;
            for (int t = 0; t < turns; ++t) {
                const float angle = static_cast<float>(t) * 6.2831853f / static_cast<float>(turns);
                const float dx = grow > 0.f ? wider * std::cos(angle) : 0.f;
                const float at = line - (grow > 0.f ? grow * scale_y * std::sin(angle) : 0.f);
                crossings.clear();
                for (const Segment& s : segments) {
                    if ((s.y0 <= at) == (s.y1 <= at)) continue;
                    crossings.push_back(s.x0 + (at - s.y0) / (s.y1 - s.y0) * (s.x1 - s.x0) + dx);
                }
                std::sort(crossings.begin(), crossings.end());
                for (std::size_t i = 0; i + 1 < crossings.size(); i += 2)
                    spans.push_back({crossings[i], crossings[i + 1]});
            }
            std::sort(spans.begin(), spans.end());
            float done = 0.f;
            for (const auto& [from, to] : spans) {
                const float a = std::max(from, done), b = std::min(to, static_cast<float>(width));
                if (b <= a) continue;
                done = b;
                for (int x = static_cast<int>(a); x < width && static_cast<float>(x) < b; ++x) {
                    share[static_cast<std::size_t>(x)] +=
                        std::min(b, static_cast<float>(x + 1)) - std::max(a, static_cast<float>(x));
                }
            }
        }
        for (int x = 0; x < width; ++x) {
            out[static_cast<std::size_t>(y * width + x)] = static_cast<std::uint8_t>(
                std::clamp(share[static_cast<std::size_t>(x)] / kRows * 255.f + 0.5f, 0.f, 255.f));
        }
    }
    return out;
}

}  // namespace blasto::view
