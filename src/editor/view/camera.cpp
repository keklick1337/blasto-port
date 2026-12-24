#include "editor/view/camera.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::editor {
namespace {

constexpr double kPi = std::numbers::pi;
constexpr double kNearest = 20.0;  // view::Scene's near plane
constexpr double kPlanDistance = 60000.0;
constexpr double kSteepest = kPi / 2 - 0.001;
constexpr double kFlight = 0.22;  // seconds to a focus

double tangent(double view_angle) { return std::tan(view_angle * kPi / 360.0); }

}  // namespace

Vec3d Camera::right() const { return {std::cos(yaw), 0.0, -std::sin(yaw)}; }
Vec3d Camera::down() const {
    return {std::sin(yaw) * std::sin(pitch), std::cos(pitch), std::cos(yaw) * std::sin(pitch)};
}
Vec3d Camera::forward() const {
    return {std::sin(yaw) * std::cos(pitch), -std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}

void Camera::fly(const Vec3d& way, double seconds, double factor) {
    if (way.x == 0.0 && way.y == 0.0 && way.z == 0.0) return;
    stay();
    const Vec3d by = is_plan() ? right() * way.y - down() * (way.x + way.z)
                               : forward() * way.x + right() * way.y + Vec3d{0.0, -way.z, 0.0};
    const double l = length(by);
    if (l < 1e-9) return;
    const double fast = is_plan() ? tangent(view_angle) * kPlanDistance * 1.2 : speed;
    pos = pos + by * (fast * factor * seconds / std::max(l, 1.0));
}

void Camera::turn(double to_right, double up) {
    if (is_plan()) return;
    stay();
    yaw = std::remainder(yaw + to_right, 2 * kPi);
    pitch = std::clamp(pitch + up, -kSteepest, kSteepest);
}

void Camera::orbit(double to_right, double up, const Vec3d& around) {
    if (is_plan()) return;
    stay();
    const Vec3d offset = around - pos;
    const double ahead = dot(offset, forward()), aside = dot(offset, right()), below = dot(offset, down());
    turn(to_right, up);
    pos = around - forward() * ahead - right() * aside - down() * below;
}

void Camera::pan(double x, double y, double depth, const ViewRect& view) {
    stay();
    const double size = std::max(depth, kNearest) / focal(view);
    pos = pos - right() * (x * size) - down() * (y * size);
}

void Camera::dolly(double steps, const Vec3d& direction, double depth) {
    stay();
    if (is_plan()) {
        const double before = tangent(view_angle);
        const double after = std::clamp(before * std::pow(0.85, steps), 20.0 / kPlanDistance, 4.0);
        view_angle = 2.0 * std::atan(after) * 180.0 / kPi;
        // What is under the pointer stays there.
        const double t = kPlanDistance / std::max(dot(direction, forward()), 0.05);
        const Vec3d aside = direction * t - forward() * kPlanDistance;
        pos = pos + aside * (1.0 - after / before);
        return;
    }
    // Nearer in shares of the distance, so that one never runs into what one looks at, and at least a little.
    const double step = std::clamp(depth * 0.18, 60.0, 6000.0);
    pos = pos + direction * (step * steps);
}

void Camera::look_along(Look look, const Bounds& what) {
    if (look == look_) return;
    stay();
    if (look_ == Look::Free) before_plan_ = {pos, yaw, pitch, view_angle};
    look_ = look;
    if (look == Look::Free) {
        pos = before_plan_.pos, yaw = before_plan_.yaw, pitch = before_plan_.pitch,
        view_angle = before_plan_.view_angle;
        return;
    }
    yaw = look == Look::Side ? -kPi / 2 : 0.0;
    pitch = look == Look::Top ? -kPi / 2 : 0.0;
    focus(what, true);
}

void Camera::focus(const Bounds& what, bool at_once) {
    if (!what.valid()) return;
    const Vec3d size = what.size();
    const double radius = std::max(length(size) * 0.5, 420.0);
    if (is_plan()) {
        const double half = look_ == Look::Top     ? std::max(size.x * 0.6, size.z)
                            : look_ == Look::Front ? std::max(size.x * 0.6, size.y)
                                                   : std::max(size.z * 0.6, size.y);
        view_angle = 2.0 * std::atan(std::max(half * 0.6, 200.0) / kPlanDistance) * 180.0 / kPi;
        to_ = what.middle() - forward() * kPlanDistance;
        at_once = true;
    } else {
        to_ = what.middle() - forward() * (radius / std::sin(view_angle * kPi / 360.0) * 1.2);
    }
    from_ = pos;
    way_ = at_once ? 1.0 : 0.0;
    if (at_once) pos = to_;
}

void Camera::update(double seconds) {
    if (way_ >= 1.0) return;
    way_ = std::min(1.0, way_ + seconds / kFlight);
    const double t = 1.0 - std::pow(1.0 - way_, 3.0);
    pos = from_ + (to_ - from_) * t;
}

view::Camera Camera::for_scene() const {
    view::Camera c;
    c.pos = {static_cast<float>(pos.x), static_cast<float>(pos.y), static_cast<float>(pos.z)};
    c.angles = {static_cast<float>(pitch * 2048.0 / kPi), static_cast<float>(yaw * 2048.0 / kPi), 0.f};
    // The canvas has pixels 0.625 times as wide as high.
    c.scale = {1.f, 0.625f, 1.f};
    c.projection = static_cast<float>(view::kCanvasH * 0.5 / (0.625 * tangent(view_angle)));
    c.enlarged = c.projection / view::kProjection;
    return c;
}

double Camera::focal(const ViewRect& view) const { return view.h * 0.5 / tangent(view_angle); }

std::optional<Pixel> Camera::to_pixel(const Vec3d& at, const ViewRect& view) const {
    const Vec3d d = at - pos;
    const double depth = dot(d, forward());
    if (depth < kNearest) return std::nullopt;
    const double f = focal(view) / depth;
    return Pixel{static_cast<float>(view.x + view.w * 0.5 + dot(d, right()) * f),
                 static_cast<float>(view.y + view.h * 0.5 + dot(d, down()) * f)};
}

Ray Camera::ray(Pixel p, const ViewRect& view) const {
    const double f = focal(view);
    const double x = (p.x - view.x - view.w * 0.5) / f, y = (p.y - view.y - view.h * 0.5) / f;
    return {pos, unit(forward() + right() * x + down() * y)};
}

double Camera::pixel_size(const Vec3d& at, const ViewRect& view) const {
    return std::max(depth_of(at), kNearest) / focal(view);
}

}  // namespace blasto::editor
