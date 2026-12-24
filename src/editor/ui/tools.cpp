#include "editor/ui/tools.h"

#include "editor/document/edit_things.h"
#include "editor/ui/workspace.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace blasto::editor {
namespace {

constexpr Matrix3 kIdentity{1, 0, 0, 0, 1, 0, 0, 0, 1};

Pixel pointer_now() {
    const ImVec2 p = ImGui::GetIO().MousePos;
    return {p.x, p.y};
}

float apart(Pixel a, Pixel b) { return std::hypot(a.x - b.x, a.y - b.y); }

std::string number(double v) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", std::round(v * 100.0) / 100.0);
    return text;
}

}  // namespace

bool Tools::shows(const Ref& ref) const {
    const OpenLevel* l = e_.level();
    if (l->hidden_things.contains(ref) || !e_.setup.shown[static_cast<std::size_t>(ref.kind)]) return false;
    if (ref.kind == Kind::Waypoint) return l->doc->waypoints()[ref.id].used();
    if (ref.kind == Kind::Start) return l->doc->starts()[ref.id].position != Vec3i{} || ref.id == 0;
    if (ref.kind == Kind::Placement) {
        const Placement& p = l->doc->placements()[ref.id];
        if (l->doc->object_of_placement(p) != kNone) return false;  // the object is there itself
        return e_.setup.roles[static_cast<std::size_t>(l->knowledge->role(p.object, p.script))];
    }
    return true;
}

// ---- what is under the pointer --------------------------------------------------------------------------------------

Tools::Found Tools::find(Pixel pixel) const {
    Found found;
    OpenLevel* l = e_.level();
    if (l == nullptr) return found;
    const Document& d = *l->doc;
    const Ray ray = l->camera.ray(pixel, e_.view);
    const bool collision = e_.setup.look.shading == Shading::Collision, walls = e_.setup.look.hidden || collision;
    const auto wanted = [&](const Polygon& p) { return p.visible ? !collision || has_collision(p) : walls; };
    const auto polygon = l->view.pick(ray, wanted, e_.setup.look.lines && l->camera.is_plan());
    if (polygon) {
        found.at = ray.at(polygon->distance);
        found.distance = polygon->distance;
        const Id object = d.polygons()[polygon->polygon].object;
        if (e_.mode != Mode::Things)
            found.ref = Ref{Kind::Polygon, polygon->polygon};
        else if (object != kNone && shows({Kind::Object, object}))
            found.ref = Ref{Kind::Object, object};
    }
    if (e_.mode != Mode::Things) return found;
    d.placements().each([&](Id id, const Placement& p) {
        const Ref ref{Kind::Placement, id};
        if (!shows(ref)) return;
        const auto* model = e_.setup.models ? l->gallery->find(p.object) : nullptr;
        if (model == nullptr) return;
        const auto hit = Gallery::hit(*model, p.position(), p.yaw(), ray);
        if (hit && *hit < found.distance) found = {ref, ray.at(*hit), *hit};
    });
    // Marks of things without a body: over everything, the nearest to the pointer.
    float nearest = style::px(11.f);
    const auto mark = [&](Ref ref, const Vec3d& at) {
        if (!shows(ref)) return;
        const auto p = l->camera.to_pixel(at, e_.view);
        if (!p || apart(*p, pixel) >= nearest) return;
        const double distance = length(at - l->camera.pos);
        if (distance > found.distance + 400.0 && ref.kind != Kind::Start) return;  // behind a wall
        nearest = apart(*p, pixel);
        found.ref = ref;
    };
    d.placements().each([&](Id id, const Placement& p) {
        if (!e_.setup.models || l->gallery->find(p.object) == nullptr)
            mark({Kind::Placement, id}, to_double(p.position()));
    });
    d.starts().each([&](Id id, const Start& s) { mark({Kind::Start, id}, to_double(s.position)); });
    d.waypoints().each([&](Id id, const Waypoint& w) {
        if (w.used()) mark({Kind::Waypoint, id}, to_double(w.position));
    });
    d.marks().each([&](Id id, const Mark& m) { mark({Kind::Mark, id}, to_double(m.position)); });
    d.links().each([&](Id id, const Link& k) { mark({Kind::Link, id}, to_double(k.position)); });
    return found;
}

