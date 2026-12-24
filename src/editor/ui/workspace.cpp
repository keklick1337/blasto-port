#include "editor/ui/workspace.h"

#include "editor/ui/panel_windows.h"
#include "editor/ui/tools.h"
#include "render/frame/renderer.h"

#include <imgui_internal.h>

#include <algorithm>
#include <cstdio>

namespace blasto::editor {
namespace {

constexpr std::array<const char*, Workspace::kOwn> kTitles = {
    "editor.window.outliner", "editor.window.inspector", "editor.window.library", "editor.window.textures",
    "editor.window.level",    "editor.window.problems",  "editor.window.history"};

PanelKind panel_of(int window) { return static_cast<PanelKind>(window - Workspace::kOwn); }

const char* name_of(int window) {
    if (window >= Workspace::kOwn)
        return panel_of(window) == PanelKind::Textures ? tr("editor.window.texture_files")
                                                       : Panels::title(panel_of(window));
    return tr(kTitles[static_cast<std::size_t>(window)]);
}

std::string title_of(int window) {
    return std::string(name_of(window)) + "###" + Workspace::kIds[static_cast<std::size_t>(window)];
}

std::string text_key(const char* id, const char* end = "") { return std::string("editor.do.") + id + end; }

}  // namespace

Workspace::~Workspace() {
    if (preview_) e_.host.renderer().destroy_view(preview_);
}

void Workspace::draw() {
    if (const ImGuiID active = ImGui::GetActiveID(); active != last_active_) {
        last_active_ = active;
        ++gesture_;
    }
    frame_seconds_ = e_.frame_seconds_;
    if (choices_of_ != e_.level()) choices_of_ = nullptr;
    menus();
    toolbar();
    status_bar();
    dock();
    ImGuiIO& io = ImGui::GetIO();
    const bool hovered = !io.WantCaptureMouse && e_.view.contains({io.MousePos.x, io.MousePos.y});
    e_.tools_->update(frame_seconds_, hovered || e_.flying_);
    e_.draw_overlay(ImGui::GetBackgroundDrawList());
    windows();
    dialogs();
    draw_toasts(e_.toasts, static_cast<std::uint32_t>(e_.now() * 1000.0), {e_.view.x, e_.view.y},
                {e_.view.w, e_.view.h});
}

// ---- bars -----------------------------------------------------------------------------------------------------------

void Workspace::menu_items(const char* menu) {
    std::string_view last;
    for (const Editor::Action& a : e_.actions()) {
        if (std::string_view(a.menu) != menu) continue;
        const std::string_view id = a.id;
        // A line between groups that differ in kind.
        const auto group = [](std::string_view name) { return name.substr(0, name.find('_')); };
        if (!last.empty() && group(last) != group(id) &&
            (id == "play" || id == "leave" || id == "mod" || id == "cut" || id == "choose_alike" ||
             id == "show_picture" || id == "lines" || id == "view_free" || id == "uv_flat" || id == "mirror_x" ||
             id == "to_object" || id == "help" || id == "grid"))
            ImGui::Separator();
        last = id;
        const bool possible = !a.possible || a.possible();
        if (ImGui::MenuItem(tr(text_key(a.id).c_str()), chord_name(a.key).c_str(), a.on && a.on(), possible)) a.run();
        if (possible && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
            style::item_tip(tr(text_key(a.id, ".tip").c_str()));
    }
}

void Workspace::menus() {
    if (!ImGui::BeginMainMenuBar()) return;
    for (const char* menu : {"file", "edit", "choose", "view", "things", "geometry", "snap", "window"}) {
        if (!ImGui::BeginMenu(tr((std::string("editor.menu.") + menu).c_str()))) continue;
        if (std::string_view(menu) == "window") {
            for (int i = 0; i < kWindows; ++i) {
                if (i == kOwn) ImGui::Separator();
                if (ImGui::MenuItem(name_of(i), nullptr, &open_[static_cast<std::size_t>(i)]) &&
                    open_[static_cast<std::size_t>(i)])
                    to_front_ = i;
            }
            ImGui::Separator();
        }
        menu_items(menu);
        ImGui::EndMenu();
    }
    // At the right: the mod that takes what is saved.
    const std::string mod = e_.mod().id.empty() ? tr("editor.mod.choose") : tr("editor.mod.current", {e_.mod().name});
    const float width = style::button_width(mod.c_str(), {.weight = style::Weight::Quiet, .icon = Icon::Layers});
    ImGui::SameLine(ImGui::GetWindowWidth() - width - style::px(8.f));
    if (style::button((mod + "##mod").c_str(), {.weight = style::Weight::Quiet,
                                                .icon = Icon::Layers,
                                                .tip = tr("editor.mod.tip"),
                                                .ink = e_.mod().id.empty() ? style::kWarning : 0u}))
        show_dialog("mod");
    ImGui::EndMainMenuBar();
}

void Workspace::action_button(const char* id, bool divider) {
    const Editor::Action* a = e_.action(id);
    if (a == nullptr) return;
    if (divider) style::bar_divider();
    const bool possible = !a->possible || a->possible();
    if (style::icon_button(id, a->icon, a->on && a->on(), tr(text_key(id).c_str()), chord_name(a->key).c_str(),
                           tr(text_key(id, ".tip").c_str()), possible ? nullptr : tr("editor.not_now"),
                           style::px(28.f)))
        a->run();
    ImGui::SameLine(0.f, style::px(2.f));
}

void Workspace::toolbar() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {style::px(8.f), style::px(5.f)});
    const float height = style::px(28.f) + style::px(10.f);
    const bool shown = ImGui::BeginViewportSideBar(
        "##toolbar", ImGui::GetMainViewport(), ImGuiDir_Up, height,
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    if (shown) {
        for (const char* id : {"save", "undo", "redo"}) action_button(id);
        style::bar_divider();
        for (const char* id : {"things", "corners", "edges", "faces"}) action_button(id);
        style::bar_divider();
        for (const char* id : {"select", "move", "rotate", "scale", "place", "shape", "paint"}) action_button(id);
        if (e_.tool == Tool::Shape) {
            constexpr std::array<const char*, 7> kShapes = {"plane", "wall",   "box",     "room",
                                                            "ramp",  "stairs", "cylinder"};
            ImGui::SetNextItemWidth(style::px(120.f));
            const auto shape_name = [&](std::size_t i) {
                return tr((std::string("editor.shape.") + kShapes[i]).c_str());
            };
            if (ImGui::BeginCombo("##shape", shape_name(static_cast<std::size_t>(e_.shape)))) {
                for (std::size_t i = 0; i < kShapes.size(); ++i)
                    if (style::combo_item(shape_name(i), static_cast<std::size_t>(e_.shape) == i))
                        e_.shape = static_cast<ShapeKind>(i);
                ImGui::EndCombo();
            }
            style::item_tip(tr("editor.shape.tip"));
            ImGui::SameLine(0.f, style::px(6.f));
            const auto number = [&](const char* id, int* value, int low, int high, const char* tip) {
                ImGui::SetNextItemWidth(style::px(60.f));
                ImGui::DragInt(id, value, 0.2f, low, high);
                style::item_tip(tip);
                ImGui::SameLine(0.f, style::px(6.f));
            };
            if (e_.shape == ShapeKind::Cylinder)
                number("##sides", &e_.setup.shape_sides, 3, 64, tr("editor.shape.sides"));
            if (e_.shape == ShapeKind::Stairs)
                number("##steps", &e_.setup.shape_steps, 1, 100, tr("editor.shape.steps"));
        }
        if (e_.tool == Tool::Place) {
            const std::string what = e_.place_what == Kind::Placement
                                         ? (e_.to_place.empty() ? tr("editor.place.nothing") : e_.to_place)
                                         : tr(e_.place_what == Kind::Waypoint ? "editor.kind.waypoint"
                                              : e_.place_what == Kind::Mark   ? "editor.kind.mark"
                                              : e_.place_what == Kind::Link   ? "editor.kind.link"
                                                                              : "editor.kind.start");
            if (style::button((what + "##what").c_str(), {.tip = tr("editor.place.tip"), .arrow = true}))
                show_window(Library);
            ImGui::SameLine(0.f, style::px(6.f));
        }
        if (e_.tool == Tool::Paint) {
            if (style::button(
                    ((e_.texture.empty() ? std::string(tr("editor.texture.choose")) : e_.texture) + "##texture")
                        .c_str(),
                    {.tip = tr("editor.texture.tip"), .arrow = true}))
                show_window(Textures);
            ImGui::SameLine(0.f, style::px(6.f));
        }
        action_button("snap", true);
        action_button("snap_grid");
        action_button("snap_corner");
        ImGui::SetNextItemWidth(style::px(74.f));
        if (ImGui::BeginCombo("##step", std::to_string(e_.setup.step).c_str())) {
            for (int s = 1; s <= 4096; s *= 2)
                if (style::combo_item(std::to_string(s).c_str(), s == e_.setup.step)) e_.setup.step = s;
            ImGui::EndCombo();
        }
        style::item_tip(tr("editor.step.tip"));
        ImGui::SameLine(0.f, style::px(4.f));
        ImGui::SetNextItemWidth(style::px(74.f));
        char angle[16];
        std::snprintf(angle, sizeof angle, "%g\xC2\xB0", e_.setup.angle);
        if (ImGui::BeginCombo("##angle", angle)) {
            for (const double a : {1.0, 5.0, 10.0, 15.0, 22.5, 30.0, 45.0, 90.0}) {
                std::snprintf(angle, sizeof angle, "%g\xC2\xB0", a);
                if (style::combo_item(angle, a == e_.setup.angle)) e_.setup.angle = a;
            }
            ImGui::EndCombo();
        }
        style::item_tip(tr("editor.angle.tip"));
        ImGui::SameLine(0.f, style::px(2.f));
        for (const char* id : {"show_picture", "show_light", "show_collision"})
            action_button(id, std::string_view(id) == "show_picture");
        for (const char* id : {"lines", "hidden", "sky", "fog", "models", "labels", "ranges", "paths", "grid"})
            action_button(id, std::string_view(id) == "lines");
        style::bar_divider();
        if (style::button((std::string(tr("editor.do.play")) + "##play").c_str(),
                          {.weight = style::Weight::Primary,
                           .icon = Icon::Play,
                           .key = "F5",
                           .tip = tr("editor.do.play.tip"),
                           .blocked = e_.level() ? nullptr : tr("editor.no_level")}))
            e_.play(true);
    }
    ImGui::End();
    level_tabs();
}

void Workspace::level_tabs() {
    if (e_.levels().empty()) return;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {style::px(6.f), style::px(2.f)});
    const bool shown = ImGui::BeginViewportSideBar("##levels", ImGui::GetMainViewport(), ImGuiDir_Up,
                                                   ImGui::GetFrameHeight() + style::px(4.f),
                                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    if (shown &&
        ImGui::BeginTabBar("levels", ImGuiTabBarFlags_AutoSelectNewTabs | ImGuiTabBarFlags_FittingPolicyScroll)) {
        static std::size_t selected = ~std::size_t{0};
        int close = -1;
        for (std::size_t i = 0; i < e_.levels().size(); ++i) {
            const OpenLevel& l = *e_.levels()[i];
            bool keep = true;
            ImGuiTabItemFlags flags = l.doc->dirty() || l.new_level ? ImGuiTabItemFlags_UnsavedDocument : 0;
            if (i == e_.current() && selected != i) flags |= ImGuiTabItemFlags_SetSelected;
            if (ImGui::BeginTabItem((l.doc->name() + "##" + l.doc->name()).c_str(), &keep, flags)) {
                if (selected == i || selected != e_.current()) {
                }
                if (i != e_.current() && selected == e_.current()) e_.show(i);
                ImGui::EndTabItem();
            }
            if (!keep) close = static_cast<int>(i);
        }
        selected = e_.current();
        if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing | ImGuiTabItemFlags_NoTooltip))
            show_dialog("open_level");
        ImGui::EndTabBar();
        if (close >= 0) e_.close_level(static_cast<std::size_t>(close));
    }
    ImGui::End();
}

