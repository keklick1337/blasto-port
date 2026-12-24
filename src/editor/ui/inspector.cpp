// The properties of what is chosen. A change of a field that is held is one step (Workspace::gesture()).
#include "editor/document/edit_things.h"
#include "editor/ui/panel_windows.h"
#include "editor/ui/workspace.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace blasto::editor {
namespace {

namespace flag = fmt::polygon_flags;

constexpr std::array<const char*, 16> kSurfaces = {
    "editor.surface.default", "editor.surface.tile",     "editor.surface.rock",     "editor.surface.3",
    "editor.surface.unsafe",  "editor.surface.passable", "editor.surface.crusher",  "editor.surface.lava",
    "editor.surface.8",       "editor.surface.metal",    "editor.surface.conveyor", "editor.surface.waterfall",
    "editor.surface.sand",    "editor.surface.grass",    "editor.surface.none",     "editor.surface.hurts"};

// The value all of them have, nothing when they differ.
template <class List, class F>
auto common(const List& list, F&& value) -> std::optional<std::decay_t<decltype(value(*list.begin()))>> {
    auto it = list.begin();
    const auto first = value(*it);
    for (++it; it != list.end(); ++it)
        if (!(value(*it) == first)) return std::nullopt;
    return first;
}

// A field for a whole number that may be mixed.
bool whole(const char* id, std::int32_t* value, bool mixed, float speed = 1.f, const char* format = "%d") {
    const style::Font mono(style::Face::Mono);
    return ImGui::DragInt(id, value, speed, 0, 0, mixed ? "\xE2\x80\x94" : format);
}

std::string parameter_name(std::size_t n) {
    const ParameterInfo& info = parameter_info(n);
    std::string name = tr((std::string("editor.parameter.") + info.name).c_str());
    if (std::string_view(info.name) == "flag" || std::string_view(info.name) == "unread")
        name += " " + std::to_string(n);
    return name;
}

}  // namespace

void Workspace::inspector() {
    OpenLevel* l = e_.level();
    if (l == nullptr) {
        if (style::empty_state(tr("editor.no_level"), tr("editor.do.open_level"), Icon::Folder))
            show_dialog("open_level");
        return;
    }
    const Selection s = l->chosen;
    if (!s.no_geometry()) return inspect_faces();
    if (s.things.empty()) {
        style::empty_state(tr("editor.inspector.nothing"));
        return;
    }
    std::vector<Id> placements;
    std::vector<Ref> others;
    for (const Ref r : s.things) {
        if (!l->doc->has(r)) continue;
        if (r.kind == Kind::Placement)
            placements.push_back(r.id);
        else
            others.push_back(r);
    }
    if (others.empty() && !placements.empty()) return inspect_placements(placements);
    if (s.things.size() == 1 && !others.empty())
        return others[0].kind == Kind::Object ? inspect_object(others[0].id) : inspect_place(others[0]);
    // Things of several kinds: what they have in common is their place.
    style::note("%s", tr("editor.inspector.several", {std::to_string(s.things.size())}).c_str());
    const Vec3d at = e_.pivot();
    std::array<double, 3> v{at.x, at.y, at.z};
    if (style::vector_row(tr("editor.middle"), v.data(), 3, 4.f, "%.0f")) {
        Document::Edit edit(*l->doc, tr("editor.step.move"), gesture());
        e_.start_transform().apply(*l->doc, {1, 0, 0, 0, 1, 0, 0, 0, 1}, {}, Vec3d{v[0], v[1], v[2]} - at);
    }
}

// ---- things ---------------------------------------------------------------------------------------------------------

// Where the script stands, and the way there.
void Workspace::script_file(const std::string& name) {
    const ScriptName* s = e_.level()->knowledge->script(name);
    if (s == nullptr) return;
    if (style::icon_button("script_file", Icon::Script, false, tr("editor.script.open"), "",
                           tr("editor.script.open.tip"))) {
        e_.panels_->panels().lua.open(s->file);
        show_window(window_of(PanelKind::Lua));
    }
    ImGui::SameLine();
    style::path_text(s->file);
}

