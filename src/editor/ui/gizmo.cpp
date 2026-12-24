#include "editor/ui/gizmo.h"

#include "editor/style/style.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>
#include <vector>

namespace blasto::editor {
namespace {

constexpr float kLength = 112.f, kRing = 100.f;                                            // design pixels
constexpr std::array<Vec3d, 3> kAxes = {Vec3d{1, 0, 0}, Vec3d{0, -1, 0}, Vec3d{0, 0, 1}};  // y: the arrow points up

int axis_of(Gizmo::Part part) { return part == 1 ? 0 : part == 2 ? 1 : part == 4 ? 2 : -1; }

float to_segment(Pixel p, Pixel a, Pixel b) {
    const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
    const float t = l > 0.f ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l, 0.f, 1.f) : 0.f;
    return std::hypot(p.x - a.x - dx * t, p.y - a.y - dy * t);
}

ImVec2 vec(Pixel p) { return {p.x, p.y}; }

ImU32 faded(ImU32 colour, float alpha) {
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(colour);
    c.w *= alpha;
    return ImGui::ColorConvertFloat4ToU32(c);
}

// Two directions across an axis.
std::pair<Vec3d, Vec3d> across(int axis) {
    return {kAxes[static_cast<std::size_t>((axis + 1) % 3)], kAxes[static_cast<std::size_t>((axis + 2) % 3)]};
}

// A ring is drawn against the way turn_about() counts, but for the upright axis.
double drawn_way(int axis) { return axis == 1 ? 1.0 : -1.0; }

}  // namespace

double Gizmo::reach(const Camera& camera, const ViewRect& view, const Vec3d& at) const {
    return camera.pixel_size(at, view) * style::px(1.f);
}

Gizmo::Part Gizmo::hit(const Camera& camera, const ViewRect& view, Pixel p) const {
    const auto middle = camera.to_pixel(at_, view);
    if (!middle) return 0;
    const double unit_size = reach(camera, view, at_);
    const float near = style::px(8.f);
    if (kind_ == Kind::Turn) {
        Part best = 0;
        float nearest = near;
        for (int axis = 0; axis < 3; ++axis) {
            if ((parts_ >> axis & 1) == 0) continue;
            const auto [u, v] = across(axis);
            std::optional<Pixel> last;
            for (int i = 0; i <= 48; ++i) {
                const double a = i * 2.0 * std::numbers::pi / 48.0;
                const auto at = camera.to_pixel(at_ + (u * std::cos(a) + v * std::sin(a)) * (kRing * unit_size), view);
                if (at && last)
                    if (const float d = to_segment(p, *last, *at); d < nearest) nearest = d, best = 1u << axis;
                last = at;
            }
        }
        return best;
    }
    if ((parts_ & 7) == 7 && std::hypot(p.x - middle->x, p.y - middle->y) < near) return 7;
    Part best = 0;
    float nearest = near;
    for (int axis = 0; axis < 3; ++axis) {
        if ((parts_ >> axis & 1) == 0) continue;
        const auto tip = camera.to_pixel(at_ + kAxes[static_cast<std::size_t>(axis)] * (kLength * unit_size), view);
        if (!tip || std::hypot(tip->x - middle->x, tip->y - middle->y) < style::px(12.f)) continue;
        if (const float d = to_segment(p, *middle, *tip); d < nearest) nearest = d, best = 1u << axis;
    }
    if (best != 0 || kind_ != Kind::Move) return best;
    for (int axis = 0; axis < 3; ++axis) {
        const unsigned part = 7u & ~(1u << axis);
        if ((parts_ & part) != part) continue;
        const auto [u, v] = across(axis);
        const auto corner = camera.to_pixel(at_ + (u + v) * (kLength * 0.3 * unit_size), view);
        if (corner && std::hypot(p.x - corner->x, p.y - corner->y) < style::px(10.f)) return part;
    }
    return 0;
}

