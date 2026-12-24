// The picture of the level: the 3D scene behind the windows, and the marks and labels over it.
#include "editor/document/edit_things.h"
#include "editor/editor.h"
#include "editor/ui/tools.h"
#include "editor/ui/workspace.h"
#include "render/frame/renderer.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::editor {
namespace {

constexpr view::Color kChosen{255, 176, 48}, kHovered{120, 190, 255}, kPath{90, 220, 255}, kRange{255, 220, 90},
    kGrid{150, 158, 172};
constexpr double kFarthestMark = 60000.0;

view::Vec3 to_float(const Vec3d& v) {
    return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
}
std::uint8_t byte_of(std::int32_t v) { return static_cast<std::uint8_t>(std::clamp(v, 0, 255)); }

view::Style line_style(float opacity, bool through) {
    view::Style s;
    s.blend = view::Blend::Alpha;
    s.opacity = opacity;
    s.depth_test = !through;
    s.bias = 14.f;
    return s;
}

void line(view::Scene& scene, const Vec3d& a, const Vec3d& b, view::Color colour, float width = 1.f,
          float opacity = 1.f, bool through = false) {
    scene.line(to_float(a), to_float(b), width * 0.6f, colour, colour, line_style(opacity, through));
}

void ring(view::Scene& scene, const Vec3d& at, double radius, view::Color colour, float opacity) {
    constexpr int kSteps = 64;
    const auto point = [&](int i) {
        const double a = i * 2.0 * std::numbers::pi / kSteps;
        return at + Vec3d{std::cos(a) * radius, 0.0, std::sin(a) * radius};
    };
    for (int i = 0; i < kSteps; ++i) line(scene, point(i), point(i + 1), colour, 1.f, opacity, true);
}

std::vector<Vec3d> path_of_placement(const Document& d, const Placement& p) {
    std::vector<Vec3d> out;
    for (std::size_t n = 7; n < 9; ++n)
        for (int i = 0; p.has(n) && i < 4; ++i) {
            const auto id = static_cast<Id>(static_cast<std::uint32_t>(p.get(n)) >> (i * 8) & 0xFF);
            if (id == 0 || !d.waypoints().has(id) || !d.waypoints()[id].used()) return out;
            out.push_back(to_double(d.waypoints()[id].position));
        }
    return out;
}

ImU32 role_ink(Role role) {
    constexpr std::array<ImU32, 5> kInks = {IM_COL32(232, 92, 80, 255), IM_COL32(240, 130, 200, 255),
                                            IM_COL32(110, 205, 110, 255), IM_COL32(236, 160, 60, 255),
                                            IM_COL32(110, 170, 250, 255)};
    return kInks[static_cast<std::size_t>(role)];
}

}  // namespace

void Editor::render(double seconds) {
    time_ += seconds;
    frame_seconds_ = seconds;
    if (!active_) return;
    auto& renderer = host.renderer();
    // The level as it is, over the whole window: no bars, no effects of the picture.
    if (!settings_kept_) settings_kept_ = renderer.settings();
    sh::frame::Settings plain = *settings_kept_;
    plain.aspect = 0.f;
    plain.render_height = 0;
    plain.render_scale = 1.f;
    plain.post = {};
    renderer.apply(plain);
    draw_scene(seconds);
}

void Editor::give_back_settings() {
    if (settings_kept_) host.renderer().apply(*settings_kept_);
    settings_kept_.reset();
}