void Tools::click(Pixel pixel, Editor::Pick how) {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    if (e_.mode == Mode::Things || e_.mode == Mode::Faces) {
        const Found found = find(pixel);
        if (!found.ref) {
            if (how == Editor::Pick::Replace) e_.choose_none();
            return;
        }
        Selection s;
        if (found.ref->kind != Kind::Polygon) {
            s.things.insert(*found.ref);
        } else {
            s.polygons.insert(found.ref->id);
            if (e_.setup.both_halves)
                if (const auto other = other_half(d, found.ref->id)) s.polygons.insert(*other);
        }
        return e_.choose(s, how);
    }
    // The nearest corner or edge of what is under the pointer and around it.
    float nearest = style::px(12.f);
    Selection s;
    const Found under = find(pixel);
    const Ray ray = l->camera.ray(pixel, e_.view);
    const auto in_sight = [&](const Vec3d& at) {
        return e_.setup.look.lines || !under.at ||
               dot(at - ray.origin, ray.direction) < under.distance + 160.0 + under.distance * 0.02;
    };
    d.polygons().each([&](Id id, const Polygon& p) {
        if (l->hidden_polygons.contains(id) ||
            (!p.visible && !e_.setup.look.hidden && e_.setup.look.shading != Shading::Collision))
            return;
        const Vec3i o = d.origin_of(p);
        for (std::size_t i = 0; i < 3; ++i) {
            const Vec3d a = to_double(p.at[i] + o);
            const auto pa = l->camera.to_pixel(a, e_.view);
            if (!pa) continue;
            if (e_.mode == Mode::Corners) {
                if (const float r = apart(*pa, pixel); r < nearest && in_sight(a)) {
                    nearest = r;
                    s.points = {{p.object, p.at[i]}};
                }
                continue;
            }
            const Vec3d b = to_double(p.at[(i + 1) % 3] + o);
            const auto pb = l->camera.to_pixel(b, e_.view);
            if (!pb) continue;
            const float dx = pb->x - pa->x, dy = pb->y - pa->y, len = dx * dx + dy * dy;
            const float t =
                len > 0.f ? std::clamp(((pixel.x - pa->x) * dx + (pixel.y - pa->y) * dy) / len, 0.f, 1.f) : 0.f;
            const float r = std::hypot(pixel.x - pa->x - dx * t, pixel.y - pa->y - dy * t);
            if (r < nearest && in_sight(a + (b - a) * t)) {
                nearest = r;
                s.edges = {edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]})};
            }
        }
    });
    if (s.empty() && how != Editor::Pick::Replace) return;
    e_.choose(s, how);
}

void Tools::choose_box(Pixel a, Pixel b, Editor::Pick how) {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    const float x0 = std::min(a.x, b.x), x1 = std::max(a.x, b.x), y0 = std::min(a.y, b.y), y1 = std::max(a.y, b.y);
    const auto inside = [&](const Vec3d& at) {
        const auto p = l->camera.to_pixel(at, e_.view);
        return p && p->x >= x0 && p->x <= x1 && p->y >= y0 && p->y <= y1;
    };
    Selection s;
    if (e_.mode == Mode::Things) {
        const auto add = [&](Ref ref) {
            if (shows(ref) && inside(to_double(d.position(ref)))) s.things.insert(ref);
        };
        d.placements().each([&](Id id, const Placement&) { add({Kind::Placement, id}); });
        d.objects().each([&](Id id, const Object&) { add({Kind::Object, id}); });
        d.starts().each([&](Id id, const Start&) { add({Kind::Start, id}); });
        d.waypoints().each([&](Id id, const Waypoint&) { add({Kind::Waypoint, id}); });
        d.marks().each([&](Id id, const Mark&) { add({Kind::Mark, id}); });
        d.links().each([&](Id id, const Link&) { add({Kind::Link, id}); });
        return e_.choose(s, how);
    }
    const bool collision = e_.setup.look.shading == Shading::Collision;
    d.polygons().each([&](Id id, const Polygon& p) {
        if (l->hidden_polygons.contains(id) || (!p.visible && !e_.setup.look.hidden && !collision)) return;
        const Vec3i o = d.origin_of(p);
        // What faces away is not seen and not meant.
        if (p.visible && !e_.setup.look.lines && dot(facing(p), l->camera.pos - to_double(p.at[0] + o)) < 0.0 &&
            !p.water())
            return;
        std::array<bool, 3> in{};
        for (std::size_t i = 0; i < 3; ++i) in[i] = inside(to_double(p.at[i] + o));
        if (e_.mode == Mode::Faces && in[0] && in[1] && in[2]) s.polygons.insert(id);
        for (std::size_t i = 0; i < 3; ++i) {
            if (e_.mode == Mode::Corners && in[i]) s.points.insert({p.object, p.at[i]});
            if (e_.mode == Mode::Edges && in[i] && in[(i + 1) % 3])
                s.edges.insert(edge_of({p.object, p.at[i]}, {p.object, p.at[(i + 1) % 3]}));
        }
    });
    e_.choose(s, how);
}

