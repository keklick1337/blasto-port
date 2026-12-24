// The mouse and the keys in the picture of the level: looking around, choosing, dragging, placing, drawing shapes.
#pragma once

#include "editor/editor.h"
#include "editor/ui/gizmo.h"

#include <optional>
#include <string>
#include <vector>

namespace blasto::editor {

class Tools {
public:
    explicit Tools(Editor& editor) : e_(editor) {}

    // Inside an ImGui frame, before the windows. `hovered`: the pointer is over the picture and over no window.
    void update(double seconds, bool hovered);
    void draw(ImDrawList* list);
    // Gives up what is being dragged or drawn; false: there was nothing.
    bool cancel();

    // What is under a pixel: a thing, or a polygon in the modes of the geometry.
    struct Found {
        std::optional<Ref> ref;
        std::optional<Vec3d> at;  // the place on the surface
        double distance = 1e30;
    };
    Found find(Pixel pixel) const;
    void click(Pixel pixel, Editor::Pick how);
    bool shows(const Ref& ref) const;  // by the filters and what is hidden
    void choose_box(Pixel a, Pixel b, Editor::Pick how);

private:
    void look_around(double seconds, bool hovered);
    void keys();
    void drag_gizmo(Pixel pointer);
    void begin_drag(Gizmo::Part part, Pixel pointer, bool extrude, bool copy);
    void shape_tool(Pixel pointer, bool hovered);
    unsigned gizmo_parts() const;
    bool gizmo_shown() const;
    Vec3d snapped_move(const Vec3d& move, Gizmo::Part part) const;
    std::optional<Vec3d> corner_near(Pixel pixel) const;
    std::optional<Vec3i> on_ground(Pixel pixel) const;  // snapped, for what is made there
    double depth_under(Pixel pixel) const;

    Editor& e_;
    Gizmo gizmo_;
    Gizmo::Part lit_ = 0;

    // A drag of the handles.
    std::optional<Transform> transform_;
    std::optional<Gizmo::Change> change_;
    Vec3d pivot_;
    Vec3d drawn_out_;  // by begin_extrusion()
    bool extruding_ = false;
    int gesture_ = 0;
    Points points_;
    Edges edges_;

    // A frame around what shall be chosen.
    std::optional<Pixel> frame_from_;
    bool framing_ = false;

    // A shape being drawn: its foot, then its height.
    enum class Drawing : unsigned char { None, Foot, Height } drawing_ = Drawing::None;
    Vec3i from_, to_;
    int turns_ = 0;
    float height_from_ = 0.f;

    bool panning_ = false, orbiting_ = false;
    std::optional<Vec3d> around_;
    double hold_depth_ = 2000.0;
    std::string readout_;
};

}  // namespace blasto::editor