void Workspace::status_bar() {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {style::px(8.f), style::px(3.f)});
    const bool shown = ImGui::BeginViewportSideBar("##status", ImGui::GetMainViewport(), ImGuiDir_Down,
                                                   ImGui::GetTextLineHeight() + style::px(8.f),
                                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    if (shown) {
        const char* hint = "editor.hint.select";
        if (e_.flying_)
            hint = "editor.hint.fly";
        else if (e_.tool == Tool::Place)
            hint = "editor.hint.place";
        else if (e_.tool == Tool::Shape)
            hint = "editor.hint.shape";
        else if (e_.tool == Tool::Paint)
            hint = "editor.hint.paint";
        else if (e_.tool == Tool::Move && e_.mode != Mode::Things)
            hint = "editor.hint.move_parts";
        else if (e_.tool == Tool::Move)
            hint = "editor.hint.move";
        else if (e_.tool == Tool::Rotate)
            hint = "editor.hint.rotate";
        else if (e_.tool == Tool::Scale)
            hint = "editor.hint.scale";
        std::string right;
        if (const OpenLevel* l = e_.level()) {
            char text[160];
            if (e_.pointer) {
                std::snprintf(text, sizeof text, "%.0f  %.0f  %.0f     ", e_.pointer->x, e_.pointer->y, e_.pointer->z);
                right += text;
            }
            const Selection& s = l->chosen;
            if (!s.things.empty()) right += tr("editor.status.things", {std::to_string(s.things.size())}) + "     ";
            if (!s.polygons.empty()) right += tr("editor.status.faces", {std::to_string(s.polygons.size())}) + "     ";
            if (!s.edges.empty()) right += tr("editor.status.edges", {std::to_string(s.edges.size())}) + "     ";
            if (!s.points.empty()) right += tr("editor.status.corners", {std::to_string(s.points.size())}) + "     ";
            right += tr("editor.status.level",
                        {std::to_string(l->doc->polygons().count()), std::to_string(l->doc->placements().count())}) +
                     "     ";
        }
        char fps[32];
        std::snprintf(fps, sizeof fps, "%.0f fps", static_cast<double>(ImGui::GetIO().Framerate));
        right += fps;
        const float width = ImGui::CalcTextSize(right.c_str()).x, whole = ImGui::GetContentRegionAvail().x;
        ImGui::PushStyleColor(ImGuiCol_Text, style::kSecondary);
        ImGui::TextUnformatted(style::shortened(tr(hint), whole - width - style::px(20.f)).c_str());
        ImGui::SameLine(whole - width + style::px(8.f));
        ImGui::TextUnformatted(right.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::End();
}

// ---- the dock -------------------------------------------------------------------------------------------------------

void Workspace::dock() {
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    dock_id_ = ImGui::DockSpaceOverViewport(
        ImGui::GetID("workspace"), screen,
        ImGuiDockNodeFlags_PassthruCentralNode | ImGuiDockNodeFlags_NoDockingOverCentralNode);
    if (!laid_out_ && !e_.setup.layout.empty() && !lay_out_) {
        laid_out_ = true;
        ImGui::LoadIniSettingsFromMemory(e_.setup.layout.c_str(), e_.setup.layout.size());
    }
    const ImGuiDockNode* root = ImGui::DockBuilderGetNode(dock_id_);
    if (lay_out_ || (!laid_out_ && (root == nullptr || root->IsLeafNode()))) {
        lay_out_ = false;
        laid_out_ = true;
        show_own_windows();
        ImGui::DockBuilderRemoveNode(dock_id_);
        ImGui::DockBuilderAddNode(dock_id_, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace) |
                                                ImGuiDockNodeFlags_PassthruCentralNode |
                                                ImGuiDockNodeFlags_NoDockingOverCentralNode);
        ImGui::DockBuilderSetNodeSize(dock_id_, screen->WorkSize);
        ImGuiID middle = dock_id_, left = 0, right = 0, bottom = 0, left_low = 0;
        const float w = std::max(screen->WorkSize.x, 1.f), h = std::max(screen->WorkSize.y, 1.f);
        left = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Left, std::clamp(style::px(290.f) / w, 0.1f, 0.3f), nullptr,
                                           &middle);
        right = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Right,
                                            std::clamp(style::px(350.f) / (w - style::px(290.f)), 0.1f, 0.35f), nullptr,
                                            &middle);
        bottom = ImGui::DockBuilderSplitNode(middle, ImGuiDir_Down, std::clamp(style::px(190.f) / h, 0.1f, 0.4f),
                                             nullptr, &middle);
        left_low = ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.42f, nullptr, &left);
        const auto put = [](int window, ImGuiID node) { ImGui::DockBuilderDockWindow(title_of(window).c_str(), node); };
        put(Outliner, left), put(Library, left_low);
        put(Inspector, right), put(Level, right);
        put(Textures, bottom), put(Problems, bottom), put(History, bottom);
        ImGui::DockBuilderFinish(dock_id_);
        to_front_ = Inspector;
        front_from_ = ImGui::GetFrameCount() + 2;  // when all tabs are there
    }
    laid_out_ = true;
    if (const ImGuiDockNode* node = ImGui::DockBuilderGetCentralNode(dock_id_))
        e_.view = {node->Pos.x, node->Pos.y, node->Size.x, node->Size.y};
    if (ImGui::GetIO().WantSaveIniSettings) {
        std::size_t size = 0;
        const char* text = ImGui::SaveIniSettingsToMemory(&size);
        e_.setup.layout.assign(text, size);
        ImGui::GetIO().WantSaveIniSettings = false;
    }
}