void Workspace::inspect_placements(const std::vector<Id>& ids) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    const auto& table = d.placements();
    const auto change = [&](const char* label, const std::function<void(Placement&)>& what) {
        Document::Edit edit(d, tr(label), gesture());
        for (const Id id : ids) what(d.change<Placement>(id));
    };
    const Placement first = table[ids[0]];
    const auto same = [&](auto&& value) { return common(ids, [&](Id id) { return value(table[id]); }).has_value(); };

    // What it is.
    {
        const style::Font strong(style::Face::Strong);
        ImGui::TextUnformatted(ids.size() == 1 ? (first.object + "  #" + std::to_string(ids[0])).c_str()
                                               : tr("editor.inspector.several", {std::to_string(ids.size())}).c_str());
    }
    if (const Character* c = l->knowledge->character(first.object); c != nullptr && ids.size() == 1 && c->health > 0) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("editor.library.health", {std::to_string(c->health)}).c_str());
    }
    style::row(tr("editor.object"), tr("editor.object.tip"));
    std::string object = first.object;
    if (choice_field("object", object, object_choices(), !same([](const Placement& p) { return p.object; })))
        change("editor.step.object", [&](Placement& p) { p.object = object; });
    style::row(tr("editor.script"), tr("editor.script.tip"));
    std::string script = first.script;
    const bool one_script = same([](const Placement& p) { return p.script; });
    if (choice_field("script", script, script_choices(), !one_script, true, tr("editor.script.none")))
        change("editor.step.script", [&](Placement& p) { p.script = script; });
    if (one_script) script_file(first.script);

    if (style::section(tr("editor.section.place"))) {
        std::array<double, 3> at{static_cast<double>(first.position().x), static_cast<double>(first.position().y),
                                 static_cast<double>(first.position().z)};
        const std::array<double, 3> before = at;
        unsigned mixed = 0;
        for (std::size_t i = 0; i < 3; ++i)
            if (!same([i](const Placement& p) { return p.parameters[i]; })) mixed |= 1u << i;
        if (style::vector_row(
                tr("editor.position"), at.data(), 3, 4.f, "%.0f", false, mixed, tr("editor.position.tip"),
                [&] {
                    if (style::icon_button("drop", Icon::Down, false, tr("editor.do.drop"), "End",
                                           tr("editor.do.drop.tip")))
                        e_.drop_to_floor();
                },
                1))
            change("editor.step.move", [&](Placement& p) {
                for (std::size_t i = 0; i < 3; ++i)
                    if (at[i] != before[i]) p.set(i, static_cast<std::int32_t>(std::lround(at[i])));
            });
        double yaw = first.yaw() * 360.0 / 4096.0;
        if (style::number_row(tr("editor.yaw"), &yaw, 1.f, "%.1f\xC2\xB0", tr("editor.yaw.tip"),
                              !same([](const Placement& p) { return p.yaw(); })))
            change("editor.step.turn", [&](Placement& p) { p.set(3, turned_yaw(0, yaw)); });
    }

    // One parameter in the form it has.
    const auto field = [&](std::size_t n, const std::string& name, const char* tip) {
        const ParameterInfo& info = parameter_info(n);
        ImGui::PushID(static_cast<int>(n));
        const bool there = first.has(n),
                   mixed = !same([n](const Placement& p) { return std::pair(p.has(n), p.parameters[n]); });
        const float cross = ImGui::GetFrameHeight() + style::px(4.f);
        style::row(name.c_str(), tip, info.form == ParameterForm::Flag ? 0.f : cross);
        if (info.form == ParameterForm::Flag) {
            bool on = there;
            if (style::checkbox("##on", &on))
                change("editor.step.parameter", [&](Placement& p) { on ? p.set(n, 0) : p.clear(n); });
        } else if (info.form == ParameterForm::Waypoints || info.form == ParameterForm::Actions) {
            const auto packed = static_cast<std::uint32_t>(first.parameters[n]);
            std::array<int, 4> bytes{static_cast<int>(packed & 255), static_cast<int>(packed >> 8 & 255),
                                     static_cast<int>(packed >> 16 & 255), static_cast<int>(packed >> 24)};
            const style::Font mono(style::Face::Mono);
            if (ImGui::DragInt4("##bytes", bytes.data(), 0.1f, 0, 255, mixed ? "\xE2\x80\x94" : "%d")) {
                std::uint32_t value = 0;
                for (std::size_t i = 0; i < 4; ++i)
                    value |= static_cast<std::uint32_t>(std::clamp(bytes[i], 0, 255)) << (8 * i);
                change("editor.step.parameter", [&](Placement& p) { p.set(n, static_cast<std::int32_t>(value)); });
            }
        } else {
            std::int32_t value = first.parameters[n];
            ImGui::PushStyleColor(ImGuiCol_Text, there || mixed ? style::kText : style::kDisabled);
            const char* format = there                                  ? "%d"
                                 : info.form == ParameterForm::Distance ? tr("editor.parameter.usual")
                                                                        : "0";
            if (whole("##value", &value, mixed, info.form == ParameterForm::Distance ? 10.f : 0.2f, format))
                change("editor.step.parameter", [&](Placement& p) { p.set(n, value); });
            ImGui::PopStyleColor();
        }
        if (tip != nullptr) style::item_tip(tip);
        if (info.form != ParameterForm::Flag && there) {
            ImGui::SameLine(0.f, style::px(4.f));
            if (style::icon_button("clear", Icon::Close, false, tr("editor.parameter.clear"), nullptr,
                                   tr("editor.parameter.clear.tip")))
                change("editor.step.parameter", [&](Placement& p) { p.clear(n); });
        }
        ImGui::PopID();
    };
    const auto tip_of = [](std::size_t n) {
        return tr((std::string("editor.parameter.") + parameter_info(n).name + ".tip").c_str());
    };

    std::array<bool, fmt::kPlacementParameters> shown{};
    shown[0] = shown[1] = shown[2] = shown[3] = true;
    const std::vector<ParameterUse> uses = one_script ? uses_of(first.script) : std::vector<ParameterUse>{};
    if (style::section(tr("editor.section.script_values"))) {
        const auto babe = babe_parameter(first.object);
        if (babe) field(*babe, tr("editor.parameter.babe"), tr("editor.parameter.babe.tip")), shown[*babe] = true;
        for (const ParameterUse& u : uses) {
            if (shown[u.number] || (u.number >= 7 && u.number <= 11)) continue;
            shown[u.number] = true;
            const std::string tip = std::string(tip_of(u.number)) + "\n\n" + u.script + ".lua: " + u.line;
            field(u.number, parameter_name(u.number), tip.c_str());
        }
        // What the script does not read and is given all the same.
        for (std::size_t n = 4; n < fmt::kPlacementParameters; ++n) {
            if (shown[n] || (n >= 7 && n <= 11) || (n >= 20 && n != 0)) continue;
            if (std::none_of(ids.begin(), ids.end(), [&](Id id) { return table[id].has(n); })) continue;
            shown[n] = true;
            field(n, parameter_name(n), tip_of(n));
        }
        if (uses.empty() && !babe) style::note("%s", tr("editor.parameter.none_read"));
    }
    if (style::section(tr("editor.section.path"))) {
        for (std::size_t n = 7; n <= 10; ++n) {
            shown[n] = true;
            std::string tip = tip_of(n);
            for (const ParameterUse& u : uses)
                if (u.number == n)
                    tip +=
                        (u.byte < 0 ? "\n\n"
                                    : "\n\n" + std::to_string((n - 7) % 2 * 4 + static_cast<std::size_t>(u.byte) + 1) +
                                          "   ") +
                        u.script + ".lua: " + u.line;
            field(n, parameter_name(n), tip.c_str());
        }
        if (ids.size() == 1) {
            // A click in the picture makes the next one: the quickest way to a path.
            if (style::button(tr("editor.path.add"), {.icon = Icon::Add, .tip = tr("editor.path.add.tip")})) {
                Document::Edit edit(d, tr("editor.step.path"));
                const Id made = free_waypoint(d);
                std::array<std::uint32_t, 2> packed{static_cast<std::uint32_t>(first.get(7)),
                                                    static_cast<std::uint32_t>(first.get(8))};
                std::size_t next = 0;
                while (next < 8 && (packed[next / 4] >> (next % 4 * 8) & 255) != 0) ++next;
                if (made == kNone || next == 8) {
                    e_.toast(tr(made == kNone ? "editor.place.no_waypoint" : "editor.path.full"), ToastKind::Error);
                } else {
                    const Vec3i from =
                        next == 0 ? first.position()
                                  : d.waypoints()[static_cast<Id>(packed[(next - 1) / 4] >> ((next - 1) % 4 * 8) & 255)]
                                        .position;
                    d.change<Waypoint>(made) = {from + Vec3i{std::max(e_.setup.step, 512), 0, 0}, 0};
                    packed[next / 4] |= static_cast<std::uint32_t>(made) << (next % 4 * 8);
                    d.change<Placement>(ids[0]).set(7 + next / 4, static_cast<std::int32_t>(packed[next / 4]));
                    e_.choose({Kind::Waypoint, made});
                    e_.tool = Tool::Move;
                }
            }
        }
    }
    if (style::section(tr("editor.section.appearing"))) {
        for (const std::size_t n :
             {std::size_t{11}, std::size_t{31}, std::size_t{20}, std::size_t{21}, std::size_t{22}}) {
            if (shown[n]) continue;
            shown[n] = true;
            field(n, parameter_name(n), tip_of(n));
            if (n == 11 && first.get(11) != 0) {
                // Whether the group is there from the start.
                const auto& groups = d.environment().visible_groups;
                const bool on =
                    std::find(groups.begin(), groups.end(), static_cast<std::int16_t>(first.get(11))) != groups.end();
                style::note("%s", tr(on ? "editor.group.shown" : "editor.group.hidden"));
            }
        }
    }
    if (style::quiet_section(tr("editor.section.rest"))) {
        style::note("%s", tr("editor.parameter.rest_note"));
        for (std::size_t n = 4; n < fmt::kPlacementParameters; ++n)
            if (!shown[n]) field(n, std::to_string(n) + "  " + parameter_name(n), tip_of(n));
    }
}