void Gizmo::draw(ImDrawList* list, const Camera& camera, const ViewRect& view, Part lit, const Change* change) const {
    const auto middle = camera.to_pixel(at_, view);
    if (!middle) return;
    const double unit_size = reach(camera, view, at_);
    const ImU32 bright = IM_COL32(255, 224, 92, 255);
    const auto ink = [&](unsigned part, int axis) {
        const ImU32 colour = axis < 0 ? IM_COL32(230, 232, 238, 255) : style::kAxis[axis];
        return part == lit ? bright : held_ != 0 && part != held_ ? faded(colour, 0.35f) : colour;
    };
    const float thick = style::px(2.6f);
    if (kind_ == Kind::Turn) {
        const Vec3d to_eye = unit(camera.pos - at_);
        for (int axis = 0; axis < 3; ++axis) {
            if ((parts_ >> axis & 1) == 0) continue;
            const auto [u, v] = across(axis);
            const ImU32 colour = ink(1u << axis, axis);
            for (int i = 0; i < 64; ++i) {
                const double a = i * 2.0 * std::numbers::pi / 64.0, b = (i + 1) * 2.0 * std::numbers::pi / 64.0;
                const Vec3d from = u * std::cos(a) + v * std::sin(a), to = u * std::cos(b) + v * std::sin(b);
                const auto p = camera.to_pixel(at_ + from * (kRing * unit_size), view),
                           q = camera.to_pixel(at_ + to * (kRing * unit_size), view);
                const bool behind = !camera.is_plan() && dot(from + to, to_eye) < -0.15;
                if (p && q) list->AddLine(vec(*p), vec(*q), behind ? faded(colour, 0.25f) : colour, thick);
            }
            if (change != nullptr && held_ == 1u << axis) {
                std::vector<ImVec2> fan{vec(*middle)};
                const int steps = std::clamp(static_cast<int>(std::abs(change->degrees) / 5.0), 1, 72);
                for (int i = 0; i <= steps; ++i) {
                    const double a =
                        start_angle_ + change->degrees * drawn_way(axis) * std::numbers::pi / 180.0 * i / steps;
                    if (const auto p =
                            camera.to_pixel(at_ + (u * std::cos(a) + v * std::sin(a)) * (kRing * unit_size), view))
                        fan.push_back(vec(*p));
                }
                for (std::size_t i = 1; i + 1 < fan.size(); ++i)
                    list->AddTriangleFilled(fan[0], fan[i], fan[i + 1], faded(bright, 0.22f));
            }
        }
        return;
    }
    if (kind_ == Kind::Move) {
        for (int axis = 0; axis < 3; ++axis) {
            const unsigned part = 7u & ~(1u << axis);
            if ((parts_ & part) != part) continue;
            const auto [u, v] = across(axis);
            const double a = kLength * 0.2 * unit_size, b = kLength * 0.4 * unit_size;
            const std::array corners{
                camera.to_pixel(at_ + u * a + v * a, view), camera.to_pixel(at_ + u * b + v * a, view),
                camera.to_pixel(at_ + u * b + v * b, view), camera.to_pixel(at_ + u * a + v * b, view)};
            if (!corners[0] || !corners[1] || !corners[2] || !corners[3]) continue;
            const ImU32 colour = ink(part, axis);
            list->AddQuadFilled(vec(*corners[0]), vec(*corners[1]), vec(*corners[2]), vec(*corners[3]),
                                faded(colour, part == lit ? 0.75f : 0.4f));
        }
    }
    for (int axis = 0; axis < 3; ++axis) {
        if ((parts_ >> axis & 1) == 0) continue;
        const Vec3d way = kAxes[static_cast<std::size_t>(axis)];
        const double longer = change != nullptr && kind_ == Kind::Size ? (axis == 0   ? change->size.x
                                                                          : axis == 1 ? change->size.y
                                                                                      : change->size.z)
                                                                       : 1.0;
        const auto tip = camera.to_pixel(at_ + way * (kLength * unit_size * std::max(longer, 0.05)), view);
        if (!tip) continue;
        const float dx = tip->x - middle->x, dy = tip->y - middle->y, l = std::hypot(dx, dy);
        if (l < style::px(6.f)) continue;
        const ImU32 colour = ink(1u << axis, axis);
        list->AddLine(vec(*middle), vec(*tip), colour, thick);
        const ImVec2 n{dx / l, dy / l};
        const float s = style::px(6.f);
        if (kind_ == Kind::Move)
            list->AddTriangleFilled({tip->x + n.x * s * 2.2f, tip->y + n.y * s * 2.2f},
                                    {tip->x - n.y * s, tip->y + n.x * s}, {tip->x + n.y * s, tip->y - n.x * s}, colour);
        else
            list->AddRectFilled({tip->x - s * 0.8f, tip->y - s * 0.8f}, {tip->x + s * 0.8f, tip->y + s * 0.8f}, colour,
                                1.f);
        const char letter[2] = {static_cast<char>('X' + axis), 0};
        list->AddText({tip->x + n.x * s * 3.f - s * 0.5f, tip->y + n.y * s * 3.f - s}, colour, letter);
    }
    if ((parts_ & 7) == 7) {
        list->AddCircleFilled(vec(*middle), style::px(5.5f), ink(7, -1));
        list->AddCircle(vec(*middle), style::px(5.5f), IM_COL32(20, 21, 24, 200), 0, 1.f);
    }
}

