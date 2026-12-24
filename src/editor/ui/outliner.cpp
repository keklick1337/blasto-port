// The list of everything that stands in the level, and the library of what can be put there.
#include "editor/document/edit_things.h"
#include "editor/ui/tools.h"
#include "editor/ui/workspace.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <tuple>

namespace blasto::editor {
namespace {

constexpr std::array<const char*, 5> kRoles = {"editor.role.enemy", "editor.role.babe", "editor.role.item",
                                               "editor.role.trap", "editor.role.object"};

ImU32 with_alpha(ImU32 colour, unsigned alpha) { return (colour & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT); }

}  // namespace

void Workspace::outliner() {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const Document& d = *l->doc;
    const float room = ImGui::GetFrameHeight() + style::px(4.f);
    ImGui::PushItemWidth(-room);
    if (ImGui::BeginChild("find", {ImGui::GetContentRegionAvail().x - room, ImGui::GetFrameHeight()}))
        style::search("##search", tr("editor.search"), outliner_search_.data(), outliner_search_.size());
    ImGui::EndChild();
    ImGui::PopItemWidth();
    ImGui::SameLine(0.f, style::px(4.f));
    const bool all_shown = std::all_of(e_.setup.roles.begin(), e_.setup.roles.end(), [](bool b) { return b; }) &&
                           std::all_of(e_.setup.shown.begin(), e_.setup.shown.end(), [](bool b) { return b; });
    if (style::icon_button("filter", Icon::Filter, !all_shown, tr("editor.filter"), nullptr, tr("editor.filter.tip")))
        ImGui::OpenPopup("filter");
    if (ImGui::BeginPopup("filter")) {
        for (std::size_t i = 0; i < kRoles.size(); ++i) style::checkbox(tr(kRoles[i]), &e_.setup.roles[i]);
        ImGui::Separator();
        constexpr std::array<std::pair<Kind, const char*>, 4> kKindsShown = {{{Kind::Start, "editor.kinds.start"},
                                                                              {Kind::Waypoint, "editor.kinds.waypoint"},
                                                                              {Kind::Mark, "editor.kinds.mark"},
                                                                              {Kind::Link, "editor.kinds.link"}}};
        for (const auto& [kind, name] : kKindsShown)
            style::checkbox(tr(name), &e_.setup.shown[static_cast<std::size_t>(kind)]);
        ImGui::EndPopup();
    }

    // Everything as groups of rows; the clipper needs them flat.
    struct Row {
        Ref ref;
        std::string text, note;
    };
    struct Group {
        const char* title;
        Icon icon;
        std::vector<Row> rows;
    };
    std::vector<Group> groups;
    const std::string search = outliner_search_.data();
    const auto group = [&](const char* title, Icon icon) -> Group& {
        return groups.emplace_back(Group{title, icon, {}});
    };
    const auto add = [&](Group& g, Ref ref, std::string text, std::string note) {
        if (fits_search(search, text + " " + note + " " + std::to_string(ref.id)))
            g.rows.push_back({ref, std::move(text), std::move(note)});
    };
    groups.reserve(10);
    for (std::size_t r = 0; r < 4; ++r) {
        if (!e_.setup.roles[r]) continue;
        Group& g = group(kRoles[r], r == 0 ? Icon::Warning : r == 1 ? Icon::Object : r == 2 ? Icon::Add : Icon::Event);
        d.placements().each([&](Id id, const Placement& p) {
            if (d.object_of_placement(p) == kNone && l->knowledge->role(p.object, p.script) == static_cast<Role>(r))
                add(g, {Kind::Placement, id}, p.object, p.script);
        });
        std::stable_sort(g.rows.begin(), g.rows.end(), [](const Row& a, const Row& b) { return a.text < b.text; });
    }
    if (e_.setup.roles[4]) {
        Group& g = group(kRoles[4], Icon::Model);
        d.objects().each([&](Id id, const Object& o) { add(g, {Kind::Object, id}, o.name, o.script); });
        // Names that no object of this level has: remains of the original, or made by a script.
        d.placements().each([&](Id id, const Placement& p) {
            if (d.object_of_placement(p) == kNone && l->knowledge->role(p.object, p.script) == Role::Object)
                add(g, {Kind::Placement, id}, p.object, p.script);
        });
        std::stable_sort(g.rows.begin(), g.rows.end(), [](const Row& a, const Row& b) { return a.text < b.text; });
    }
    if (e_.setup.shown[static_cast<std::size_t>(Kind::Start)]) {
        Group& g = group("editor.kinds.start", Icon::Start);
        d.starts().each([&](Id id, const Start& s) {
            if (id == 0 || s.position != Vec3i{})
                add(g, {Kind::Start, id}, tr("editor.start.n", {std::to_string(id + 1)}), "");
        });
    }
    if (e_.setup.shown[static_cast<std::size_t>(Kind::Waypoint)]) {
        Group& g = group("editor.kinds.waypoint", Icon::Waypoints);
        d.waypoints().each([&](Id id, const Waypoint& w) {
            if (w.used()) add(g, {Kind::Waypoint, id}, tr("editor.waypoint.n", {std::to_string(id)}), "");
        });
    }
    if (e_.setup.shown[static_cast<std::size_t>(Kind::Mark)]) {
        Group& g = group("editor.kinds.mark", Icon::Measure);
        d.marks().each(
            [&](Id id, const Mark&) { add(g, {Kind::Mark, id}, tr("editor.mark.n", {std::to_string(id)}), ""); });
    }
    if (e_.setup.shown[static_cast<std::size_t>(Kind::Link)]) {
        Group& g = group("editor.kinds.link", Icon::Connect);
        d.links().each(
            [&](Id id, const Link& k) { add(g, {Kind::Link, id}, tr("editor.link.n", {std::to_string(k.id)}), ""); });
    }

    const bool reveal = outlined_ != l->chosen.things && l->chosen.things.size() == 1;
    outlined_ = l->chosen.things;
    static Ref anchor;
    if (!ImGui::BeginChild("rows")) return ImGui::EndChild();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {style::px(4.f), 0.f});
    ImDrawList* list = ImGui::GetWindowDrawList();
    const float height = ImGui::GetTextLineHeight() + style::px(6.f);
    std::vector<Ref> order;
    for (const Group& g : groups)
        for (const Row& r : g.rows) order.push_back(r.ref);
    for (const Group& g : groups) {
        if (g.rows.empty()) continue;
        const bool holds = reveal && std::any_of(g.rows.begin(), g.rows.end(),
                                                 [&](const Row& r) { return r.ref == *l->chosen.things.begin(); });
        if (holds || !search.empty()) ImGui::SetNextItemOpen(true);
        const bool open = ImGui::TreeNodeEx(g.title,
                                            ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_FramePadding |
                                                ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_AllowOverlap,
                                            "%s", tr(g.title));
        {
            const std::string count = std::to_string(g.rows.size());
            ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(count.c_str()).x - style::px(18.f));
            ImGui::TextDisabled("%s", count.c_str());
        }
        if (!open) continue;
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(g.rows.size()), height);
        if (holds)
            for (std::size_t i = 0; i < g.rows.size(); ++i)
                if (g.rows[i].ref == *l->chosen.things.begin()) clipper.IncludeItemByIndex(static_cast<int>(i));
        while (clipper.Step())
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
                const Row& row = g.rows[static_cast<std::size_t>(i)];
                ImGui::PushID(static_cast<int>(row.ref.kind) * 100000 + row.ref.id);
                const bool chosen = l->chosen.things.contains(row.ref), hidden = l->hidden_things.contains(row.ref);
                const ImVec2 at = ImGui::GetCursorScreenPos();
                const float width = ImGui::GetContentRegionAvail().x, eye = height;
                if (ImGui::Selectable("##row", chosen,
                                      ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick,
                                      {0.f, height})) {
                    const ImGuiIO& io = ImGui::GetIO();
                    if (e_.mode != Mode::Things) e_.set_mode(Mode::Things);
                    if (io.KeyShift && anchor) {
                        const auto a = std::find(order.begin(), order.end(), anchor),
                                   b = std::find(order.begin(), order.end(), row.ref);
                        if (a != order.end() && b != order.end()) {
                            Selection range;
                            range.things.insert(std::min(a, b), std::max(a, b) + 1);
                            e_.choose(range, io.KeyCtrl ? Editor::Pick::Add : Editor::Pick::Replace);
                        }
                    } else {
                        e_.choose(row.ref, io.KeyCtrl ? Editor::Pick::Toggle : Editor::Pick::Replace);
                        anchor = row.ref;
                    }
                    outlined_ = l->chosen.things;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) e_.focus();
                }
                if (ImGui::IsItemHovered()) e_.hovered = row.ref;
                if (holds && chosen) ImGui::SetScrollHereY();
                if (ImGui::BeginPopupContextItem("menu")) {
                    if (!chosen) e_.choose(row.ref);
                    for (const char* id : {"focus", "duplicate", "copy", "drop", "choose_alike", "hide", "delete"}) {
                        const Editor::Action* a = e_.action(id);
                        if (ImGui::MenuItem(tr((std::string("editor.do.") + id).c_str()), chord_name(a->key).c_str(),
                                            false, !a->possible || a->possible()))
                            a->run();
                    }
                    ImGui::EndPopup();
                }
                const float text_y = at.y + (height - ImGui::GetTextLineHeight()) * 0.5f, indent = style::px(20.f);
                list->AddText({at.x + indent, text_y}, hidden ? style::kDisabled : style::kText, row.text.c_str());
                const float note_x =
                    at.x + indent +
                    std::max(ImGui::CalcTextSize(row.text.c_str()).x + style::px(12.f), style::px(84.f));
                const float note_room = at.x + width - eye - note_x;
                if (!row.note.empty() && note_room > style::px(20.f))
                    list->AddText({note_x, text_y}, style::kSecondary, style::shortened(row.note, note_room).c_str());
                if (hidden || ImGui::IsMouseHoveringRect(at, {at.x + width, at.y + height})) {
                    ImGui::SameLine(width - eye);
                    if (style::icon_button("eye", hidden ? Icon::Hidden : Icon::View, false,
                                           tr(hidden ? "editor.show" : "editor.do.hide"), nullptr, nullptr, nullptr,
                                           height)) {
                        if (hidden)
                            l->hidden_things.erase(row.ref);
                        else
                            l->hidden_things.insert(row.ref);
                    }
                }
                ImGui::PopID();
            }
    }
    ImGui::PopStyleVar();
    if (order.empty()) style::empty_state(tr("editor.outliner.nothing"));
    ImGui::EndChild();
}