void Workspace::inspect_object(Id id) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    const Object o = d.objects()[id];
    std::size_t faces = 0;
    d.polygons().each([&](Id, const Polygon& p) { faces += static_cast<std::size_t>(p.object == id); });
    {
        const style::Font strong(style::Face::Strong);
        ImGui::TextUnformatted(o.name.c_str());
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s", tr("editor.status.faces", {std::to_string(faces)}).c_str());
    std::string name = o.name;
    style::row(tr("editor.name"), tr("editor.object.name_tip"));
    if (text_field("##name", name, 8) && !name.empty()) {
        Document::Edit edit(d, tr("editor.step.name"));
        // The placement that belongs to it goes by the name.
        const Id placement = d.placement_of_object(id);
        d.change<Object>(id).name = name;
        if (placement != kNone) d.change<Placement>(placement).object = name;
    }
    std::string script = o.script;
    style::row(tr("editor.script"), tr("editor.script.tip"));
    if (choice_field("script", script, script_choices(), false, true, tr("editor.script.none"))) {
        Document::Edit edit(d, tr("editor.step.script"));
        d.change<Object>(id).script = script;
    }
    script_file(o.script);
    if (style::section(tr("editor.section.place"))) {
        std::array<double, 3> at{static_cast<double>(o.position.x), static_cast<double>(o.position.y),
                                 static_cast<double>(o.position.z)};
        if (style::vector_row(tr("editor.position"), at.data(), 3, 4.f, "%.0f")) {
            Document::Edit edit(d, tr("editor.step.move"), gesture());
            Selection one;
            one.things.insert({Kind::Object, id});
            Transform(d, one, {.path_goes_along = e_.setup.path_along})
                .apply(d, {1, 0, 0, 0, 1, 0, 0, 0, 1}, {}, Vec3d{at[0], at[1], at[2]} - to_double(o.position));
        }
        int distance = o.activation_distance;
        if (style::integer_row(tr("editor.object.distance"), &distance, 0, 100000, tr("editor.object.distance.tip"))) {
            Document::Edit edit(d, tr("editor.step.parameter"), gesture());
            d.change<Object>(id).activation_distance = distance;
        }
    }
    if (style::section(tr("editor.section.path"))) {
        std::vector<Mark> path = path_of(d, id);
        style::note("%s", tr("editor.object.path_note"));
        int gone = -1;
        for (std::size_t i = 0; i < path.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            const Vec3i way = path[i].position - o.position;
            char text[96];
            std::snprintf(text, sizeof text, "%zu    %+d  %+d  %+d", i, way.x, way.y, way.z);
            const Ref ref{Kind::Mark, o.first_mark + static_cast<Id>(i)};
            if (ImGui::Selectable(text, false, ImGuiSelectableFlags_AllowOverlap,
                                  {ImGui::GetContentRegionAvail().x - ImGui::GetFrameHeight() - style::px(4.f),
                                   ImGui::GetFrameHeight()})) {
                e_.choose(ref);
                e_.tool = Tool::Move;
            }
            ImGui::SameLine(0.f, style::px(4.f));
            if (style::icon_button("remove", Icon::Close, false, tr("editor.path.remove"))) gone = static_cast<int>(i);
            ImGui::PopID();
        }
        bool changed = false;
        if (gone >= 0) path.erase(path.begin() + gone), changed = true;
        if (style::button(tr("editor.path.add"), {.icon = Icon::Add, .tip = tr("editor.object.path_add.tip")})) {
            const Vec3i last = path.empty() ? o.position : path.back().position;
            path.push_back({last + (path.empty() ? Vec3i{} : Vec3i{0, -std::max(e_.setup.step, 256), 0})});
            changed = true;
        }
        if (changed) {
            Document::Edit edit(d, tr("editor.step.path"));
            set_path(d, id, path);
        }
    }
    if (style::section(tr("editor.section.parameters"))) {
        const Id placement = d.placement_of_object(id);
        if (placement == kNone) {
            style::note("%s", tr("editor.object.no_placement"));
            if (style::button(tr("editor.object.make_placement"), {.icon = Icon::Add})) {
                Document::Edit edit(d, tr("editor.step.parameter"));
                placement_for_object(d, id);
            }
        } else if (style::button(tr("editor.object.to_placement"),
                                 {.icon = Icon::Right, .tip = tr("editor.object.to_placement.tip")})) {
            e_.choose({Kind::Placement, placement});
        }
    }
    ImGui::Spacing();
    if (style::button(tr("editor.object.edit_faces"), {.icon = Icon::Face})) {
        Selection faces_of;
        d.polygons().each([&](Id p, const Polygon& polygon) {
            if (polygon.object == id) faces_of.polygons.insert(p);
        });
        e_.set_mode(Mode::Faces);
        e_.choose(faces_of);
    }
    ImGui::SameLine();
    if (style::button(tr("editor.do.to_level"), {.icon = Icon::Merge, .tip = tr("editor.do.to_level.tip")}))
        e_.to_level();
}