void Editor::draw_scene(double seconds) {
    auto& renderer = host.renderer();
    const auto& picture = renderer.picture();
    const float w = static_cast<float>(picture.w), h = static_cast<float>(picture.h);
    const sh::draw2d::Rect part{(view.x - static_cast<float>(picture.x)) / w,
                                (view.y - static_cast<float>(picture.y)) / h, view.w / w, view.h / h};
    std::array<float, 4> clear{0.09f, 0.095f, 0.105f, 1.f};
    OpenLevel* l = level();
    if (l == nullptr || view.w < 8.f || view.h < 8.f) {
        scene_.begin({}, {}, 1.f);
        renderer.draw_scene(scene_.meshes(), scene_.mesh_camera(), clear);
        return;
    }
    const Environment& around = l->doc->environment();
    view::FrameTime time;
    time.seconds = seconds;
    scene_.begin(time, l->camera.for_scene(), view.w / view.h);
    view::Surroundings s;
    s.distance.fog_start = static_cast<float>(around.draw_distance != 0 ? around.draw_distance : 3500);
    s.distance.background = {byte_of(around.background_colour.x), byte_of(around.background_colour.y),
                             byte_of(around.background_colour.z)};
    s.distance.limit = s.distance.fog_start + 7000.f;
    LevelLook look = setup.look;
    if (setup.sky && !l->camera.is_plan() && look.shading == Shading::Picture) {
        const auto it = std::find(view::kBackgroundNames.begin(), view::kBackgroundNames.end(), around.background);
        s.sky_id = it == view::kBackgroundNames.end() ? 0 : static_cast<int>(it - view::kBackgroundNames.begin());
        s.horizon.enabled = around.horizon.enabled;
        s.horizon.y = static_cast<float>(around.horizon.y);
        s.horizon.color = {around.horizon.colour.r, around.horizon.colour.g, around.horizon.colour.b};
        s.horizon.translucent = around.horizon.translucent;
        s.horizon.blend_mode = static_cast<int>(around.horizon.blend);
        s.horizon.scroll_shift = around.horizon.scroll_shift;
        s.game_time = time_ * 30.0;
        s.tinted = show_under_water;
        s.under_water = show_under_water;
        s.tint = {around.underwater.colour.r, around.underwater.colour.g, around.underwater.colour.b};
        s.tint_blend_mode = static_cast<int>(around.underwater.blend);
        l->sky.draw(scene_, s);
        clear = {static_cast<float>(s.distance.background.r) / 255.f,
                 static_cast<float>(s.distance.background.g) / 255.f,
                 static_cast<float>(s.distance.background.b) / 255.f, 1.f};
    }
    look.fog = setup.look.fog && !l->camera.is_plan();
    if (look.fog) {
        scene_.meshes().fog = s.distance.fog();
        look.distance = s.distance;
    } else {
        scene_.meshes().fog = sh::mesh3d::Fog::none();
    }
    scene_.meshes().sway = {};
    l->view.draw(scene_, look);
    draw_things(scene_);
    scene_.finish_world();
    renderer.draw_scene(scene_.meshes(), scene_.mesh_camera(), clear, part);
    if (show_under_water) {
        renderer.set_canvas_part(part);
        scene_.draw_screen(renderer.canvas());
        renderer.set_canvas_part();
    }
}

