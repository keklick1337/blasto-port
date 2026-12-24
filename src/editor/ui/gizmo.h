// The handles at what is chosen: arrows and planes to move, rings to turn, boxes to size.
#pragma once

#include "editor/view/camera.h"

#include <imgui.h>

#include <array>
#include <optional>

namespace blasto::editor {

class Gizmo {
public:
    enum class Kind : unsigned char { Move, Turn, Size };
    // Bits 1, 2, 4: along x, y, z. All three: freely in the plane of the picture, or evenly in size.
    using Part = unsigned;

    struct Change {
        Vec3d move;     // from the start of the drag, not snapped
        int axis = -1;  // of a turn
        double degrees = 0.0;
        Vec3d size{1.0, 1.0, 1.0};
    };

    void place(Kind kind, const Vec3d& at, unsigned parts) { kind_ = kind, at_ = at, parts_ = parts; }
    // The part under the pointer, 0 for none.
    Part hit(const Camera& camera, const ViewRect& view, Pixel pointer) const;
    void draw(ImDrawList* list, const Camera& camera, const ViewRect& view, Part lit, const Change* change) const;

    void begin(Part part, const Camera& camera, const ViewRect& view, Pixel pointer);
    Change drag(const Camera& camera, const ViewRect& view, Pixel pointer) const;
    Part held() const { return held_; }
    void end() { held_ = 0; }

private:
    double reach(const Camera& camera, const ViewRect& view, const Vec3d& at) const;
    std::optional<Vec3d> on_part(Part part, const Ray& ray, const Vec3d& at, const Vec3d& forward) const;

    Kind kind_ = Kind::Move;
    Vec3d at_;
    unsigned parts_ = 7;
    Part held_ = 0;
    Vec3d start_at_, grabbed_;
    double start_reach_ = 1.0, start_angle_ = 0.0;
    Pixel start_pixel_;
};

}  // namespace blasto::editor