void Workspace::inspect_place(Ref ref) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    const char* titles[] = {
        "", "", "editor.kind.start", "editor.kind.waypoint", "editor.kind.mark", "editor.kind.link"};
    {
        const style::Font strong(style::Face::Strong);
        ImGui::Text("%s %d", tr(titles[static_cast<std::size_t>(ref.kind)]),
                    ref.kind == Kind::Start ? ref.id + 1 : ref.id);
    }
    const Vec3i from = d.position(ref);
    std::array<double, 3> at{static_cast<double>(from.x), static_cast<double>(from.y), static_cast<double>(from.z)};
    const auto set = [&](auto&& change) {
        if (ref.kind == Kind::Start)
            change(d.change<Start>(ref.id));
        else if (ref.kind == Kind::Waypoint)
            change(d.change<Waypoint>(ref.id));
        else if (ref.kind == Kind::Mark)
            change(d.change<Mark>(ref.id));
        else
            change(d.change<Link>(ref.id));
    };
    if (style::vector_row(tr("editor.position"), at.data(), 3, 4.f, "%.0f")) {
        Document::Edit edit(d, tr("editor.step.move"), gesture());
        set([&](auto& thing) { thing.position = rounded({at[0], at[1], at[2]}); });
    }
    if (ref.kind == Kind::Start || ref.kind == Kind::Waypoint) {
        double yaw = (ref.kind == Kind::Start ? d.starts()[ref.id].yaw : d.waypoints()[ref.id].yaw) * 360.0 / 4096.0;
        if (style::number_row(tr("editor.yaw"), &yaw, 1.f, "%.1f\xC2\xB0", tr("editor.yaw.tip"))) {
            Document::Edit edit(d, tr("editor.step.turn"), gesture());
            const std::int32_t turned = turned_yaw(0, yaw);
            if (ref.kind == Kind::Start)
                d.change<Start>(ref.id).yaw = turned;
            else
                d.change<Waypoint>(ref.id).yaw = turned;
        }
    }
    if (ref.kind == Kind::Link) {
        int number = d.links()[ref.id].id;
        if (style::integer_row(tr("editor.link.number"), &number, 0, 32767, tr("editor.link.number.tip"))) {
            Document::Edit edit(d, tr("editor.step.parameter"), gesture());
            d.change<Link>(ref.id).id = number;
        }
    }
    const char* notes[] = {"", "", "editor.start.note", "editor.waypoint.note", "editor.mark.note", "editor.link.note"};
    style::note("%s", tr(notes[static_cast<std::size_t>(ref.kind)]));
    // Who uses it.
    if (ref.kind == Kind::Waypoint) {
        bool any = false;
        d.placements().each([&](Id id, const Placement& p) {
            for (std::size_t i = 0; i < 8; ++i)
                if (static_cast<Id>(static_cast<std::uint32_t>(p.get(7 + i / 4)) >> (i % 4 * 8) & 255) == ref.id &&
                    ref.id != 0) {
                    if (!any) ImGui::TextDisabled("%s", tr("editor.used_by"));
                    any = true;
                    ImGui::PushID(id);
                    if (ImGui::Selectable((p.object + "  " + p.script).c_str())) e_.choose({Kind::Placement, id});
                    ImGui::PopID();
                    break;
                }
        });
    }
    if (ref.kind == Kind::Mark)
        d.objects().each([&](Id id, const Object& o) {
            if (ref.id < o.first_mark || ref.id >= o.first_mark + o.mark_count) return;
            ImGui::TextDisabled("%s", tr("editor.used_by"));
            ImGui::PushID(id);
            if (ImGui::Selectable((o.name + "  " + o.script).c_str())) e_.choose({Kind::Object, id});
            ImGui::PopID();
        });
}

