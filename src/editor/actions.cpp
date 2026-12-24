// Everything that can be done with one press: the menus, the bars, the keys and the console all take it from here.
#include "editor/document/edit_things.h"
#include "editor/editor.h"
#include "editor/ui/workspace.h"

#include <imgui.h>

namespace blasto::editor {
namespace {

constexpr int kCtrl = ImGuiMod_Ctrl, kShift = ImGuiMod_Shift, kAlt = ImGuiMod_Alt;

}  // namespace

void Editor::make_actions() {
    const auto add = [this](Action a) { actions_.push_back(std::move(a)); };
    const auto there = [this] { return level() != nullptr; };
    const auto chosen = [this] { return level() != nullptr && !level()->chosen.empty(); };
    const auto faces = [this] { return level() != nullptr && !level()->chosen.no_geometry(); };
    const auto things = [this] { return level() != nullptr && !level()->chosen.things.empty(); };

    // --- file ---
    add({"new_level", "file", kCtrl | ImGuiKey_N, Icon::Add, [this] { workspace_->show_dialog("new_level"); }});
    add({"open_level", "file", kCtrl | ImGuiKey_O, Icon::Folder, [this] { workspace_->show_dialog("open_level"); }});
    add({"save", "file", kCtrl | ImGuiKey_S, Icon::Save, [this] { report(save(), tr("editor.saved")); }, there});
    add({"save_all", "file", kCtrl | kShift | ImGuiKey_S, Icon::Nothing,
         [this] { report(save_all(), tr("editor.saved")); }, [this] { return unsaved(); }});
    add({"close_level", "file", kCtrl | ImGuiKey_W, Icon::Close, [this] { close_level(current_); }, there});
    add({"mod", "file", 0, Icon::Layers, [this] { workspace_->show_dialog("mod"); }});
    add({"import_mesh", "file", 0, Icon::Model, [this] { workspace_->show_dialog("import_mesh"); }, there});
    add({"play", "file", ImGuiKey_F5, Icon::Play, [this] { play(true); }, there});
    add({"play_start", "file", kShift | ImGuiKey_F5, Icon::Start, [this] { play(false); }, there});
    add({"leave", "file", 0, Icon::Close, [this] { close(); }});

    // --- edit ---
    add({"undo", "edit", kCtrl | ImGuiKey_Z, Icon::Undo, [this] { report(undo()); },
         [this] { return doc() != nullptr && doc()->can_undo(); }});
    add({"redo",
         "edit",
         kCtrl | ImGuiKey_Y,
         Icon::Redo,
         [this] { report(redo()); },
         [this] { return doc() != nullptr && doc()->can_redo(); },
         {},
         kCtrl | kShift | ImGuiKey_Z});
    add({"cut", "edit", kCtrl | ImGuiKey_X, Icon::Nothing, [this] { cut(); }, chosen});
    add({"copy", "edit", kCtrl | ImGuiKey_C, Icon::Copy, [this] { copy(); }, chosen});
    add({"paste", "edit", kCtrl | ImGuiKey_V, Icon::Paste, [this] { paste(); },
         [this, there] { return there() && !clipboard_.empty(); }});
    add({"duplicate", "edit", kCtrl | ImGuiKey_D, Icon::Duplicate, [this] { duplicate(); }, chosen});
    add({"delete", "edit", ImGuiKey_Delete, Icon::Delete, [this] { remove(); }, chosen});

    // --- choose ---
    add({"choose_all", "choose", kCtrl | ImGuiKey_A, Icon::All, [this] { choose_all(); }, there});
    add({"choose_none", "choose", kCtrl | kShift | ImGuiKey_A, Icon::None, [this] { choose_none(); }, chosen});
    add({"invert", "choose", kCtrl | ImGuiKey_I, Icon::Nothing, [this] { invert(); }, there});
    add({"choose_alike", "choose", 0, Icon::Filter, [this] { choose_alike(); }, chosen});
    add({"choose_linked", "choose", ImGuiKey_L, Icon::Linked, [this] { choose_linked(false, false); }, faces});
    add({"choose_flat", "choose", kShift | ImGuiKey_L, Icon::WholePiece, [this] { choose_linked(true, false); },
         faces});
    add({"choose_same_picture", "choose", kCtrl | ImGuiKey_L, Icon::Texture, [this] { choose_linked(false, true); },
         faces});
    add({"focus", "view", ImGuiKey_F, Icon::Focus, [this] { focus(); }, there});
    add({"hide", "view", ImGuiKey_H, Icon::Hidden, [this] { hide(true); }, chosen});
    add({"hide_others", "view", kShift | ImGuiKey_H, Icon::Nothing, [this] { hide(false); }, faces});
    add({"show_all", "view", kAlt | ImGuiKey_H, Icon::View, [this] { show_all(); }, there});

    // --- modes and tools ---
    const auto mode_action = [&](const char* id, int key, Icon icon, Mode m) {
        add({id, "", key, icon, [this, m] { set_mode(m); }, {}, [this, m] { return mode == m; }});
    };
    mode_action("things", ImGuiKey_1, Icon::Object, Mode::Things);
    mode_action("corners", ImGuiKey_2, Icon::Vertex, Mode::Corners);
    mode_action("edges", ImGuiKey_3, Icon::Edge, Mode::Edges);
    mode_action("faces", ImGuiKey_4, Icon::Face, Mode::Faces);
    const auto tool_action = [&](const char* id, int key, Icon icon, Tool t) {
        add({id, "", key, icon, [this, t] { tool = t; }, {}, [this, t] { return tool == t; }});
    };
    tool_action("select", ImGuiKey_Q, Icon::Select, Tool::Select);
    tool_action("move", ImGuiKey_W, Icon::Move, Tool::Move);
    tool_action("rotate", ImGuiKey_E, Icon::Rotate, Tool::Rotate);
    tool_action("scale", ImGuiKey_R, Icon::Scale, Tool::Scale);
    tool_action("place", ImGuiKey_P, Icon::Add, Tool::Place);
    tool_action("shape", ImGuiKey_B, Icon::AddBox, Tool::Shape);
    tool_action("paint", ImGuiKey_T, Icon::Paint, Tool::Paint);

    // --- things ---
    add({"drop", "things", ImGuiKey_End, Icon::Down, [this] { drop_to_floor(); }, things});
    add({"to_grid", "things", kCtrl | ImGuiKey_G, Icon::Grid, [this] { to_grid(); }, chosen});
    add({"turn_left", "things", ImGuiKey_Comma, Icon::UvTurnBack, [this] { turn(1, -setup.angle); }, chosen});
    add({"turn_right", "things", ImGuiKey_Period, Icon::UvTurn, [this] { turn(1, setup.angle); }, chosen});
    add({"to_object", "things", 0, Icon::Object, [this] { to_object(); },
         [this] { return level() && !level()->chosen.polygons.empty(); }});
    add({"to_level", "things", 0, Icon::Merge, [this] { to_level(); },
         [this] {
             if (level() == nullptr) return false;
             for (const Ref r : level()->chosen.things)
                 if (r.kind == Kind::Object) return true;
             return false;
         }});

    // --- geometry ---
    const auto geometry = [&](const char* id, int key, Icon icon, const char* step,
                              std::function<void(Document&, const Polygons&)> change) {
        add({id, "geometry", key, icon, [this, step, change] { change_faces(step, change); }, faces});
    };
    add({"extrude", "geometry", ImGuiKey_X, Icon::Extrude, [this] { extrude(std::max(setup.step, 16) * 4); }, faces});
    geometry("flip", ImGuiKey_N, Icon::Flip, "editor.step.flip", [](Document& d, const Polygons& p) { flip(d, p); });
    geometry("subdivide", 0, Icon::Subdivide, "editor.step.subdivide", [this](Document& d, const Polygons& p) {
        const Polygons made = subdivide(d, p);
        level()->chosen.clear_geometry();
        level()->chosen.polygons.insert(made.begin(), made.end());
        mode = Mode::Faces;
    });
    add({"split_edge", "geometry", 0, Icon::MiddlePoint,
         [this] {
             Document& d = *doc();
             Document::Edit edit(d, tr("editor.step.split"));
             Points made;
             for (const Edge& e : level()->chosen.edges) made.insert(blasto::editor::split_edge(d, e));
             level()->chosen.clear_geometry();
             level()->chosen.points = std::move(made);
             mode = Mode::Corners;
         },
         [this] { return level() != nullptr && !level()->chosen.edges.empty(); }});
    add({"weld", "geometry", 0, Icon::Weld,
         [this] {
             Document& d = *doc();
             Document::Edit edit(d, tr("editor.step.weld"));
             const int gone = weld(d, level()->chosen.corners(d), std::max(setup.step / 2, 4));
             level()->chosen.prune(d);
             toast(tr("editor.weld.done", {std::to_string(gone)}));
         },
         faces});
    add({"merge", "geometry", ImGuiKey_M, Icon::Merge,
         [this] {
             Document& d = *doc();
             Document::Edit edit(d, tr("editor.step.merge"));
             blasto::editor::merge(d, level()->chosen.corners(d), rounded(pivot()));
             level()->chosen.prune(d);
         },
         faces});
    add({"fill", "geometry", 0, Icon::DrawPolygon,
         [this] {
             Document& d = *doc();
             const Points corners = level()->chosen.corners(d);
             if (corners.size() < 3 || corners.size() > 4) return toast(tr("editor.fill.corners"), ToastKind::Error);
             Document::Edit edit(d, tr("editor.step.fill"));
             Polygon like;
             if (const Polygons beside = polygons_at(d, corners); !beside.empty()) like = d.polygons()[beside.front()];
             const Vec3d towards = level()->camera.pos - pivot();
             const Polygons made = fill(d, {corners.begin(), corners.end()}, towards, like);
             level()->chosen.clear_geometry();
             level()->chosen.polygons.insert(made.begin(), made.end());
             mode = Mode::Faces;
         },
         faces});
    const auto mirror_action = [&](const char* id, Icon icon, int axis) {
        geometry(id, 0, icon, "editor.step.mirror", [this, axis](Document& d, const Polygons& p) {
            const Vec3i at = rounded(pivot());
            mirror(d, p, axis, axis == 0 ? at.x : axis == 1 ? at.y : at.z);
            level()->chosen.points.clear(), level()->chosen.edges.clear();
        });
    };
    mirror_action("mirror_x", Icon::MirrorX, 0);
    mirror_action("mirror_y", Icon::MirrorY, 1);
    mirror_action("mirror_z", Icon::MirrorZ, 2);
    // Pictures.
    geometry("uv_flat", 0, Icon::UvStretch, "editor.step.uv",
             [this](Document& d, const Polygons& p) { uv_planar(d, p, setup.texels); });
    geometry("uv_fit", 0, Icon::UvFit, "editor.step.uv", [](Document& d, const Polygons& p) {
        // Each picture its own size; pieces with several are fitted one after the other.
        std::map<Id, Polygons> by_picture;
        for (const Id id : p) by_picture[d.polygons()[id].texture].push_back(id);
        for (const auto& [texture, list] : by_picture) {
            const TextureEntry* t = texture == kNone ? nullptr : d.textures().find(texture);
            if (t == nullptr || t->width() == 0) continue;
            uv_planar(d, list, 1.0 / 16);
            uv_fit(d, list, {0, 0}, {static_cast<double>(t->width()), static_cast<double>(t->height())});
        }
    });
    geometry("uv_turn", 0, Icon::UvTurn, "editor.step.uv",
             [](Document& d, const Polygons& p) { uv_transform(d, p, {0, 0}, 90, {1, 1}); });
    geometry("uv_mirror_u", 0, Icon::UvMirrorU, "editor.step.uv",
             [](Document& d, const Polygons& p) { uv_transform(d, p, {0, 0}, 0, {-1, 1}); });
    geometry("uv_mirror_v", 0, Icon::UvMirrorV, "editor.step.uv",
             [](Document& d, const Polygons& p) { uv_transform(d, p, {0, 0}, 0, {1, -1}); });
    geometry("uv_larger", 0, Icon::Nothing, "editor.step.uv",
             [](Document& d, const Polygons& p) { uv_transform(d, p, {0, 0}, 0, {0.5, 0.5}); });
    geometry("uv_smaller", 0, Icon::Nothing, "editor.step.uv",
             [](Document& d, const Polygons& p) { uv_transform(d, p, {0, 0}, 0, {2, 2}); });
    geometry("uv_continue", 0, Icon::Linked, "editor.step.uv", [this](Document& d, const Polygons& p) {
        const int reached = blasto::editor::uv_continue(d, p.front(), p);
        toast(tr("editor.uv.continued", {std::to_string(reached)}));
    });
    geometry("light", 0, Icon::Light, "editor.step.light",
             [](Document& d, const Polygons& p) { light(d, p, {-0.4, -0.85, -0.35}, 84, 48); });
    add({"paint_chosen", "geometry", kShift | ImGuiKey_T, Icon::Texture,
         [this] {
             if (texture.empty()) return toast(tr("editor.texture.choose"), ToastKind::Error);
             Document::Edit edit(*doc(), tr("editor.step.texture"));
             const auto id = take_texture(texture);
             if (!id) return toast(id.error(), ToastKind::Error);
             apply_texture(id.value());
         },
         faces});

    // --- view ---
    const auto shading = [&](const char* id, int key, Icon icon, Shading s) {
        add({id,
             "view",
             key,
             icon,
             [this, s] { setup.look.shading = s; },
             {},
             [this, s] { return setup.look.shading == s; }});
    };
    shading("show_picture", kAlt | ImGuiKey_1, Icon::Texture, Shading::Picture);
    shading("show_light", kAlt | ImGuiKey_2, Icon::Light, Shading::Light);
    shading("show_collision", kAlt | ImGuiKey_3, Icon::CollisionFloor, Shading::Collision);
    const auto toggle = [&](const char* id, int key, Icon icon, bool* value) {
        add({id, "view", key, icon, [value] { *value = !*value; }, {}, [value] { return *value; }});
    };
    toggle("lines", ImGuiKey_Z, Icon::Wireframe, &setup.look.lines);
    toggle("hidden", ImGuiKey_I, Icon::CollisionWall, &setup.look.hidden);
    toggle("fog", 0, Icon::Fog, &setup.look.fog);
    toggle("sky", 0, Icon::Weather, &setup.sky);
    toggle("models", 0, Icon::Model, &setup.models);
    toggle("labels", 0, Icon::Event, &setup.labels);
    toggle("ranges", 0, Icon::Measure, &setup.ranges);
    toggle("paths", 0, Icon::Waypoints, &setup.paths);
    toggle("all_paths", 0, Icon::Nothing, &setup.all_paths);
    toggle("grid", ImGuiKey_G, Icon::Grid, &setup.grid);
    const auto look = [&](const char* id, int key, Look l) {
        add({id, "view", key, Icon::Camera,
             [this, l] {
                 OpenLevel* o = level();
                 Bounds b = bounds_of(*o->doc, o->chosen);
                 if (!b.valid()) {  // what one looks at now
                     const auto hit =
                         o->view.pick({o->camera.pos, o->camera.forward()}, [](const Polygon&) { return true; }, false);
                     const Vec3d at = o->camera.pos + o->camera.forward() * (hit ? hit->distance : 4000.0);
                     b.add(at - Vec3d{4000, 1000, 4000}), b.add(at + Vec3d{4000, 1000, 4000});
                 }
                 o->camera.look_along(l, b);
             },
             [this] { return level() != nullptr; },
             [this, l] { return level() != nullptr && level()->camera.look() == l; }});
    };
    look("view_free", ImGuiKey_5, Look::Free);
    look("view_top", ImGuiKey_7, Look::Top);
    look("view_front", ImGuiKey_8, Look::Front);
    look("view_side", ImGuiKey_9, Look::Side);

    // --- snapping ---
    toggle("snap", ImGuiKey_S, Icon::Snap, &setup.snap);
    toggle("snap_grid", 0, Icon::Grid, &setup.snap_to_grid);
    toggle("snap_corner", ImGuiKey_V, Icon::Vertex, &setup.snap_to_corner);
    toggle("path_along", 0, Icon::Waypoints, &setup.path_along);
    toggle("both_halves", 0, Icon::Split, &setup.both_halves);
    add({"grid_finer", "", ImGuiKey_LeftBracket, Icon::Nothing, [this] { setup.step = std::max(1, setup.step / 2); }});
    add({"grid_coarser", "", ImGuiKey_RightBracket, Icon::Nothing,
         [this] { setup.step = std::min(8192, setup.step * 2); }});

    // --- windows ---
    add({"check", "window", ImGuiKey_F8, Icon::Warning, [this] { workspace_->show_window(Workspace::Problems); },
         there});
    add({"help", "window", ImGuiKey_F1, Icon::Help, [this] { workspace_->show_dialog("help"); }});
    add({"reset_layout", "window", 0, Icon::Reset, [this] { workspace_->reset_layout(); }});
    for (Action& a : actions_)
        if (std::string_view(a.id).starts_with("snap") || std::string_view(a.id) == "path_along" ||
            std::string_view(a.id) == "both_halves")
            a.menu = "snap";
}

const Editor::Action* Editor::action(std::string_view id) const {
    for (const Action& a : actions_)
        if (a.id == id) return &a;
    return nullptr;
}

bool Editor::run_action(std::string_view id) {
    const Action* a = action(id);
    if (a == nullptr || (a->possible && !a->possible())) return false;
    a->run();
    return true;
}

}  // namespace blasto::editor