// ---- the library ----------------------------------------------------------------------------------------------------

void Workspace::library() {
    OpenLevel* l = e_.level();
    if (l == nullptr) return;
    const auto take = [&](Kind kind, const std::string& name) {
        e_.place_what = kind;
        e_.to_place = name;
        e_.place_script.clear();
        e_.tool = Tool::Place;
        e_.set_mode(Mode::Things);
    };
    // Its picture, turning.
    if (!e_.to_place.empty() && e_.place_what == Kind::Placement) {
        const Gallery::Model* model = l->gallery->find(e_.to_place);
        const float w = ImGui::GetContentRegionAvail().x,
                    h = std::min(style::px(150.f), ImGui::GetContentRegionAvail().y * 0.45f);
        auto& renderer = e_.host.renderer();
        constexpr int kWide = 640, kHigh = 320;
        if (!preview_) preview_ = renderer.create_view(kWide, kHigh, 4, "editor library");
        if (model != nullptr && preview_ && h > style::px(40.f)) {
            const Vec3d middle = model->bounds.middle();
            const double size = std::max(length(model->bounds.size()) * 0.5, 50.0);
            Camera eye;
            eye.view_angle = 30.0;
            eye.yaw = std::numbers::pi + e_.now() * 0.7;
            eye.pitch = -0.2;
            eye.pos = middle - eye.forward() * (size / std::tan(eye.view_angle * std::numbers::pi / 360.0) * 1.05);
            view::FrameTime time;
            preview_scene_.begin(time, eye.for_scene(), static_cast<float>(kWide) / kHigh);
            preview_scene_.meshes().fog = sh::mesh3d::Fog::none();
            model->mesh.draw(preview_scene_, Gallery::place({}, 0), {});
            preview_scene_.finish_world();
            renderer.draw_view(preview_, preview_scene_.meshes(), preview_scene_.mesh_camera(),
                               std::array<float, 4>{0.09f, 0.095f, 0.105f, 1.f});
            const float shown = std::min(w, h * kWide / kHigh);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (w - shown) * 0.5f);
            ImGui::Image(static_cast<ImTextureID>(renderer.view_texture(preview_).value),
                         {shown, shown * kHigh / kWide});
        }
        if (const Character* c = l->knowledge->character(e_.to_place)) {
            std::string facts = e_.to_place;
            if (c->health > 0) facts += "   " + tr("editor.library.health", {std::to_string(c->health)});
            if (!c->in_table) facts += "   " + std::string(tr("editor.model_only"));
            style::note("%s", facts.c_str());
        }
    }
    style::search("##search", tr("editor.search"), library_search_.data(), library_search_.size());
    const auto& pieces = l->knowledge->characters();
    if (!ImGui::BeginChild("things")) return ImGui::EndChild();
    ImDrawList* list = ImGui::GetWindowDrawList();
    const std::string search = library_search_.data();
    const auto cell = [&](Kind kind, const std::string& name, const std::string& text, Icon icon, ImU32 ink) {
        const bool on =
            e_.tool == Tool::Place && e_.place_what == kind && (kind != Kind::Placement || e_.to_place == name);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        const float height = ImGui::GetTextLineHeight() + style::px(6.f);
        ImGui::PushID((std::to_string(static_cast<int>(kind)) + name).c_str());
        if (ImGui::Selectable("##thing", on, ImGuiSelectableFlags_AllowDoubleClick, {0.f, height})) take(kind, name);
        ImGui::PopID();
        const float side = ImGui::GetTextLineHeight();
        draw_icon(list, {at.x + style::px(2.f), at.y + style::px(3.f)}, side, icon, ink);
        list->AddText({at.x + side + style::px(8.f), at.y + style::px(3.f)}, style::kText,
                      style::shortened(text, ImGui::GetColumnWidth() - side - style::px(10.f)).c_str());
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {style::px(4.f), style::px(1.f)});
    const int columns = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / style::px(120.f)));
    const auto grid = [&](const char* id, const std::function<void()>& cells) {
        if (ImGui::BeginTable(id, columns, ImGuiTableFlags_SizingStretchSame)) {
            cells();
            ImGui::EndTable();
        }
    };
    if (style::section(tr("editor.library.places"))) {
        grid("places", [&] {
            for (const auto& [kind, key, icon] : {std::tuple{Kind::Start, "editor.kind.start", Icon::Start},
                                                  std::tuple{Kind::Waypoint, "editor.kind.waypoint", Icon::Waypoints},
                                                  std::tuple{Kind::Mark, "editor.kind.mark", Icon::Measure},
                                                  std::tuple{Kind::Link, "editor.kind.link", Icon::Connect}}) {
                if (!fits_search(search, tr(key))) continue;
                ImGui::TableNextColumn();
                cell(kind, "", tr(key), icon, style::kSecondary);
            }
        });
    }
    constexpr std::array<ImU32, 4> kInks = {IM_COL32(240, 100, 90, 255), IM_COL32(255, 140, 210, 255),
                                            IM_COL32(110, 215, 120, 255), IM_COL32(236, 160, 60, 255)};
    for (std::size_t r = 0; r < 5; ++r) {
        // The last group: models that are no enemies.
        std::vector<const Character*> here;
        for (const Character& c : pieces)
            if (fits_search(search, c.name) && l->knowledge->role(c.name, "") == static_cast<Role>(r))
                here.push_back(&c);
        if (here.empty()) continue;
        if (!search.empty()) ImGui::SetNextItemOpen(true);
        if (!style::section(r == 4 ? tr("editor.library.models") : tr(kRoles[r]), r != 4)) continue;
        if (r == 4) style::note("%s", tr("editor.library.models_note"));
        grid(kRoles[r], [&] {
            for (const Character* c : here) {
                ImGui::TableNextColumn();
                cell(Kind::Placement, c->name, c->name,
                     r == 1   ? Icon::Object
                     : r == 2 ? Icon::Add
                     : r == 4 ? Icon::Model
                              : Icon::Warning,
                     r == 4 ? style::kSecondary : with_alpha(kInks[r], 220));
            }
        });
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

}  // namespace blasto::editor