std::optional<Vec3d> Tools::corner_near(Pixel pixel) const {
    const OpenLevel* l = e_.level();
    const Document& d = *l->doc;
    float nearest = style::px(16.f);
    std::optional<Vec3d> best;
    d.polygons().each([&](Id id, const Polygon& p) {
        if (!p.visible || l->chosen.polygons.contains(id)) return;
        const Vec3i o = d.origin_of(p);
        for (const Vec3i& v : p.at) {
            if (points_.contains({p.object, v})) continue;
            const Vec3d at = to_double(v + o);
            const auto at_pixel = l->camera.to_pixel(at, e_.view);
            if (at_pixel && apart(*at_pixel, pixel) < nearest) nearest = apart(*at_pixel, pixel), best = at;
        }
    });
    return best;
}

std::optional<Vec3i> Tools::on_ground(Pixel pixel) const {
    const OpenLevel* l = e_.level();
    const Ray ray = l->camera.ray(pixel, e_.view);
    std::optional<Vec3d> at;
    if (const auto hit = l->view.pick(ray, [](const Polygon& p) { return p.visible && !p.water(); }, false))
        at = ray.at(hit->distance);
    else if (std::abs(ray.direction.y) > 0.02) {  // the plane of the lowest start point
        const double t = (l->doc->starts()[0].position.y - ray.origin.y) / ray.direction.y;
        if (t > 0.0 && t < 1e5) at = ray.at(t);
    }
    if (!at) return std::nullopt;
    if (e_.setup.snap) {
        const double s = e_.setup.step;
        at->x = std::round(at->x / s) * s, at->z = std::round(at->z / s) * s;
    }
    return rounded(*at);
}

double Tools::depth_under(Pixel pixel) const {
    const Found found = find(pixel);
    return found.at ? found.distance : hold_depth_;
}

// ---- the frame ------------------------------------------------------------------------------------------------------