std::optional<Vec3d> Gizmo::on_part(Part part, const Ray& ray, const Vec3d& at, const Vec3d& forward) const {
    const int axis = axis_of(part);
    if (axis >= 0 && kind_ != Kind::Turn) {
        // The place of the axis nearest to the ray.
        const Vec3d a = kAxes[static_cast<std::size_t>(axis)], w = at - ray.origin;
        const double b = dot(a, ray.direction), d = dot(a, w), e = dot(ray.direction, w), det = 1.0 - b * b;
        if (det < 1e-4) return std::nullopt;
        return at + a * ((b * e - d) / det);
    }
    Vec3d normal = forward;
    if (axis >= 0)
        normal = kAxes[static_cast<std::size_t>(axis)];
    else if (part != 7)
        normal = kAxes[static_cast<std::size_t>(axis_of(7u & ~part))];
    const double along = dot(ray.direction, normal);
    if (std::abs(along) < 0.02) return std::nullopt;
    const double t = dot(at - ray.origin, normal) / along;
    if (t <= 0.0 || t > 4e5) return std::nullopt;
    return ray.at(t);
}

void Gizmo::begin(Part part, const Camera& camera, const ViewRect& view, Pixel pointer) {
    held_ = part;
    start_at_ = at_;
    start_pixel_ = pointer;
    start_reach_ = reach(camera, view, at_) * kLength;
    grabbed_ = on_part(part, camera.ray(pointer, view), at_, camera.forward()).value_or(at_);
    if (kind_ == Kind::Turn) {
        const auto [u, v] = across(axis_of(part));
        start_angle_ = std::atan2(dot(grabbed_ - at_, v), dot(grabbed_ - at_, u));
    }
}

Gizmo::Change Gizmo::drag(const Camera& camera, const ViewRect& view, Pixel pointer) const {
    Change c;
    if (kind_ == Kind::Size && held_ == 7) {
        const double f =
            std::max(0.02, 1.0 + (pointer.x - start_pixel_.x - (pointer.y - start_pixel_.y)) / style::px(160.f));
        c.size = {f, f, f};
        return c;
    }
    const auto now = on_part(held_, camera.ray(pointer, view), start_at_, camera.forward());
    if (!now) return c;
    if (kind_ == Kind::Move) {
        c.move = *now - grabbed_;
    } else if (kind_ == Kind::Turn) {
        c.axis = axis_of(held_);
        const auto [u, v] = across(c.axis);
        const double angle = std::atan2(dot(*now - start_at_, v), dot(*now - start_at_, u));
        c.degrees =
            std::remainder(angle - start_angle_, 2.0 * std::numbers::pi) * 180.0 / std::numbers::pi * drawn_way(c.axis);
    } else {
        const int axis = axis_of(held_);
        const Vec3d a = kAxes[static_cast<std::size_t>(axis)];
        const double f = std::max(0.02, 1.0 + dot(*now - grabbed_, a) / start_reach_);
        (axis == 0 ? c.size.x : axis == 1 ? c.size.y : c.size.z) = f;
    }
    return c;
}

}  // namespace blasto::editor
