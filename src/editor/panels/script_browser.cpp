#include "editor/panels/script_browser.h"

#include "editor/style/style.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace blasto::editor {

namespace {

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string place_of(const ScriptInfo& s) {
    return s.module.empty() ? std::string(tr("panels.scripts.by_hand")) : s.module + " / " + s.item;
}

const char* kind_tip(const std::string& kind) {
    if (kind == "OBJ") return tr("panels.scripts.kind.obj");
    if (kind == "LEVEL") return tr("panels.scripts.kind.level");
    if (kind == "GLOBAL") return tr("panels.scripts.kind.global");
    if (kind == "TAGGED") return tr("panels.scripts.kind.tagged");
    if (kind == "COMMON") return tr("panels.scripts.kind.common");
    return "";
}

}  // namespace

void ScriptBrowser::refresh() {
    searched_.clear();
    hits_.clear();
    uses_.clear();
    uses_known_ = false;
}

const ScriptInfo* ScriptBrowser::chosen() {
    if (chosen_name_.empty()) return nullptr;
    for (const ScriptInfo& s : library_.scripts().all())
        if (s.path == chosen_path_ && s.name == chosen_name_) return &s;
    return nullptr;
}

void ScriptBrowser::choose(const ScriptInfo& script) {
    if (script.path == chosen_path_ && script.name == chosen_name_) return;
    chosen_path_ = script.path;
    chosen_name_ = script.name;
    uses_.clear();
    uses_known_ = false;
}

bool ScriptBrowser::show(std::string_view what) {
    const ScriptInfo* s = library_.scripts().by_path(what);
    if (s == nullptr) s = library_.scripts().find(what);
    if (s == nullptr) return false;
    choose(*s);
    search_[0] = '\0';
    scroll_ = true;
    return true;
}

void ScriptBrowser::row(const ScriptInfo& s, bool with_place) {
    ImGui::PushID(&s);
    const bool here = s.path == chosen_path_ && s.name == chosen_name_;
    const float left = ImGui::GetCursorPosX(), name_width = ImGui::CalcTextSize("MMMMMMMM").x;
    if (ImGui::Selectable("##row", here, ImGuiSelectableFlags_AllowDoubleClick)) {
        choose(s);
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && on_open) on_open(s.path, 0);
    }
    if (here && scroll_) {
        ImGui::SetScrollHereY();
        scroll_ = false;
    }
    if (ImGui::IsItemHovered()) style::item_tip(s.path.c_str());
    ImGui::SameLine(left);
    ImGui::TextUnformatted(s.name.c_str());
    ImGui::SameLine(left + name_width + style::px(8));
    ImGui::TextColored(style::vec(style::kSecondary), "%s", s.kind.c_str());
    if (with_place) {
        ImGui::SameLine(left + name_width + style::px(8) + ImGui::CalcTextSize("GLOBAL ").x + style::px(4));
        ImGui::TextColored(style::vec(style::kDisabled), "%s", place_of(s).c_str());
    }
    ImGui::PopID();
}

void ScriptBrowser::draw_tree() {
    const auto& all = library_.scripts().all();
    if (group_ == Group::Level) {
        for (const std::string& level : library_.levels()) {
            if (level == host_.level()) ImGui::SetNextItemOpen(true, ImGuiCond_Once);
            if (!style::tree_node(level.c_str(), level)) continue;
            const auto scripts = library_.scripts().of_level(level);
            ImGui::Indent(style::px(14));  // below the label of the group, not below its arrow
            for (const ScriptInfo* s : scripts) row(*s, true);
            if (scripts.empty()) style::note("%s", tr("panels.scripts.none_in_level"));
            ImGui::Unindent(style::px(14));
            ImGui::TreePop();
        }
        return;
    }
    const ScriptInfo* here = scroll_ ? chosen() : nullptr;
    for (std::size_t i = 0; i < all.size();) {
        const std::string& module = all[i].module;
        std::size_t end = i;
        while (end < all.size() && all[end].module == module) ++end;
        const std::string title = module.empty() ? std::string(tr("panels.scripts.by_hand")) : module;
        if (module.empty() || (here != nullptr && here->module == module))
            ImGui::SetNextItemOpen(true, here != nullptr ? ImGuiCond_Always : ImGuiCond_Once);
        if (style::tree_node(("m" + module).c_str(), title + "  (" + std::to_string(end - i) + ")")) {
            while (i < end) {
                const std::string& item = all[i].item;
                std::size_t last = i;
                while (last < end && all[last].item == item) ++last;
                bool open = module.empty();
                if (!open) {
                    if (here != nullptr && here->module == module && here->item == item) ImGui::SetNextItemOpen(true);
                    open = style::tree_node(("i" + item).c_str(), item + "  (" + std::to_string(last - i) + ")");
                }
                if (open) {
                    ImGui::Indent(style::px(14));
                    for (; i < last; ++i) row(all[i], false);
                    ImGui::Unindent(style::px(14));
                    if (!module.empty()) ImGui::TreePop();
                }
                i = last;
            }
            ImGui::TreePop();
        }
        i = end;
    }
}