void Tools::update(double seconds, bool hovered) {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    ImGuiIO& io = ImGui::GetIO();
    const Pixel p = pointer_now();
    readout_.clear();
    l->camera.view_angle = l->camera.is_plan() ? l->camera.view_angle : e_.setup.view_angle;
    look_around(seconds, hovered);
    l->camera.update(seconds);
    if (!io.WantTextInput && !e_.workspace_->panel_focused()) keys();
    if (e_.flying_) return;

    // The handles.
    if (gizmo_shown())
        gizmo_.place(e_.tool == Tool::Rotate  ? Gizmo::Kind::Turn
                     : e_.tool == Tool::Scale ? Gizmo::Kind::Size
                                              : Gizmo::Kind::Move,
                     transform_ && change_
                         ? pivot_ + (gizmo_.held() != 0 && e_.tool == Tool::Move ? change_->move : Vec3d{})
                         : e_.pivot(),
                     gizmo_parts());
    if (gizmo_.held() != 0) {
        drag_gizmo(p);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const bool nothing = extruding_ && change_ && length(change_->move) == 0.0;
            gizmo_.end();
            transform_.reset();
            change_.reset();
            if (nothing && l->doc->last_gesture() == gesture_) (void)e_.undo();
        }
        return;
    }
    lit_ = hovered && gizmo_shown() && !framing_ ? gizmo_.hit(l->camera, e_.view, p) : 0;

    const bool drawing = e_.tool == Tool::Shape;
    if (drawing) shape_tool(p, hovered);
    e_.hovered.reset();
    if (hovered && !panning_ && !orbiting_) {
        const Found found = find(p);
        e_.pointer = found.at;
        if (lit_ == 0 && !drawing && !framing_) e_.hovered = found.ref;
        if (found.at) hold_depth_ = found.distance;
    } else if (!hovered) {
        e_.pointer.reset();
    }
    if (drawing) return;

    const auto how = io.KeyCtrl ? Editor::Pick::Toggle : io.KeyShift ? Editor::Pick::Add : Editor::Pick::Replace;
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !io.KeyAlt) {
        if (lit_ != 0)
            return begin_drag(lit_, p, io.KeyShift && e_.mode != Mode::Things, io.KeyShift && e_.mode == Mode::Things);
        if (e_.tool == Tool::Place) {
            if (const auto at = on_ground(p)) {
                const double yaw =
                    std::atan2(l->camera.pos.x - at->x, l->camera.pos.z - at->z) * 180.0 / std::numbers::pi;
                const double angle = std::max(e_.setup.angle, 1.0);
                if (e_.place_what != Kind::Placement)
                    (void)e_.place_kind(e_.place_what, *at);
                else if (e_.to_place.empty())
                    e_.toast(tr("editor.place.choose"), ToastKind::Error);
                else
                    (void)e_.place(e_.to_place, *at, turned_yaw(0, std::round(yaw / angle) * angle), e_.place_script);
            }
            return;
        }
        if (e_.tool == Tool::Paint) {
            const auto found =
                e_.level()->view.pick(l->camera.ray(p, e_.view), [](const Polygon& q) { return q.visible; }, false);
            if (!found) return;
            const Polygon& q = l->doc->polygons()[found->polygon];
            if (io.KeyCtrl) {
                if (q.texture != kNone) e_.texture = l->doc->textures()[q.texture].name;
                return;
            }
            if (e_.texture.empty()) return e_.toast(tr("editor.texture.choose"), ToastKind::Error);
            Document::Edit edit(*l->doc, tr("editor.step.texture"));
            const auto id = e_.take_texture(e_.texture);
            if (!id) return e_.toast(id.error(), ToastKind::Error);
            Polygons both{found->polygon};
            if (const auto other = other_half(*l->doc, found->polygon); other && e_.setup.both_halves)
                both.push_back(*other);
            set_texture(*l->doc, both, id.value());
            return;
        }
        frame_from_ = p;
    }
    if (frame_from_) {
        if (apart(*frame_from_, p) > style::px(5.f)) framing_ = true;
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            if (framing_)
                choose_box(*frame_from_, p, how);
            else
                click(p, how);
            frame_from_.reset();
            framing_ = false;
        }
    }
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && lit_ == 0 && e_.tool != Tool::Place) {
        if (e_.mode == Mode::Things)
            e_.focus();
        else
            e_.choose_linked(true, false);
    }
}