// ---- faces ----------------------------------------------------------------------------------------------------------

void Workspace::inspect_faces() {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    const Selection& s = l->chosen;
    Polygons faces = s.polygon_list();
    const Points corners = s.corners(d);
    if (faces.empty()) faces = polygons_with(d, corners);
    {
        const style::Font strong(style::Face::Strong);
        const std::string title = !s.polygons.empty() ? tr("editor.status.faces", {std::to_string(s.polygons.size())})
                                  : !s.edges.empty()  ? tr("editor.status.edges", {std::to_string(s.edges.size())})
                                                      : tr("editor.status.corners", {std::to_string(s.points.size())});
        ImGui::TextUnformatted(title.c_str());
    }
    if (const Bounds b = bounds_of(d, s); b.valid()) {
        const Vec3d size = b.size();
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f x %.0f x %.0f", size.x, size.y, size.z);
    }
    if (style::section(tr("editor.section.place"))) {
        const Vec3d at = e_.pivot();
        std::array<double, 3> v{at.x, at.y, at.z};
        if (style::vector_row(tr(corners.size() == 1 ? "editor.position" : "editor.middle"), v.data(), 3, 4.f,
                              "%.0f")) {
            Document::Edit edit(d, tr("editor.step.move"), gesture());
            e_.step("editor.step.move", {1, 0, 0, 0, 1, 0, 0, 0, 1}, Vec3d{v[0], v[1], v[2]} - at);
        }
    }
    if (faces.empty()) return style::note("%s", tr("editor.faces.none"));

    const auto of = [&](auto&& value) { return common(faces, [&](Id id) { return value(d.polygons()[id]); }); };
    const auto change = [&](const char* label, const std::function<void(Polygon&)>& what) {
        Document::Edit edit(d, tr(label), gesture());
        change_each(d, faces, what);
    };
    const Polygon first = d.polygons()[faces[0]];

    if (style::section(tr("editor.section.picture"))) {
        // Kind: picture, colour only, water, nobody sees it.
        const auto kind = of([](const Polygon& p) {
            return !p.visible ? 3 : p.water() ? 2 : p.type == fmt::PolygonType::TexturedGouraud ? 0 : 1;
        });
        const std::array<style::Segment, 4> kinds = {
            {{tr("editor.face.picture"), Icon::Texture, nullptr, tr("editor.face.picture.tip")},
             {tr("editor.face.colour"), Icon::Paint, nullptr, tr("editor.face.colour.tip")},
             {tr("editor.face.water"), Icon::Weather, nullptr, tr("editor.face.water.tip")},
             {tr("editor.face.hidden"), Icon::Hidden, nullptr, tr("editor.face.hidden.tip")}}};
        if (const int chosen =
                style::choice_row(tr("editor.face.kind"), kinds, kind.value_or(-1), tr("editor.face.kind.tip"), false);
            chosen == 2) {
            e_.faces_to_water();
        } else if (chosen >= 0) {
            Id texture = first.texture;
            Document::Edit edit(d, tr("editor.step.kind"));
            if (texture == kNone && chosen == 0 && !e_.texture.empty())
                if (const auto taken = e_.take_texture(e_.texture)) texture = taken.value();
            change_each(d, faces, [&](Polygon& p) {
                p.visible = chosen != 3;
                if (chosen == 3) return void(p.flags |= flag::kEffectMarker);
                p.type = chosen == 0 ? fmt::PolygonType::TexturedGouraud : fmt::PolygonType::Gouraud;
                if (chosen != 1 && p.texture == kNone) p.texture = texture;
            });
        }
        if (kind != 3) {
            const auto texture = of([](const Polygon& p) { return p.texture; });
            const TextureEntry* t = texture && *texture != kNone ? d.textures().find(*texture) : nullptr;
            style::row(tr("editor.texture"), nullptr);
            const std::string label =
                !texture       ? "\xE2\x80\x94"
                : t != nullptr ? t->name + "   " + std::to_string(t->width()) + " x " + std::to_string(t->height())
                               : tr("editor.texture.no");
            if (style::button((label + "##texture").c_str(),
                              {.tip = tr("editor.texture.choose_tip"), .width = -1.f, .arrow = true})) {
                if (t != nullptr) e_.texture = t->name;
                show_window(Textures);
            }
            bool translucent = first.translucent;
            if (style::check_row(tr("editor.face.translucent"), &translucent, tr("editor.face.translucent.tip")))
                change("editor.step.kind", [&](Polygon& p) { p.translucent = translucent; });
            int layer = first.depth_layer;
            if (style::integer_row(tr("editor.face.layer"), &layer, 0, 15, tr("editor.face.layer.tip")))
                change("editor.step.kind", [&](Polygon& p) { p.depth_layer = static_cast<std::uint8_t>(layer); });
            if (t != nullptr) uv_field(faces);
        }
    }
    if (first.visible && style::section(tr("editor.section.colour"))) {
        style::row(tr("editor.colour"), tr("editor.colour.tip"));
        if (!ImGui::IsAnyItemActive()) colour_ = first.colours[0];
        if (corners.size() == 1) {  // that of the corner
            for (const Id id : faces)
                for (std::size_t i = 0; i < 3; ++i)
                    if (Point{d.polygons()[id].object, d.polygons()[id].at[i]} == *corners.begin() &&
                        !ImGui::IsAnyItemActive())
                        colour_ = d.polygons()[id].colours[i];
        }
        if (colour_field("##colour", colour_.r, colour_.g, colour_.b)) {
            Document::Edit edit(d, tr("editor.step.colour"), gesture());
            if (!s.polygons.empty())
                change_each(d, faces, [&](Polygon& p) { p.colours.fill(colour_); });
            else
                set_colour(d, corners, colour_);
        }
        const auto scaled = [&](double k) {
            change("editor.step.colour", [&](Polygon& p) {
                for (Rgb8& c : p.colours)
                    for (std::uint8_t* v : {&c.r, &c.g, &c.b})
                        *v = static_cast<std::uint8_t>(std::clamp(std::lround(*v * k), 0l, 255l));
            });
        };
        if (style::button(tr("editor.colour.darker"))) scaled(1.0 / 1.15);
        if (style::flow(tr("editor.colour.brighter"))) scaled(1.15);
        if (style::flow(tr("editor.do.light"), {.icon = Icon::Light, .tip = tr("editor.do.light.tip")}))
            e_.run_action("light");
    }
    if (style::section(tr("editor.section.collision"))) {
        bool solid = has_collision(first);
        if (!first.water()) {
            if (style::check_row(tr("editor.collision.on"), &solid, tr("editor.collision.on.tip")))
                change("editor.step.collision", [&](Polygon& p) {
                    if (solid) {
                        p.flags &= static_cast<std::uint16_t>(~flag::kNoCollision);
                        if (p.surface() == fmt::surface::kNoCollision) p.set_surface(0);
                    } else {
                        p.flags |= flag::kNoCollision;
                    }
                });
            const auto surface = of([](const Polygon& p) { return p.surface(); });
            style::row(tr("editor.surface"), tr("editor.surface.tip"));
            if (ImGui::BeginCombo("##surface",
                                  surface ? tr(kSurfaces[static_cast<std::size_t>(*surface)]) : "\xE2\x80\x94")) {
                for (int i = 0; i < 16; ++i) {
                    if (i == 3 || i == 8) continue;  // not on the disc, nothing reads them
                    const view::Color c = surface_colour(i);
                    const ImVec2 at = ImGui::GetCursorScreenPos();
                    const float side = ImGui::GetTextLineHeight();
                    ImGui::PushID(i);
                    if (style::combo_item((std::string("      ") + tr(kSurfaces[static_cast<std::size_t>(i)])).c_str(),
                                          surface == i))
                        change("editor.step.collision", [&](Polygon& p) { p.set_surface(i); });
                    ImGui::PopID();
                    ImGui::GetWindowDrawList()->AddRectFilled({at.x + 2.f, at.y + 2.f},
                                                              {at.x + side - 2.f, at.y + side - 2.f},
                                                              IM_COL32(c.r, c.g, c.b, 255), style::px(2.f));
                }
                ImGui::EndCombo();
            }
        }
        const auto flag_row = [&](const char* name, const char* tip, std::uint16_t bit) {
            bool on = (first.flags & bit) != 0;
            if (style::check_row(tr(name), &on, tr(tip)))
                change("editor.step.collision",
                       [&](Polygon& p) { p.flags = static_cast<std::uint16_t>(on ? p.flags | bit : p.flags & ~bit); });
        };
        flag_row("editor.collision.shots", "editor.collision.shots.tip", flag::kPassesProjectiles);
        flag_row("editor.collision.camera", "editor.collision.camera.tip", flag::kNearCamera);
        flag_row("editor.collision.current", "editor.collision.current.tip", flag::kCurrent);
    }
    if (style::section(tr("editor.section.effect"), first.effect() != 0)) {
        const auto effect = of([](const Polygon& p) { return p.effect(); });
        const auto& names = d.environment().effect_names;
        std::string name = effect && *effect > 0 && static_cast<std::size_t>(*effect) <= names.size()
                               ? names[static_cast<std::size_t>(*effect) - 1]
                               : "";
        std::vector<Choice> choices{{"", tr("editor.effect.none"), style::kSecondary}};
        for (const std::string& n : names)
            if (!n.empty()) choices.push_back({n, tr("editor.effect.here"), 0});
        for (const std::string& n : l->knowledge->effects())
            if (std::find(names.begin(), names.end(), n) == names.end()) choices.push_back({n, "", style::kSecondary});
        style::row(tr("editor.effect"), tr("editor.effect.tip"));
        if (choice_field("effect", name, choices, !effect, true, tr("editor.effect.none"))) {
            Document::Edit edit(d, tr("editor.step.effect"));
            const int number = name.empty() ? 0 : effect_in(d, name);
            if (number == 0 && !name.empty())
                e_.toast(tr("editor.effect.full"), ToastKind::Error);
            else
                change_each(d, faces, [&](Polygon& p) { p.set_effect(number); });
        }
        int instance = first.instance, part = first.part;
        if (name == "ENDLEV") {  // the way to another level: its number and one more
            const LevelTable& table = e_.host.levels();
            style::row(tr("editor.effect.leads_to"), tr("editor.effect.leads_to.tip"));
            const std::string now(table.name(instance - 1));
            if (ImGui::BeginCombo("##leads_to", now.empty() ? tr("editor.effect.nowhere") : now.c_str(),
                                  ImGuiComboFlags_HeightLarge)) {
                for (const open::LevelEntry& level : table.levels()) {
                    if (level.number >= 255 || !style::combo_item(level.name.c_str(), level.number == instance - 1))
                        continue;
                    change("editor.step.effect",
                           [&](Polygon& p) { p.instance = static_cast<std::uint8_t>(level.number + 1); });
                }
                ImGui::EndCombo();
            }
        } else if (style::integer_row(tr("editor.effect.instance"), &instance, 0, 255,
                                      tr("editor.effect.instance.tip")))
            change("editor.step.effect", [&](Polygon& p) { p.instance = static_cast<std::uint8_t>(instance); });
        if (style::integer_row(tr("editor.effect.part"), &part, 0, 255, tr("editor.effect.part.tip")))
            change("editor.step.effect", [&](Polygon& p) { p.part = static_cast<std::uint8_t>(part); });
        bool marker = (first.flags & flag::kEffectMarker) != 0;
        if (!first.visible && style::check_row(tr("editor.effect.marker"), &marker, tr("editor.effect.marker.tip")))
            change("editor.step.effect", [&](Polygon& p) {
                p.flags =
                    static_cast<std::uint16_t>(marker ? p.flags | flag::kEffectMarker : p.flags & ~flag::kEffectMarker);
            });
    }
    if (style::section(tr("editor.section.shape"))) {
        bool begun = false;
        for (const char* id : {"extrude", "duplicate", "flip", "subdivide", "split_edge", "fill", "weld", "merge",
                               "mirror_x", "mirror_y", "mirror_z", "to_object", "delete"}) {
            const Editor::Action* a = e_.action(id);
            if (a->possible && !a->possible()) continue;
            const std::string label = std::string(tr((std::string("editor.do.") + id).c_str())) + "##" + id;
            const std::string key = chord_name(a->key);
            if (style::flow(label.c_str(),
                            {.icon = a->icon,
                             .key = key.empty() ? nullptr : key.c_str(),
                             .tip = tr((std::string("editor.do.") + id + ".tip").c_str())},
                            !begun))
                a->run();
            begun = true;
        }
    }
}

