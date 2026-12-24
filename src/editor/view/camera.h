// The eye of the editor, and the way between the level and the pixels of its view. Coordinates of the level: x right,
// y down, z forward.
#pragma once

#include "editor/document/selection.h"
#include "view/scene.h"

#include <array>
#include <optional>

namespace blasto::editor {

struct Pixel {
    float x = 0.f, y = 0.f;
};
struct Ray {
    Vec3d origin, direction;  // of length 1
    Vec3d at(double distance) const { return origin + direction * distance; }
};
// Where the view lies in the window, in pixels.
struct ViewRect {
    float x = 0.f, y = 0.f, w = 1.f, h = 1.f;
    bool contains(Pixel p) const { return p.x >= x && p.y >= y && p.x < x + w && p.y < y + h; }
};

enum class Look : unsigned char { Free, Top, Front, Side };

class Camera {
public:
    Vec3d pos;
    double yaw = 0.0, pitch = 0.0;  // radians; positive: to the right, up
    double view_angle = 60.0;       // from the upper to the lower edge, degrees
    double speed = 6000.0;          // units a second

    Vec3d right() const;
    Vec3d down() const;
    Vec3d forward() const;

    // Parts of -1..1 along forward, right and up.
    void fly(const Vec3d& forward_right_up, double seconds, double factor);
    void turn(double to_right, double up);  // radians
    void orbit(double to_right, double up, const Vec3d& around);
    void pan(double pixels_x, double pixels_y, double depth, const ViewRect& view);
    void dolly(double steps, const Vec3d& direction, double depth);

    // Along an axis with next to no perspective, as a plan. Free: back to where it was.
    void look_along(Look look, const Bounds& what);
    Look look() const { return look_; }
    bool is_plan() const { return look_ != Look::Free; }

    // Goes to a place from which all of it is seen, over a moment.
    void focus(const Bounds& what, bool at_once = false);
    void update(double seconds);
    bool moving() const { return way_ < 1.0; }
    void stay() { way_ = 1.0; }

    view::Camera for_scene() const;
    // Focal length in pixels for a view of this height.
    double focal(const ViewRect& view) const;
    std::optional<Pixel> to_pixel(const Vec3d& at, const ViewRect& view) const;
    double depth_of(const Vec3d& at) const { return dot(at - pos, forward()); }
    Ray ray(Pixel pixel, const ViewRect& view) const;
    // Units of the level a pixel is wide at a place.
    double pixel_size(const Vec3d& at, const ViewRect& view) const;

private:
    Look look_ = Look::Free;
    struct Pose {
        Vec3d pos;
        double yaw = 0.0, pitch = 0.0, view_angle = 60.0;
    } before_plan_;
    Vec3d from_, to_;
    double way_ = 1.0;
};

}  // namespace blasto::editor