void Tools::look_around(double seconds, bool hovered) {
    OpenLevel* l = e_.level();
    ImGuiIO& io = ImGui::GetIO();
    Camera& c = l->camera;
    const Pixel p = pointer_now();
    // The right button: look and fly.
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right) && gizmo_.held() == 0) {
        if (drawing_ != Drawing::None)
            drawing_ = Drawing::None;
        else if (c.is_plan())
            panning_ = true;
        else
            e_.flying_ = true;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right)) e_.flying_ = false;
    const double turn = 0.0032 * e_.setup.turn_speed;
    if (e_.flying_) c.turn(e_.turn_x_ * turn, -e_.turn_y_ * turn);
    e_.turn_x_ = e_.turn_y_ = 0.f;
    const bool keys = !io.WantTextInput && !io.KeyCtrl;
    if (keys && e_.flying_) {
        const auto way = [](ImGuiKey plus, ImGuiKey minus) {
            return static_cast<double>(ImGui::IsKeyDown(plus)) - static_cast<double>(ImGui::IsKeyDown(minus));
        };
        const Vec3d by{way(ImGuiKey_W, ImGuiKey_S), way(ImGuiKey_D, ImGuiKey_A), way(ImGuiKey_E, ImGuiKey_Q)};
        c.fly(by, seconds, io.KeyShift ? 4.0 : io.KeyAlt ? 0.25 : 1.0);
        if (io.MouseWheel != 0.f)
            e_.setup.speed = std::clamp(e_.setup.speed * std::pow(1.2, io.MouseWheel), 200.0, 80000.0);
    }
    if (keys && !e_.flying_) {
        const auto way = [](ImGuiKey plus, ImGuiKey minus) {
            return static_cast<double>(ImGui::IsKeyDown(plus)) - static_cast<double>(ImGui::IsKeyDown(minus));
        };
        c.fly({way(ImGuiKey_UpArrow, ImGuiKey_DownArrow), way(ImGuiKey_RightArrow, ImGuiKey_LeftArrow),
               way(ImGuiKey_PageUp, ImGuiKey_PageDown)},
              seconds, io.KeyShift ? 4.0 : 1.0);
    }
    c.speed = e_.setup.speed;
    // The middle button: along the picture; with Alt around what is under it.
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Middle)) {
        hold_depth_ = depth_under(p);
        panning_ = true;
    }
    if (hovered && io.KeyAlt && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        orbiting_ = true;
        around_ = e_.level()->chosen.empty() ? c.ray(p, e_.view).at(depth_under(p)) : e_.pivot();
    }
    if (panning_) {
        c.pan(io.MouseDelta.x, io.MouseDelta.y, c.is_plan() ? 60000.0 : hold_depth_, e_.view);
        panning_ =
            ImGui::IsMouseDown(ImGuiMouseButton_Middle) || (c.is_plan() && ImGui::IsMouseDown(ImGuiMouseButton_Right));
    }
    if (orbiting_) {
        c.orbit(io.MouseDelta.x * turn * 1.6, -io.MouseDelta.y * turn * 1.6, *around_);
        orbiting_ = ImGui::IsMouseDown(ImGuiMouseButton_Left);
    }
    if (hovered && !e_.flying_ && io.MouseWheel != 0.f)
        c.dolly(io.MouseWheel, c.ray(p, e_.view).direction, depth_under(p));
}

void Tools::keys() {
    if (ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        if (!cancel()) {
            const bool puts_down = e_.tool == Tool::Place || e_.tool == Tool::Shape || e_.tool == Tool::Paint;
            if (puts_down || (e_.tool != Tool::Select && e_.level()->chosen.empty()))
                e_.tool = Tool::Select;
            else
                e_.choose_none();
        }
        return;
    }
    if (drawing_ != Drawing::None && ImGui::IsKeyPressed(ImGuiKey_R, false)) {
        turns_ = (turns_ + 1) % 4;
        return;
    }
    if (e_.flying_ || gizmo_.held() != 0) return;  // the letters fly
    // Longest chord first is not needed: a chord fits only with exactly its modifiers.
    for (const Editor::Action& a : e_.actions()) {
        const bool pressed =
            (a.key != 0 && ImGui::IsKeyChordPressed(a.key)) || (a.key2 != 0 && ImGui::IsKeyChordPressed(a.key2));
        if (!pressed) continue;
        if (!a.possible || a.possible()) a.run();
        return;
    }
    // A step of the grid with the arrows of the number block.
    const double s = e_.setup.step;
    const auto nudge = [&](ImGuiKey key, const Vec3d& by) {
        if (ImGui::IsKeyPressed(key) && !e_.level()->chosen.empty()) e_.move(by * s);
    };
    nudge(ImGuiKey_Keypad4, {-1, 0, 0});
    nudge(ImGuiKey_Keypad6, {1, 0, 0});
    nudge(ImGuiKey_Keypad8, {0, 0, 1});
    nudge(ImGuiKey_Keypad2, {0, 0, -1});
    nudge(ImGuiKey_Keypad9, {0, -1, 0});
    nudge(ImGuiKey_Keypad3, {0, 1, 0});
}