void ScriptBrowser::draw_found_names() {
    const std::string wanted = lower(search_);
    int shown = 0;
    for (const ScriptInfo& s : library_.scripts().all()) {
        if (lower(s.name).find(wanted) == std::string::npos && lower(s.item).find(wanted) == std::string::npos)
            continue;
        row(s, true);
        ++shown;
    }
    if (shown == 0) style::note("%s", tr("panels.nothing_found"));
}

void ScriptBrowser::draw_found_texts() {
    if (searched_ != search_) {
        searched_ = search_;
        hits_ = searched_.size() < 2 ? std::vector<ScriptHit>() : library_.scripts().search(searched_);
    }
    if (hits_.empty())
        style::note("%s", tr(searched_.size() < 2 ? "panels.scripts.type_more" : "panels.nothing_found"));
    std::string path;
    for (std::size_t i = 0; i < hits_.size(); ++i) {
        const ScriptHit& h = hits_[i];
        if (h.path != path) {
            path = h.path;
            const style::Font strong(style::Face::Strong);
            ImGui::Spacing();
            style::path_text(path.starts_with("scripts/") ? path.substr(8) : path);
        }
        ImGui::PushID(static_cast<int>(i));
        const style::Font mono(style::Face::Mono);
        char number[16];
        std::snprintf(number, sizeof number, "%5d", h.line);
        const float left = ImGui::GetCursorPosX();
        if (ImGui::Selectable("##hit", false)) {
            if (const ScriptInfo* s = library_.scripts().by_path(h.path)) choose(*s);
            if (on_open) on_open(h.path, h.line);
        }
        if (ImGui::IsItemHovered()) style::item_tip(h.text.c_str());
        ImGui::SameLine(left);
        ImGui::TextColored(style::vec(style::kDisabled), "%s", number);
        ImGui::SameLine();
        ImGui::TextUnformatted(style::shortened(h.text, ImGui::GetContentRegionAvail().x).c_str());
        ImGui::PopID();
    }
    if (hits_.size() >= 500) style::note("%s", tr("panels.scripts.too_many"));
}

void ScriptBrowser::draw_chosen() {
    const ScriptInfo* s = chosen();
    if (s == nullptr) {
        style::empty_state(tr("panels.scripts.empty"));
        return;
    }
    {
        const style::Font strong(style::Face::Strong);
        ImGui::TextUnformatted(s->name.c_str());
    }
    if (style::button(tr_id("panels.scripts.open", "open").c_str(),
                      {.weight = style::Weight::Primary, .icon = Icon::Script}) &&
        on_open)
        on_open(s->path, 0);
    style::value_row(tr("panels.scripts.kind"), s->kind, kind_tip(s->kind));
    style::value_row(tr("panels.scripts.place"), place_of(*s));
    if (s->size > 0)
        style::value_row(tr("panels.scripts.address"),
                         std::to_string(s->start) + " .. " + std::to_string(s->start + s->size - 1),
                         tr("panels.scripts.address.tip"));
    style::path_row(tr("panels.file"), s->path);

    if (!uses_known_) {
        uses_ = library_.scripts().uses(*s, true);
        uses_known_ = true;
    }
    const auto section = [&](ScriptUse::By by, const char* title, auto&& each) {
        const auto count = std::count_if(uses_.begin(), uses_.end(), [&](const ScriptUse& u) { return u.by == by; });
        if (count == 0) return;
        if (!style::section(
                (std::string(title) + "  (" + std::to_string(count) + ")###uses" + std::to_string(static_cast<int>(by)))
                    .c_str()))
            return;
        for (std::size_t i = 0; i < uses_.size(); ++i) {
            if (uses_[i].by != by) continue;
            ImGui::PushID(static_cast<int>(i));
            each(uses_[i]);
            ImGui::PopID();
        }
    };
    section(ScriptUse::By::Script, tr("panels.scripts.started_by"), [&](const ScriptUse& u) {
        const std::string file =
            u.path.substr(u.path.starts_with("scripts/") ? 8 : 0) + ":" + std::to_string(u.line);
        const float left = ImGui::GetCursorPosX();
        if (ImGui::Selectable("##use", false) && on_open) on_open(u.path, u.line);
        if (ImGui::IsItemHovered()) style::item_tip(u.text.c_str());
        ImGui::SameLine(left);
        ImGui::TextUnformatted(style::shortened(file, ImGui::GetContentRegionAvail().x, true).c_str());
        const style::Font mono(style::Face::Mono);
        ImGui::TextColored(style::vec(style::kSecondary), "  %s",
                           style::shortened(u.text, ImGui::GetContentRegionAvail().x - style::px(16)).c_str());
    });
    const auto placed = [&](const ScriptUse& u) {
        const bool door = u.by == ScriptUse::By::Placement && host_.can(PanelHost::Door::GoToPlacement);
        const std::string text = u.level + "  #" + std::to_string(u.index) + "  " + u.text;
        if (!door) {
            ImGui::TextUnformatted(text.c_str());
        } else if (ImGui::Selectable(text.c_str())) {
            host_.go(PanelHost::Door::GoToPlacement, u.level + ":" + std::to_string(u.index));
        }
    };
    section(ScriptUse::By::Placement, tr("panels.scripts.placed_in"), placed);
    section(ScriptUse::By::Object, tr("panels.scripts.objects_in"), placed);
    if (uses_.empty()) {
        ImGui::PushTextWrapPos();
        style::note("%s", tr("panels.scripts.no_uses"));
        ImGui::PopTextWrapPos();
    }
}