// The picture with the faces drawn on it; dragging moves them over it.
void Workspace::uv_field(const Polygons& faces) {
    OpenLevel* l = e_.level();
    Document& d = *l->doc;
    const Id texture = d.polygons()[faces[0]].texture;
    const TextureEntry* t = d.textures().find(texture);
    if (t == nullptr || t->width() == 0) return;
    const view::Texture picture = l->view.texture(texture);
    const double tw = t->width(), th = t->height();
    const UvBox box = uv_box(d, faces);
    // The whole pictures around them: a planar mapping counts from the level's origin, far from the first picture.
    const double low_u = std::floor(box.low[0] / tw), low_v = std::floor(box.low[1] / th);
    const double high_u = std::max(low_u + 1.0, std::ceil(box.high[0] / tw)),
                 high_v = std::max(low_v + 1.0, std::ceil(box.high[1] / th));
    const double span_u = std::min(high_u - low_u, 8.0), span_v = std::min(high_v - low_v, 8.0);
    const float width = ImGui::GetContentRegionAvail().x, most = style::px(220.f);
    const double k = std::min(width / (span_u * tw), most / (span_v * th));
    const ImVec2 size{static_cast<float>(span_u * tw * k), static_cast<float>(span_v * th * k)};
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - size.x) * 0.5f);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("uv", size);
    style::item_tip(tr("editor.uv.tip"));
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->PushClipRect(at, {at.x + size.x, at.y + size.y}, true);
    list->AddRectFilled(at, {at.x + size.x, at.y + size.y}, style::kField);
    // One quad for each: the picture may not be set to repeat.
    if (picture)
        for (int v = 0; v < static_cast<int>(span_v); ++v)
            for (int u = 0; u < static_cast<int>(span_u); ++u) {
                const ImVec2 a{at.x + static_cast<float>(u * tw * k), at.y + static_cast<float>(v * th * k)};
                const bool own = (u + v) % 2 == 0;
                list->AddImage(static_cast<ImTextureID>(picture.id.value), a,
                               {a.x + static_cast<float>(tw * k), a.y + static_cast<float>(th * k)}, {0, 0}, {1, 1},
                               own ? IM_COL32_WHITE : IM_COL32(205, 205, 205, 255));
            }
    if (faces.size() < 2000)
        for (const Id id : faces) {
            const Polygon& p = d.polygons()[id];
            if (p.texture != texture) continue;
            std::array<ImVec2, 3> c;
            for (std::size_t i = 0; i < 3; ++i)
                c[i] = {at.x + static_cast<float>((p.uv[i].u - low_u * tw) * k),
                        at.y + static_cast<float>((p.uv[i].v - low_v * th) * k)};
            list->AddTriangleFilled(c[0], c[1], c[2], IM_COL32(255, 176, 48, 40));
            list->AddTriangle(c[0], c[1], c[2], IM_COL32(255, 190, 70, 230), 1.2f);
        }
    list->PopClipRect();
    if (ImGui::IsItemActivated()) uv_move_ = {0.0, 0.0};
    if (ImGui::IsItemActive()) {
        // Whole texels; what is left of a pixel waits for the next.
        uv_move_[0] += ImGui::GetIO().MouseDelta.x / k, uv_move_[1] += ImGui::GetIO().MouseDelta.y / k;
        const TexelD by{std::trunc(uv_move_[0]), std::trunc(uv_move_[1])};
        if (by[0] != 0.0 || by[1] != 0.0) {
            uv_move_[0] -= by[0], uv_move_[1] -= by[1];
            Document::Edit edit(d, tr("editor.step.uv"), gesture());
            uv_transform(d, faces, by, 0.0, {1.0, 1.0});
        }
    }
    const auto action = [&](const char* id, bool first) {
        const Editor::Action* a = e_.action(id);
        if (!first) ImGui::SameLine(0.f, style::px(2.f));
        if (style::icon_button(id, a->icon, false, tr((std::string("editor.do.") + id).c_str()), nullptr,
                               tr((std::string("editor.do.") + id + ".tip").c_str())))
            a->run();
    };
    bool first = true;
    for (const char* id : {"uv_flat", "uv_fit", "uv_continue", "uv_turn", "uv_mirror_u", "uv_mirror_v"})
        action(id, first), first = false;
    ImGui::SameLine(0.f, style::px(8.f));
    ImGui::SetNextItemWidth(style::px(90.f));
    double density = texel_density(d.polygons()[faces[0]]) * 64.0;
    const double before = density;
    if (ImGui::InputDouble("##density", &density, 0.0, 0.0, "%.1f", ImGuiInputTextFlags_EnterReturnsTrue) &&
        density > 0.01 && before > 0.0) {
        Document::Edit edit(d, tr("editor.step.uv"));
        uv_transform(d, faces, {0, 0}, 0.0, {density / before, density / before});
        e_.setup.texels = density / 64.0;
    }
    style::item_tip(tr("editor.uv.density.tip"));
}

}  // namespace blasto::editor