// ---- the handles ----------------------------------------------------------------------------------------------------

bool Tools::gizmo_shown() const {
    const OpenLevel* l = e_.level();
    if (l == nullptr || l->chosen.empty()) return false;
    return e_.tool == Tool::Move || e_.tool == Tool::Rotate || e_.tool == Tool::Scale;
}

unsigned Tools::gizmo_parts() const {
    const OpenLevel* l = e_.level();
    unsigned parts = 7;
    const bool only_points = l->chosen.no_geometry() && std::none_of(l->chosen.things.begin(), l->chosen.things.end(),
                                                                     [](Ref r) { return r.kind == Kind::Object; });
    // Things only have a yaw; several of them can still be spread.
    if (e_.tool == Tool::Rotate && only_points) parts = 2;
    if (e_.tool == Tool::Scale && only_points && l->chosen.things.size() < 2) parts = 0;
    if (l->camera.look() == Look::Top) parts &= e_.tool == Tool::Rotate ? 2u : 5u;
    if (l->camera.look() == Look::Front) parts &= e_.tool == Tool::Rotate ? 4u : 3u;
    if (l->camera.look() == Look::Side) parts &= e_.tool == Tool::Rotate ? 1u : 6u;
    return parts;
}

void Tools::begin_drag(Gizmo::Part part, Pixel pointer, bool extrude, bool copy) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    static int next = 0;
    gesture_ = ++next * 2 + 1;
    pivot_ = e_.pivot();
    if (copy) e_.duplicate_in_place();
    drawn_out_ = {};
    extruding_ = extrude && e_.tool == Tool::Move && e_.mode != Mode::Corners;
    if (extruding_) {
        Document::Edit edit(d, tr("editor.step.extrude"), gesture_);
        drawn_out_ = e_.begin_extrusion();
    }
    points_ = l->chosen.points;
    edges_ = l->chosen.edges;
    transform_.emplace(e_.start_transform());
    points_.merge(points_of(d, l->chosen.polygon_list()));
    gizmo_.begin(part, l->camera, e_.view, pointer);
    change_ = Gizmo::Change{};
}

Vec3d Tools::snapped_move(const Vec3d& move, Gizmo::Part part) const {
    Vec3d by = move;
    if (!e_.setup.snap || ImGui::GetIO().KeyCtrl) return by;
    const double s = e_.setup.step;
    const auto snap = [&](double at, double way, unsigned axis) {
        if ((part & axis) == 0) return 0.0;
        if (e_.setup.snap_to_grid) return std::round((at + way) / s) * s - at;
        return std::round(way / s) * s;
    };
    return {snap(pivot_.x, by.x, 1), snap(pivot_.y, by.y, 2), snap(pivot_.z, by.z, 4)};
}