void Editor::draw_things(view::Scene& scene) {
    OpenLevel* l = level();
    const Document& d = *l->doc;
    const auto shown = [&](Ref ref) { return tools_->shows(ref); };
    const auto light_up = [&](const PolygonMesh& mesh, const sh::gfx::Mat4& place, view::Color colour, float fill) {
        MeshLook look;
        look.lines = true;
        look.pull = 0.004f;
        look.tint = {4.f * static_cast<float>(colour.r) / 255.f, 4.f * static_cast<float>(colour.g) / 255.f,
                     4.f * static_cast<float>(colour.b) / 255.f, fill};
        mesh.draw(scene, place, look);
    };
    if (setup.grid) {
        // Around what one looks at, on the height of what is chosen or of the ground there.
        const Camera& c = l->camera;
        Vec3d at = pointer ? *pointer : c.pos + c.forward() * 3000.0;
        if (!l->chosen.empty()) at = pivot();
        double step = std::max(setup.step, 1);
        while (step / c.pixel_size(at, view) < 9.0) step *= 2.0;
        constexpr int kLines = 24;
        const double x = std::round(at.x / step) * step, z = std::round(at.z / step) * step, reach = kLines * step;
        const auto bright = [&](double v) { return std::abs(std::remainder(v, step * 8.0)) < 0.5 ? 0.42f : 0.16f; };
        for (int i = -kLines; i <= kLines; ++i) {
            line(scene, {x + i * step, at.y, z - reach}, {x + i * step, at.y, z + reach}, kGrid, 0.5f,
                 bright(x + i * step));
            line(scene, {x - reach, at.y, z + i * step}, {x + reach, at.y, z + i * step}, kGrid, 0.5f,
                 bright(z + i * step));
        }
    }
    const view::Vec3 eye = scene.camera().pos;
    if (setup.models && setup.look.shading != Shading::Collision) {
        MeshLook plain;
        plain.fog = setup.look.fog && !l->camera.is_plan();
        const auto draw_model = [&](const std::string& name, const Vec3i& at, std::int32_t yaw,
                                    const MeshLook& look) -> const Gallery::Model* {
            const Gallery::Model* model = l->gallery->find(name);
            if (model == nullptr) return nullptr;
            const float dx = static_cast<float>(at.x) - eye.x, dz = static_cast<float>(at.z) - eye.z;
            if (!l->camera.is_plan() && dx * dx + dz * dz > 45000.f * 45000.f) return model;
            const double r = length(model->bounds.size()) * 0.5 + length(model->bounds.middle());
            const view::Vec3 middle = to_float(to_double(at)),
                             half{static_cast<float>(r), static_cast<float>(r), static_cast<float>(r)};
            if (view::in_view(scene, middle - half, middle + half))
                model->mesh.draw(scene, Gallery::place(at, yaw), look);
            return model;
        };
        d.placements().each([&](Id id, const Placement& p) {
            const Ref ref{Kind::Placement, id};
            if (!shown(ref)) return;
            const Gallery::Model* model = draw_model(p.object, p.position(), p.yaw(), plain);
            if (model == nullptr) return;
            const bool chosen = l->chosen.things.contains(ref);
            if (chosen || (hovered && *hovered == ref))
                light_up(model->mesh, Gallery::place(p.position(), p.yaw()), chosen ? kChosen : kHovered,
                         chosen ? 0.9f : 0.5f);
        });
        d.starts().each([&](Id id, const Start& s) {
            if (!shown({Kind::Start, id})) return;
            draw_model("BLASTO", s.position, s.yaw, plain);
        });
    }
    // Which way they look, and the places without a body.
    for (const Ref ref : l->chosen.things) {
        if (!d.has(ref)) continue;
        const Vec3d at = to_double(d.position(ref));
        const std::int32_t yaw = ref.kind == Kind::Placement  ? d.placements()[ref.id].yaw()
                                 : ref.kind == Kind::Start    ? d.starts()[ref.id].yaw
                                 : ref.kind == Kind::Waypoint ? d.waypoints()[ref.id].yaw
                                                              : -1;
        if (yaw != -1) {
            const Vec3d way = turn_about(1, yaw * 360.0 / 4096.0) * Vec3d{0, 0, 1}, side{way.z, 0, -way.x};
            const Vec3d tip = at + way * 420.0;
            line(scene, at, tip, kChosen, 1.5f, 1.f, true);
            line(scene, tip, tip - way * 110.0 + side * 70.0, kChosen, 1.5f, 1.f, true);
            line(scene, tip, tip - way * 110.0 - side * 70.0, kChosen, 1.5f, 1.f, true);
        }
        if (setup.ranges && ref.kind == Kind::Placement) {
            const Placement& p = d.placements()[ref.id];
            const Character* c = l->knowledge->character(p.object);
            const std::int32_t given = p.get(fmt::placement_parameter::kActivationRadius);
            ring(scene, at, given != 0 ? given : c != nullptr ? c->active_range : 7000, kRange, 0.8f);
            if (c != nullptr && c->view_range > 0) ring(scene, at, c->view_range, {255, 120, 90}, 0.4f);
        }
    }
    // Moving objects.
    std::set<Id> objects_chosen, object_hovered;
    for (const Ref ref : l->chosen.things)
        if (ref.kind == Kind::Object) objects_chosen.insert(ref.id);
    if (hovered && hovered->kind == Kind::Object) object_hovered.insert(hovered->id);
    if (!objects_chosen.empty() || !object_hovered.empty()) {
        std::set<Id> chosen, lit;
        d.polygons().each([&](Id id, const Polygon& p) {
            if (p.object == kNone) return;
            if (objects_chosen.contains(p.object))
                chosen.insert(id);
            else if (object_hovered.contains(p.object))
                lit.insert(id);
        });
        LevelView::draw_marked(scene, d, chosen, kChosen, 0.28f);
        LevelView::draw_marked(scene, d, lit, kHovered, 0.18f);
        for (const Edge& e : border_of(d, {chosen.begin(), chosen.end()})) {
            const Vec3d o = to_double(d.objects()[e.a.object].position);
            line(scene, to_double(e.a.at) + o, to_double(e.b.at) + o, kChosen, 1.f, 1.f, true);
        }
        if (chosen.size() < 600)
            for (const Id id : chosen) {
                const Polygon& p = d.polygons()[id];
                const Vec3d o = to_double(d.origin_of(p));
                for (std::size_t i = 0; i < 3; ++i)
                    line(scene, to_double(p.at[i]) + o, to_double(p.at[(i + 1) % 3]) + o, kChosen, 0.7f, 0.6f);
            }
    }
    // Paths.
    const auto draw_path = [&](const Vec3d& from, const std::vector<Vec3d>& path, view::Color colour, float opacity) {
        Vec3d last = from;
        for (const Vec3d& at : path) {
            line(scene, last, at, colour, 1.2f, opacity, true);
            last = at;
        }
    };
    if (setup.paths) {
        d.placements().each([&](Id id, const Placement& p) {
            const bool chosen = l->chosen.things.contains({Kind::Placement, id});
            if (!chosen && (!setup.all_paths || !shown({Kind::Placement, id}))) return;
            draw_path(to_double(p.position()), path_of_placement(d, p), kPath, chosen ? 1.f : 0.35f);
        });
        d.objects().each([&](Id id, const Object& o) {
            const bool chosen = objects_chosen.contains(id);
            if (!chosen && !setup.all_paths) return;
            std::vector<Vec3d> path;
            for (const Mark& m : path_of(d, id)) path.push_back(to_double(m.position));
            draw_path(to_double(o.position), path, {255, 150, 220}, chosen ? 1.f : 0.35f);
        });
    }
    // Parts of the geometry.
    if (mode == Mode::Things) return;
    LevelView::draw_marked(scene, d, l->chosen.polygons, kChosen, 0.3f);
    const auto edge = [&](const Edge& e, view::Color colour, float width, float opacity, bool through) {
        const Object* o = e.a.object == kNone ? nullptr : d.objects().find(e.a.object);
        const Vec3d origin = o != nullptr ? to_double(o->position) : Vec3d{};
        line(scene, to_double(e.a.at) + origin, to_double(e.b.at) + origin, colour, width, opacity, through);
    };
    if (l->chosen.polygons.size() < 3000)
        for (const Edge& e : edges_of(d, l->chosen.polygon_list())) edge(e, kChosen, 1.f, 0.9f, false);
    for (const Edge& e : l->chosen.edges) edge(e, kChosen, 1.8f, 1.f, true);
    if (hovered && hovered->kind == Kind::Polygon && d.polygons().has(hovered->id) &&
        !l->chosen.polygons.contains(hovered->id)) {
        std::set<Id> lit{hovered->id};
        if (mode == Mode::Faces && setup.both_halves)
            if (const auto other = other_half(d, hovered->id)) lit.insert(*other);
        if (mode == Mode::Faces) LevelView::draw_marked(scene, d, lit, kHovered, 0.16f);
        for (const Edge& e : edges_of(d, {lit.begin(), lit.end()})) edge(e, kHovered, 0.8f, 0.8f, false);
    }
}