void ScriptBrowser::draw() {
    ImGui::PushID("script_browser");
    const bool wide = ImGui::GetContentRegionAvail().x > style::px(560);
    const float height = ImGui::GetContentRegionAvail().y;
    if (ImGui::BeginChild("##list",
                          wide ? ImVec2(ImGui::GetContentRegionAvail().x * 0.52f, 0.f) : ImVec2(0.f, height * 0.55f))) {
        (void)style::search("##search", tr(in_texts_ ? "panels.scripts.search_text" : "panels.scripts.search_name"),
                            search_, sizeof search_);
        const style::Segment where[] = {{.label = tr("panels.scripts.names"), .tip = tr("panels.scripts.names.tip")},
                                        {.label = tr("panels.scripts.texts"), .tip = tr("panels.scripts.texts.tip")}};
        if (const int now = style::segmented("##where", where, in_texts_ ? 1 : 0); now >= 0) in_texts_ = now == 1;
        const style::Segment groups[] = {
            {.label = tr("panels.scripts.modules"), .tip = tr("panels.scripts.modules.tip")},
            {.label = tr("panels.scripts.levels"), .tip = tr("panels.scripts.levels.tip")}};
        if (search_[0] == '\0' && !in_texts_) {
            ImGui::SameLine(0.f, style::px(12));
            if (const int now = style::segmented("##group", groups, static_cast<int>(group_)); now >= 0)
                group_ = static_cast<Group>(now);
        }
        if (ImGui::BeginChild("##rows", {0.f, 0.f}, ImGuiChildFlags_Borders)) {
            if (in_texts_)
                draw_found_texts();
            else if (search_[0] != '\0')
                draw_found_names();
            else
                draw_tree();
        }
        ImGui::EndChild();
    }
    ImGui::EndChild();
    if (wide) ImGui::SameLine();
    if (ImGui::BeginChild("##chosen", {}, ImGuiChildFlags_Borders)) draw_chosen();
    ImGui::EndChild();
    ImGui::PopID();
}

sh::Result<std::string> ScriptBrowser::command(std::span<const std::string> words) {
    using R = sh::Result<std::string>;
    const std::string what = words.empty() ? "" : words[0];
    std::string rest;
    for (std::size_t i = 1; i < words.size(); ++i) rest += (i > 1 ? " " : "") + words[i];
    if (what == "show") return show(rest) ? R::ok(chosen_path_) : R::fail("no such script");
    if (what == "find" || what == "text") {
        in_texts_ = what == "text";
        std::snprintf(search_, sizeof search_, "%s", rest.c_str());
        return R::ok("");
    }
    if (what == "group")
        return group_ = rest == "level" ? Group::Level : Group::Module, search_[0] = '\0', in_texts_ = false, R::ok("");
    if (what == "uses") {
        if (!show(rest)) return R::fail("no such script");
        std::string out;
        for (const ScriptUse& u : library_.scripts().uses(*chosen(), true))
            out += (out.empty() ? "" : "\n") + (u.by == ScriptUse::By::Script
                                                    ? u.path + ":" + std::to_string(u.line) + "  " + u.text
                                                    : u.level + " #" + std::to_string(u.index) + "  " + u.text);
        return R::ok(out.empty() ? "nothing starts it by name or address" : out);
    }
    return R::fail("show NAME, find TEXT, text TEXT, group module|level, uses NAME");
}

}  // namespace blasto::editor