void Tools::drag_gizmo(Pixel pointer) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    Gizmo::Change c = gizmo_.drag(l->camera, e_.view, pointer);
    Matrix3 matrix = kIdentity;
    double turn = 0.0;
    const char* label = "editor.step.move";
    if (e_.tool == Tool::Move) {
        if (e_.setup.snap_to_corner)
            if (const auto corner = corner_near(pointer)) {
                const Vec3d way = *corner - pivot_;
                c.move = {(gizmo_.held() & 1) != 0 ? way.x : 0.0, (gizmo_.held() & 2) != 0 ? way.y : 0.0,
                          (gizmo_.held() & 4) != 0 ? way.z : 0.0};
            } else {
                c.move = snapped_move(c.move, gizmo_.held());
            }
        else
            c.move = snapped_move(c.move, gizmo_.held());
        readout_ = number(c.move.x) + "  " + number(c.move.y) + "  " + number(c.move.z);
    } else if (e_.tool == Tool::Rotate) {
        label = "editor.step.turn";
        if (e_.setup.snap && !ImGui::GetIO().KeyCtrl)
            c.degrees = std::round(c.degrees / e_.setup.angle) * e_.setup.angle;
        matrix = turn_about(c.axis, c.degrees);
        turn = c.axis == 1 ? c.degrees : 0.0;
        readout_ = number(c.degrees) + "\xC2\xB0";
    } else {
        label = "editor.step.size";
        const auto step = [&](double v) {
            return e_.setup.snap && !ImGui::GetIO().KeyCtrl ? std::max(0.05, std::round(v * 20.0) / 20.0) : v;
        };
        c.size = {step(c.size.x), step(c.size.y), step(c.size.z)};
        matrix = scaling(c.size.x, c.size.y, c.size.z);
        readout_ = number(c.size.x) + " x " + number(c.size.y) + " x " + number(c.size.z);
    }
    const bool still = change_ && length(change_->move - c.move) == 0.0 && change_->degrees == c.degrees &&
                       length(change_->size - c.size) == 0.0;
    change_ = c;
    if (still) return;
    {
        Document::Edit edit(d, tr(extruding_ ? "editor.step.extrude" : label), gesture_);
        transform_->apply(d, matrix, pivot_, c.move - drawn_out_, turn);
    }
    const auto moved = [&](const Point& p) {
        const Object* o = p.object == kNone ? nullptr : d.objects().find(p.object);
        const Vec3i origin = o != nullptr ? o->position : Vec3i{};
        return Point{p.object,
                     rounded(pivot_ + matrix * (to_double(p.at + origin) - pivot_) + c.move - drawn_out_) - origin};
    };
    if (e_.mode == Mode::Corners) {
        l->chosen.points.clear();
        for (const Point& p : points_) l->chosen.points.insert(moved(p));
    } else if (e_.mode == Mode::Edges) {
        l->chosen.edges.clear();
        for (const Edge& e : edges_) l->chosen.edges.insert(edge_of(moved(e.a), moved(e.b)));
    }
}

bool Tools::cancel() {
    if (gizmo_.held() != 0) {
        gizmo_.end();
        transform_.reset();
        change_.reset();
        if (OpenLevel* l = e_.level(); l != nullptr && l->doc->last_gesture() == gesture_) (void)e_.undo();
        return true;
    }
    if (drawing_ != Drawing::None) return drawing_ = Drawing::None, true;
    if (framing_) return framing_ = false, frame_from_.reset(), true;
    return false;
}

// ---- shapes ---------------------------------------------------------------------------------------------------------

void Tools::shape_tool(Pixel p, bool hovered) {
    const OpenLevel* l = e_.level();
    const bool flat = e_.shape == ShapeKind::Plane;
    if (drawing_ == Drawing::None) {
        if (!hovered || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::GetIO().KeyAlt) return;
        const auto at = on_ground(p);
        if (!at) return;
        from_ = to_ = *at;
        drawing_ = Drawing::Foot;
        return;
    }
    if (drawing_ == Drawing::Foot) {
        // On the level of the first corner.
        const Ray ray = l->camera.ray(p, e_.view);
        if (std::abs(ray.direction.y) > 0.01) {
            const double t = (from_.y - ray.origin.y) / ray.direction.y;
            if (t > 0.0 && t < 2e5) {
                Vec3d at = ray.at(t);
                const double s = e_.setup.snap ? e_.setup.step : 1.0;
                to_ = {static_cast<std::int32_t>(std::round(at.x / s) * s), from_.y,
                       static_cast<std::int32_t>(std::round(at.z / s) * s)};
            }
        }
        readout_ = number(std::abs(to_.x - from_.x)) + " x " + number(std::abs(to_.z - from_.z));
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) return;
        if (from_.x == to_.x && from_.z == to_.z) {
            drawing_ = Drawing::None;
            return;
        }
        if (flat) {
            e_.add_shape(e_.shape, from_, to_, turns_);
            drawing_ = Drawing::None;
            return;
        }
        if (e_.shape != ShapeKind::Wall && (from_.x == to_.x || from_.z == to_.z)) {
            drawing_ = Drawing::None;
            return;
        }
        drawing_ = Drawing::Height;
        height_from_ = p.y;
        to_.y = from_.y;
        return;
    }
    const Vec3d foot = to_double(to_);
    const double s = e_.setup.snap ? e_.setup.step : 1.0;
    const double raw = (height_from_ - p.y) * l->camera.pixel_size(foot, e_.view);
    const double height = std::round(raw / s) * s;
    to_.y = from_.y - static_cast<std::int32_t>(height);
    readout_ = number(height);
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (to_.y == from_.y) to_.y = from_.y - e_.setup.shape_height;
        e_.add_shape(e_.shape, from_, to_, turns_);
        drawing_ = Drawing::None;
    }
}