void Workspace::windows() {
    const auto window = [&](int which, void (Workspace::*content)()) {
        bool& open = open_[static_cast<std::size_t>(which)];
        if (!open) return;
        const bool first = which == Textures && ImGui::GetFrameCount() <= front_from_;
        if (to_front_ == which || first) ImGui::SetNextWindowFocus();
        ImGui::SetNextWindowSize({style::px(340.f), style::px(420.f)}, ImGuiCond_FirstUseEver);
        std::string title = title_of(which);
        if (ImGui::Begin(title.c_str(), &open)) (this->*content)();
        ImGui::End();
        if (to_front_ == which && ImGui::GetFrameCount() > front_from_) to_front_ = -1;
    };
    window(Outliner, &Workspace::outliner);
    window(Library, &Workspace::library);
    window(Inspector, &Workspace::inspector);
    window(Level, &Workspace::level_window);
    window(Textures, &Workspace::textures);
    window(Problems, &Workspace::problems);
    window(History, &Workspace::history);
    panel_focused_ = false;
    for (int which = kOwn; which < kWindows; ++which) {
        bool& open = open_[static_cast<std::size_t>(which)];
        if (!open) continue;
        // In the middle of the picture, until they are docked somewhere.
        const float step = style::px(26.f) * static_cast<float>(which - kOwn);
        ImGui::SetNextWindowSize({std::clamp(e_.view.w * 0.86f, style::px(520.f), style::px(1080.f)),
                                  std::clamp(e_.view.h * 0.82f, style::px(320.f), style::px(760.f))},
                                 ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos({e_.view.x + style::px(24.f) + step, e_.view.y + style::px(16.f) + step},
                                ImGuiCond_FirstUseEver);
        if (to_front_ == which) ImGui::SetNextWindowFocus();
        if (ImGui::Begin(title_of(which).c_str(), &open)) e_.panels_->panels().draw(panel_of(which));
        panel_focused_ |= ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        ImGui::End();
        if (to_front_ == which) to_front_ = -1;
    }
    e_.panels_->update(frame_seconds_);
}

// ---- lists for the fields -------------------------------------------------------------------------------------------

const std::vector<Choice>& Workspace::object_choices() {
    if (choices_of_ != e_.level()) (void)script_choices();
    return objects_;
}

const std::vector<Choice>& Workspace::script_choices() {
    const OpenLevel* l = e_.level();
    if (choices_of_ == l) return scripts_;
    choices_of_ = l;
    objects_.clear(), scripts_.clear(), uses_.clear();
    if (l == nullptr) return scripts_;
    for (const Character& c : l->knowledge->characters())
        objects_.push_back({c.name, c.in_table ? "" : tr("editor.model_only"), c.in_table ? 0u : style::kSecondary});
    scripts_.push_back({"", tr("editor.script.none"), style::kSecondary});
    for (const ScriptName& s : l->knowledge->scripts()) scripts_.push_back({s.name, s.module + "/" + s.item, 0u});
    return scripts_;
}

const std::vector<ParameterUse>& Workspace::uses_of(const std::string& script) {
    const auto it = uses_.find(script);
    if (it != uses_.end()) return it->second;
    const Knowledge& known = *e_.level()->knowledge;
    return uses_
        .emplace(script, parameters_read_by(script, [&](const std::string& name) { return known.script_text(name); }))
        .first->second;
}

// ---- problems and steps ---------------------------------------------------------------------------------------------

void Workspace::problems() {
    if (e_.level() == nullptr) return;
    const auto& list = e_.problems();
    if (list.empty()) {
        style::empty_state(tr("editor.problems.none"));
        return;
    }
    if (ImGui::BeginTable("problems", 3,
                          ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn("weight", ImGuiTableColumnFlags_WidthFixed, style::px(20.f));
        ImGui::TableSetupColumn("text", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("count", ImGuiTableColumnFlags_WidthFixed, style::px(60.f));
        for (std::size_t i = 0; i < list.size(); ++i) {
            const Problem& p = list[i];
            ImGui::PushID(static_cast<int>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            const ImU32 ink = p.weight == Problem::Weight::Error     ? style::kDanger
                              : p.weight == Problem::Weight::Warning ? style::kWarning
                                                                     : style::kSecondary;
            const ImVec2 at = ImGui::GetCursorScreenPos();
            draw_icon(ImGui::GetWindowDrawList(), at, ImGui::GetTextLineHeight(),
                      p.weight == Problem::Weight::Note ? Icon::Help : Icon::Warning, ink);
            ImGui::TableNextColumn();
            const std::string text = e_.text_of(p);
            if (ImGui::Selectable(text.c_str(), false, ImGuiSelectableFlags_SpanAllColumns)) e_.go_to(p);
            ImGui::TableNextColumn();
            if (p.things.size() > 1) ImGui::TextDisabled("%zu", p.things.size());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
}

void Workspace::history() {
    const Document* d = e_.doc();
    if (d == nullptr) return;
    const auto labels = d->undo_labels();
    if (labels.empty() && !d->can_redo()) {
        style::empty_state(tr("editor.history.none"));
        return;
    }
    if (d->can_redo() && ImGui::Selectable((std::string(tr("editor.do.redo")) + ": " + d->redo_label()).c_str()))
        (void)e_.redo();
    for (std::size_t i = 0; i < labels.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::Selectable(labels[i].c_str(), i == 0)) (void)e_.undo(static_cast<int>(i));
        style::item_tip(tr("editor.history.tip"));
        ImGui::PopID();
    }
}

}  // namespace blasto::editor