void Editor::draw_overlay(ImDrawList* list) {
    OpenLevel* l = level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    const Camera& c = l->camera;
    list->PushClipRect({view.x, view.y}, {view.x + view.w, view.y + view.h});
    const float radius = style::px(8.5f);
    struct Label {
        ImVec2 at;
        std::string text;
        ImU32 ink;
        double depth;
        bool chosen;
    };
    std::vector<Label> labels;
    const auto mark = [&](Ref ref, const Vec3d& at, Icon icon, ImU32 ink, const std::string& name, bool small) {
        if (!tools_->shows(ref)) return;
        const double depth = c.depth_of(at);
        if (!c.is_plan() && depth > kFarthestMark) return;
        const auto p = c.to_pixel(at, view);
        if (!p || !view.contains(*p)) return;
        const bool chosen = l->chosen.things.contains(ref), lit = hovered && *hovered == ref;
        const float fade = c.is_plan() ? 1.f : static_cast<float>(std::clamp(1.4 - depth / 30000.0, 0.25, 1.0));
        const auto with = [&](ImU32 colour, float alpha) {
            ImVec4 v = ImGui::ColorConvertU32ToFloat4(colour);
            v.w *= alpha;
            return ImGui::ColorConvertFloat4ToU32(v);
        };
        const float r = small ? radius * 0.62f : radius;
        list->AddCircleFilled(
            {p->x, p->y}, r,
            with(chosen ? IM_COL32(255, 176, 48, 255) : IM_COL32(24, 25, 28, 235), chosen ? 1.f : fade));
        list->AddCircle({p->x, p->y}, r, with(lit ? IM_COL32(255, 255, 255, 255) : ink, lit || chosen ? 1.f : fade), 0,
                        style::px(lit ? 2.f : 1.4f));
        if (!small)
            draw_icon(list, {p->x - r * 0.72f, p->y - r * 0.72f}, r * 1.44f, icon,
                      with(chosen ? IM_COL32(24, 25, 28, 255) : ink, chosen ? 1.f : fade));
        if (chosen || lit || (setup.labels && depth < 9000.0))
            labels.push_back({{p->x + r + style::px(4.f), p->y - ImGui::GetTextLineHeight() * 0.5f},
                              name,
                              ink,
                              depth,
                              chosen || lit});
    };
    const auto name_of_placement = [&](const Placement& p) {
        return p.object + (p.script.empty() || p.script == p.object ? "" : "  " + p.script);
    };
    d.placements().each([&](Id id, const Placement& p) {
        const Role role = l->knowledge->role(p.object, p.script);
        const Gallery::Model* model =
            setup.models && setup.look.shading != Shading::Collision ? l->gallery->find(p.object) : nullptr;
        if (model == nullptr) {
            mark({Kind::Placement, id}, to_double(p.position()),
                 role == Role::Babe   ? Icon::Object
                 : role == Role::Item ? Icon::Add
                                      : Icon::Warning,
                 role_ink(role), name_of_placement(p), false);
            return;
        }
        // Its name over its head.
        const Ref ref{Kind::Placement, id};
        if (!tools_->shows(ref)) return;
        const Vec3d top = to_double(p.position()) + Vec3d{0.0, model->bounds.low.y - 60.0, 0.0};
        const double depth = c.depth_of(top);
        const bool chosen = l->chosen.things.contains(ref), lit = hovered && *hovered == ref;
        if (!chosen && !lit && (!setup.labels || depth > 9000.0)) return;
        if (const auto at = c.to_pixel(top, view))
            labels.push_back(
                {{at->x - ImGui::CalcTextSize(p.object.c_str()).x * 0.5f, at->y - ImGui::GetTextLineHeight()},
                 chosen || lit ? name_of_placement(p) : p.object,
                 role_ink(role),
                 depth,
                 chosen || lit});
    });
    d.objects().each([&](Id id, const Object& o) {
        const Bounds b = l->view.bounds_of_object(id);
        const Ref ref{Kind::Object, id};
        if (!b.valid()) return mark(ref, to_double(o.position), Icon::Object, role_ink(Role::Object), o.name, false);
        if (!tools_->shows(ref)) return;
        const Vec3d middle = to_double(o.position) + b.middle();
        const double depth = c.depth_of(middle);
        const bool chosen = l->chosen.things.contains(ref), lit = hovered && *hovered == ref;
        if (!chosen && !lit && (!setup.labels || depth > 9000.0)) return;
        if (const auto at = c.to_pixel(middle, view))
            labels.push_back({{at->x - ImGui::CalcTextSize(o.name.c_str()).x * 0.5f, at->y},
                              o.name + (chosen || lit ? "  " + o.script : ""),
                              role_ink(Role::Object),
                              depth,
                              chosen || lit});
    });
    d.starts().each([&](Id id, const Start& s) {
        mark({Kind::Start, id}, to_double(s.position), Icon::Start, IM_COL32(120, 220, 140, 255),
             tr("editor.start.n", {std::to_string(id + 1)}), false);
    });
    d.waypoints().each([&](Id id, const Waypoint& w) {
        if (w.used())
            mark({Kind::Waypoint, id}, to_double(w.position), Icon::Waypoints, IM_COL32(90, 220, 255, 255),
                 std::to_string(id), true);
    });
    d.marks().each([&](Id id, const Mark& m) {
        mark({Kind::Mark, id}, to_double(m.position), Icon::Measure, IM_COL32(255, 150, 220, 255), std::to_string(id),
             true);
    });
    d.links().each([&](Id id, const Link& k) {
        mark({Kind::Link, id}, to_double(k.position), Icon::Connect, IM_COL32(250, 230, 120, 255),
             tr("editor.link.n", {std::to_string(k.id)}), false);
    });

    // The nearest win where labels meet.
    std::sort(labels.begin(), labels.end(),
              [](const Label& a, const Label& b) { return a.chosen != b.chosen ? a.chosen : a.depth < b.depth; });
    std::vector<ImVec4> taken;
    const float pad = style::px(3.f);
    for (const Label& t : labels) {
        const ImVec2 size = ImGui::CalcTextSize(t.text.c_str());
        const ImVec4 box{t.at.x - pad, t.at.y, t.at.x + size.x + pad, t.at.y + size.y};
        const bool meets = std::any_of(taken.begin(), taken.end(), [&](const ImVec4& o) {
            return box.x < o.z && box.z > o.x && box.y < o.w && box.w > o.y;
        });
        if (meets && !t.chosen) continue;
        taken.push_back(box);
        list->AddRectFilled({box.x, box.y}, {box.z, box.w}, IM_COL32(20, 21, 24, t.chosen ? 235 : 150), style::px(3.f));
        list->AddText(t.at, t.chosen ? IM_COL32(255, 214, 130, 255) : t.ink, t.text.c_str());
    }
    // The chosen corners, and in this mode those one could take.
    if (mode == Mode::Corners) {
        const auto dot_at = [&](const Point& point, ImU32 ink, float r) {
            const Object* o = point.object == kNone ? nullptr : d.objects().find(point.object);
            const auto p = c.to_pixel(to_double(o != nullptr ? point.at + o->position : point.at), view);
            if (p && view.contains(*p)) list->AddRectFilled({p->x - r, p->y - r}, {p->x + r, p->y + r}, ink, 1.f);
        };
        if (hovered && hovered->kind == Kind::Polygon && d.polygons().has(hovered->id))
            for (const Vec3i& v : d.polygons()[hovered->id].at)
                dot_at({d.polygons()[hovered->id].object, v}, IM_COL32(140, 200, 255, 255), style::px(3.f));
        for (const Point& p : l->chosen.points) dot_at(p, IM_COL32(255, 190, 60, 255), style::px(4.f));
    }
    tools_->draw(list);
    list->PopClipRect();
}

}  // namespace blasto::editor