// ---- the picture ----------------------------------------------------------------------------------------------------

void Tools::draw(ImDrawList* list) {
    const OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const Camera& c = l->camera;
    if (gizmo_shown())
        gizmo_.draw(list, c, e_.view, gizmo_.held() != 0 ? gizmo_.held() : lit_, change_ ? &*change_ : nullptr);
    const Pixel p = pointer_now();
    if (framing_ && frame_from_) {
        const ImVec2 a{std::min(frame_from_->x, p.x), std::min(frame_from_->y, p.y)},
            b{std::max(frame_from_->x, p.x), std::max(frame_from_->y, p.y)};
        list->AddRectFilled(a, b, IM_COL32(61, 126, 219, 40));
        list->AddRect(a, b, style::kAccentHover);
    }
    if (drawing_ != Drawing::None) {
        const Vec3d a = to_double(from_), b = to_double(to_);
        const auto line = [&](const Vec3d& from, const Vec3d& to) {
            const auto pa = c.to_pixel(from, e_.view), pb = c.to_pixel(to, e_.view);
            if (pa && pb) list->AddLine({pa->x, pa->y}, {pb->x, pb->y}, IM_COL32(255, 224, 92, 255), style::px(1.6f));
        };
        const std::array<Vec3d, 4> foot{Vec3d{a.x, a.y, a.z}, {b.x, a.y, a.z}, {b.x, a.y, b.z}, {a.x, a.y, b.z}};
        if (e_.shape == ShapeKind::Wall) {
            line(a, {b.x, a.y, b.z});
            line({a.x, b.y, a.z}, b);
            line(a, {a.x, b.y, a.z}), line({b.x, a.y, b.z}, b);
        } else {
            for (std::size_t i = 0; i < 4; ++i) {
                const Vec3d top{foot[i].x, b.y, foot[i].z}, next{foot[(i + 1) % 4].x, b.y, foot[(i + 1) % 4].z};
                line(foot[i], foot[(i + 1) % 4]);
                if (b.y != a.y) line(top, next), line(foot[i], top);
            }
        }
        if (e_.shape == ShapeKind::Ramp || e_.shape == ShapeKind::Stairs) {  // which way it rises
            const Vec3d middle{(a.x + b.x) / 2, a.y, (a.z + b.z) / 2};
            const Vec3d way = turns_ == 0   ? Vec3d{1, 0, 0}
                              : turns_ == 1 ? Vec3d{0, 0, 1}
                              : turns_ == 2 ? Vec3d{-1, 0, 0}
                                            : Vec3d{0, 0, -1};
            const double half = (turns_ % 2 == 0 ? std::abs(b.x - a.x) : std::abs(b.z - a.z)) * 0.5;
            const Vec3d low = middle - way * half, high = middle + way * half + Vec3d{0, b.y - a.y, 0};
            line(low, high);
            const Vec3d side{way.z, 0, way.x};
            line(high, high - way * (half * 0.3) + side * (half * 0.15) + Vec3d{0, (a.y - b.y) * 0.15, 0});
            line(high, high - way * (half * 0.3) - side * (half * 0.15) + Vec3d{0, (a.y - b.y) * 0.15, 0});
        }
    }
    if (!readout_.empty()) {
        const style::Font mono(style::Face::Mono);
        const ImVec2 size = ImGui::CalcTextSize(readout_.c_str());
        const ImVec2 at{p.x + style::px(18.f), p.y + style::px(14.f)};
        list->AddRectFilled({at.x - style::px(6.f), at.y - style::px(3.f)},
                            {at.x + size.x + style::px(6.f), at.y + size.y + style::px(3.f)}, IM_COL32(30, 31, 34, 225),
                            style::px(4.f));
        list->AddText(at, style::kText, readout_.c_str());
    }
}

}  // namespace blasto::editor
