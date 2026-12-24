#include "editor/panels/lua_editor.h"

#include "editor/style/style.h"
#include "engine/vfs/vfs.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>

namespace blasto::editor {

namespace {

std::string file_name(const std::string& path) { return path.substr(path.rfind('/') + 1); }

std::string lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

void copy_into(char* out, std::size_t size, std::string_view text) {
    std::snprintf(out, size, "%.*s", static_cast<int>(text.size()), text.data());
}

const char* prefix_of(const lua::Name& name) {
    switch (name.place) {
        case lua::Place::Object:
            return "obj";
        case lua::Place::Script:
            return "s";
        default:
            return "";
    }
}

std::string written(const lua::Name& name) {
    if (!name.signature.empty()) return name.signature;
    const std::string before = name.place == lua::Place::Library ? name.table : prefix_of(name);
    return before.empty() ? name.name : before + "." + name.name;
}

}  // namespace

LuaEditor::LuaEditor(PanelHost& host, Library& library) : host_(host), library_(library) {}

bool LuaEditor::unsaved() const {
    return std::any_of(tabs_.begin(), tabs_.end(), [](const auto& t) { return t->document.changed(); });
}

void LuaEditor::where_from(Tab& tab) const {
    tab.ours = is_in_mod(host_, tab.path);
    const sh::vfs::Layer* layer = host_.files().find(tab.path);
    tab.of_other_mod = !tab.ours && layer != nullptr && layer->name() == "mods";
}

void LuaEditor::load(Tab& tab) {
    tab.document.reset(host_.files().read_text(tab.path).value_or(std::string()));
    tab.view.reset();
    where_from(tab);
    check(tab, true);
}

void LuaEditor::open(const std::string& path, int line) {
    const auto it = std::find_if(tabs_.begin(), tabs_.end(), [&](const auto& t) { return t->path == path; });
    if (it == tabs_.end()) {
        if (!host_.files().exists(path)) {
            host_.notify(tr("panels.lua.no_file", {path}), ToastKind::Error);
            return;
        }
        tabs_.push_back(std::make_unique<Tab>());
        Tab& tab = *tabs_.back();
        tab.path = path;
        tab.view.on_follow = [this](const std::string& word) { follow(word); };
        load(tab);
        current_ = tabs_.size() - 1;
    } else {
        current_ = static_cast<std::size_t>(it - tabs_.begin());
    }
    Tab& tab = *tabs_[current_];
    tab.bring_up = true;
    if (line > 0) tab.view.go_to_line(line - 1);
}

bool LuaEditor::open_script(std::string_view name) {
    const ScriptInfo* from = tab() != nullptr ? library_.scripts().by_path(tab()->path) : nullptr;
    const ScriptInfo* script = library_.scripts().find(name, from);
    if (script == nullptr) return false;
    int line = 0;
    // A file of a mod may hold several.
    const std::string needle = "\"" + std::string(name) + "\"";
    const std::string& text = library_.scripts().text(script->path);
    for (std::size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        const std::size_t begin = text.rfind('\n', at) + 1;
        if (text.compare(begin, 7, "script(") != 0) continue;
        line = 1 + static_cast<int>(std::count(text.begin(), text.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
        break;
    }
    open(script->path, line);
    return true;
}

void LuaEditor::follow(const std::string& word) {
    if (open_script(word)) return;
    if (const lua::Name* name = lua::Language::get().find_written(word)) {
        chosen_name_ = name;
        reference_ = true;
        reference_search_[0] = '\0';
        scroll_reference_ = true;
    }
}

void LuaEditor::close(std::size_t index) {
    if (index >= tabs_.size()) return;
    tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(index));
    if (current_ > index || (current_ == index && current_ + 1 > tabs_.size() && current_ > 0)) --current_;
}

void LuaEditor::refresh() {
    chosen_name_ = nullptr;
    for (const auto& t : tabs_) {
        if (t->document.changed()) {
            where_from(*t);
            continue;
        }
        const std::string now = host_.files().read_text(t->path).value_or(std::string());
        if (now != t->document.text())
            load(*t);
        else
            where_from(*t);
    }
}

void LuaEditor::check(Tab& tab, bool now) {
    if (tab.seen_revision != tab.document.revision()) {
        tab.seen_revision = tab.document.revision();
        tab.changed_at = now ? 0.0 : ImGui::GetTime();
    }
    if (tab.checked_revision == tab.document.revision()) return;
    if (!now && ImGui::GetTime() - tab.changed_at < 0.35) return;  // while he types it is wrong all the time
    tab.checked = lua::check(tab.document.text(), tab.path);
    tab.checked_revision = tab.document.revision();
    tab.view.set_problems(tab.checked.problems);
}

// --- What the buttons do ---------------------------------------------------------------------------------------------

sh::Result<void> LuaEditor::save() {
    using R = sh::Result<void>;
    Tab* t = tab();
    if (t == nullptr) return R::fail(tr("panels.lua.none_open"));
    if (!t->ours) return R::fail(tr("panels.lua.read_only"));
    if (auto written = save_to_mod(host_, t->path, std::string_view(t->document.text())); !written) return written;
    t->document.mark_saved();
    check(*t, true);
    return R::ok();
}

sh::Result<void> LuaEditor::save_all() {
    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        if (!tabs_[i]->ours || !tabs_[i]->document.changed()) continue;
        const std::size_t before = std::exchange(current_, i);
        auto saved = save();
        current_ = before;
        if (!saved) return saved;
    }
    return sh::Result<void>::ok();
}

void LuaEditor::save_and_play() {
    Tab* t = tab();
    if (t == nullptr) return;
    if (const auto saved = save_all(); !saved) return host_.notify(saved.error(), ToastKind::Error);
    check(*t, true);
    if (!t->checked.ok()) {
        const lua::Problem& p = t->checked.problems.front();
        host_.notify(tr("panels.lua.not_run", {file_name(t->path), std::to_string(p.line), p.text}), ToastKind::Error);
        if (p.line > 0) t->view.go_to_line(p.line - 1);
        return;
    }
    host_.reload_level();
}

void LuaEditor::copy_to_mod() {
    Tab* t = tab();
    if (t == nullptr || t->ours) return;
    if (!host_.mod()) return host_.choose_mod();
    if (const auto written = save_to_mod(host_, t->path, std::string_view(t->document.text())); !written)
        return host_.notify(written.error(), ToastKind::Error);
    where_from(*t);
    host_.notify(tr("panels.lua.copied", {file_name(t->path), host_.mod()->name}), ToastKind::Success);
}

void LuaEditor::new_script() {
    ask_new_ = true;
    new_error_.clear();
}

bool LuaEditor::make_script(std::string_view name, const lua::Template& what, std::string* error) {
    if (!lua::valid_script_name(name)) return *error = tr("panels.lua.bad_name"), false;
    if (!host_.mod()) return *error = tr("panels.no_mod"), false;
    const std::string path = "scripts/mods/" + lower(name) + ".lua";
    if (host_.files().exists(path)) return *error = tr("panels.lua.exists", {path}), false;
    if (const auto written = save_to_mod(host_, path, std::string_view(lua::from_template(what, name))); !written)
        return *error = written.error(), false;
    open(path, 1);
    if (Tab* t = tab()) t->ours = true;
    return true;
}

void LuaEditor::mark_found(Tab& tab) {
    tab.view.set_found(find_open_ ? find_all(tab.document.text(), find_, find_options_)
                                  : std::vector<std::pair<int, int>>());
}

void LuaEditor::find_next(bool backwards) {
    Tab* t = tab();
    if (t == nullptr || find_[0] == '\0') return;
    const auto& now = t->view.selection();
    const auto found = t->document.find(find_, backwards ? now.first() : now.last(), find_options_, backwards);
    const auto all = find_all(t->document.text(), find_, find_options_);
    t->view.set_found(all);
    if (!found) {
        found_note_ = tr("panels.lua.not_found");
        return;
    }
    const auto at = std::find_if(all.begin(), all.end(), [&](const auto& p) { return p.first == found->first(); });
    found_note_ = tr("panels.lua.found", {std::to_string(at - all.begin() + 1), std::to_string(all.size())});
    t->view.select(*found, false);
}

// --- The picture -----------------------------------------------------------------------------------------------------

void LuaEditor::draw_bar() {
    Tab* t = tab();
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    const char* none = t == nullptr ? tr("panels.lua.none_open") : nullptr;
    const char* closed = none != nullptr ? none : t->ours ? nullptr : tr("panels.lua.read_only");
    if (style::flow(tr_id("panels.lua.new", "new").c_str(),
                    {.icon = Icon::Add, .key = "Ctrl+N", .tip = tr("panels.lua.new.tip")}, true))
        new_script();
    if (style::flow(tr_id("panels.lua.open", "open").c_str(),
                    {.icon = Icon::Folder, .key = "Ctrl+O", .tip = tr("panels.lua.open.tip")}))
        host_.show_panel(PanelKind::Scripts);
    if (t != nullptr && !t->ours) {
        if (style::flow(tr_id("panels.copy_to_mod", "copy").c_str(),
                        {.weight = style::Weight::Primary, .icon = Icon::Duplicate, .tip = tr("panels.lua.copy.tip")}))
            copy_to_mod();
    } else {
        const bool changed = t != nullptr && t->document.changed();
        if (style::flow(tr_id("panels.lua.save", "save").c_str(),
                        {.icon = Icon::Save,
                         .key = "Ctrl+S",
                         .blocked = closed != nullptr ? closed
                                    : changed         ? nullptr
                                                      : tr("panels.lua.no_changes")})) {
            if (const auto saved = save(); !saved)
                host_.notify(saved.error(), ToastKind::Error);
            else
                host_.notify(tr("panels.saved", {file_name(t->path)}), ToastKind::Success);
        }
        if (style::flow(tr_id("panels.lua.play", "play").c_str(), {.weight = style::Weight::Primary,
                                                                   .icon = Icon::Play,
                                                                   .key = "F5",
                                                                   .tip = tr("panels.lua.play.tip"),
                                                                   .blocked = none}))
            save_and_play();
    }
    // The icons stay together: behind the buttons, or on a line of their own when there is no room (one more icon at
    // the right end is the reference).
    const float icons =
        (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x) * (t != nullptr && t->ours ? 6.f : 5.f);
    if (ImGui::GetItemRectMax().x + style::px(16) + icons <= right) style::bar_divider();
    if (style::icon_button("##undo", Icon::Undo, false, tr("panels.lua.undo"), "Ctrl+Z", nullptr,
                           t == nullptr || !t->document.can_undo() ? tr("panels.lua.nothing_to_undo") : nullptr))
        t->view.undo(false);
    ImGui::SameLine();
    if (style::icon_button("##redo", Icon::Redo, false, tr("panels.lua.redo"), "Ctrl+Y", nullptr,
                           t == nullptr || !t->document.can_redo() ? tr("panels.lua.nothing_to_undo") : nullptr))
        t->view.undo(true);
    ImGui::SameLine();
    if (style::icon_button("##find", Icon::Search, find_open_, tr("panels.lua.find"), "Ctrl+F", nullptr, none)) {
        find_open_ = !find_open_;
        focus_find_ = find_open_;
        mark_found(*t);
    }
    ImGui::SameLine();
    if (style::icon_button("##uses", Icon::Linked, false, tr("panels.lua.uses"), nullptr, tr("panels.lua.uses.tip"),
                           none) &&
        on_where_used)
        on_where_used(t->path);
    if (t != nullptr && t->ours) {
        const bool replaces = !t->path.starts_with("scripts/mods/");  // a file of the game's own comes back
        ImGui::SameLine();
        if (style::icon_button("##remove", replaces ? Icon::Reset : Icon::Delete, false,
                               tr(replaces ? "panels.lua.restore" : "panels.lua.delete"), nullptr,
                               tr(replaces ? "panels.lua.restore.tip" : "panels.lua.delete.tip")))
            ImGui::OpenPopup("##really");
    }
    if (ImGui::BeginPopup("##really")) {
        ImGui::TextUnformatted(tr("panels.lua.really", {file_name(t->path)}).c_str());
        ImGui::Spacing();
        if (style::button(tr_id("panels.lua.delete", "yes").c_str(),
                          {.weight = style::Weight::Danger, .icon = Icon::Delete})) {
            const std::string path = t->path;
            if (const auto removed = remove_from_mod(host_, path); !removed) {
                host_.notify(removed.error(), ToastKind::Error);
            } else if (host_.files().exists(path)) {
                load(*t);
            } else {
                close(current_);
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (style::button(tr_id("editor.cancel", "no").c_str())) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    const float side = ImGui::GetFrameHeight();
    ImGui::SetCursorPosX(
        std::max(ImGui::GetCursorPosX(), ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - side));
    if (style::icon_button("##reference", Icon::Help, reference_, tr("panels.lua.reference"), "F1",
                           tr("panels.lua.reference.tip")))
        reference_ = !reference_;
}

void LuaEditor::draw_tabs() {
    // On a panel's own ground the chosen tab has to stand out more than among windows.
    ImGui::PushStyleColor(ImGuiCol_TabSelected, style::kHeader);
    ImGui::PushStyleColor(ImGuiCol_TabDimmedSelected, style::kHeader);
    draw_tab_bar();
    ImGui::PopStyleColor(2);
}

void LuaEditor::draw_tab_bar() {
    if (!ImGui::BeginTabBar("##files", ImGuiTabBarFlags_Reorderable | ImGuiTabBarFlags_DrawSelectedOverline |
                                           ImGuiTabBarFlags_FittingPolicyScroll |
                                           ImGuiTabBarFlags_NoCloseWithMiddleMouseButton))
        return;
    for (std::size_t i = 0; i < tabs_.size(); ++i) {
        Tab& t = *tabs_[i];
        bool open = true;
        const std::string label = file_name(t.path) + "###" + t.path;
        const ImGuiTabItemFlags flags = (t.document.changed() ? ImGuiTabItemFlags_UnsavedDocument : 0) |
                                        (std::exchange(t.bring_up, false) ? ImGuiTabItemFlags_SetSelected : 0);
        const bool wanted = (flags & ImGuiTabItemFlags_SetSelected) != 0;
        if (ImGui::BeginTabItem(label.c_str(), &open, flags | ImGuiTabItemFlags_NoTooltip)) {
            if (current_ != i && !wanted &&
                std::none_of(tabs_.begin(), tabs_.end(), [](const auto& o) { return o->bring_up; }))
                current_ = i;
            ImGui::EndTabItem();
        }
        style::item_tip(t.path.c_str());
        if (!open) {
            if (t.document.changed())
                closing_ = i;
            else {
                close(i);
                break;
            }
        }
    }
    ImGui::EndTabBar();
}

void LuaEditor::draw_find() {
    Tab& t = *tab();
    const float side = ImGui::GetFrameHeight(), gap = ImGui::GetStyle().ItemSpacing.x;
    const float field =
        std::clamp((ImGui::GetContentRegionAvail().x - side * 6.f - gap * 8.f) * 0.5f, style::px(110), style::px(260));
    ImGui::SetNextItemWidth(field);
    if (focus_find_) ImGui::SetKeyboardFocusHere();
    focus_find_ = false;
    if (ImGui::InputTextWithHint("##what", tr("panels.lua.find"), find_, sizeof find_,
                                 ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
        find_next(ImGui::GetIO().KeyShift);
        focus_find_ = true;
    } else if (ImGui::IsItemEdited()) {
        found_note_.clear();
        mark_found(t);
    }
    ImGui::SameLine();
    if (style::icon_button("##up", Icon::Up, false, tr("panels.lua.find_up"), "Shift+F3")) find_next(true);
    ImGui::SameLine(0.f, 0.f);
    if (style::icon_button("##down", Icon::Down, false, tr("panels.lua.find_down"), "F3")) find_next(false);
    const auto option = [&](const char* id, const char* text, bool& value, const char* tip) {
        ImGui::SameLine();
        if (style::button((std::string(text) + "##" + id).c_str(),
                          {.weight = style::Weight::Quiet, .tip = tip, .on = value})) {
            value = !value;
            mark_found(t);
        }
    };
    option("case", "Aa", find_options_.match_case, tr("panels.lua.match_case"));
    option("word", "ab|", find_options_.whole_word, tr("panels.lua.whole_word"));
    if (t.ours) {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(field);
        const bool entered = ImGui::InputTextWithHint("##with", tr("panels.lua.replace"), replace_, sizeof replace_,
                                                      ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::SameLine();
        if (style::icon_button("##one", Icon::Replace, false, tr("panels.lua.replace_one")) || entered) {
            const auto s = t.view.selection();
            const auto all = find_all(t.document.text(), find_, find_options_);
            if (std::find(all.begin(), all.end(), std::pair(s.first(), s.last())) != all.end())
                t.view.change([&](TextDocument& d, CodeView::Selection at) {
                    return d.replace(at.first(), at.last(), replace_);
                });
            find_next(false);
        }
        if (style::flow(tr_id("panels.lua.replace_all", "all").c_str())) {
            const int count = t.document.replace_all(find_, replace_, find_options_);
            found_note_ = tr("panels.lua.replaced", {std::to_string(count)});
            mark_found(t);
        }
    }
    if (!found_note_.empty()) {
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(style::vec(style::kSecondary), "%s", found_note_.c_str());
    }
}

void LuaEditor::draw_foot() {
    Tab& t = *tab();
    const int position = std::min(t.view.caret(), t.document.size());
    const int line = t.document.line_of(position);
    int column = 1;
    for (int i = t.document.line_start(line); i < position; ++i)
        column += (static_cast<unsigned char>(t.document.text()[static_cast<std::size_t>(i)]) & 0xC0) != 0x80;
    ImGui::AlignTextToFramePadding();
    const std::string at =
        tr("panels.lua.position", {std::to_string(line + 1), std::to_string(column)}) + "###position";
    if (style::button(at.c_str(),
                      {.weight = style::Weight::Quiet, .key = "Ctrl+G", .tip = tr("panels.lua.go_to.tip")}) ||
        (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
         ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_G))) {
        go_line_ = line + 1;
        ImGui::OpenPopup("##go");
    }
    if (ImGui::BeginPopup("##go")) {
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(tr("panels.lua.line"));
        ImGui::SameLine();
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(style::px(80));
        if (ImGui::InputInt("##line", &go_line_, 0, 0, ImGuiInputTextFlags_EnterReturnsTrue)) {
            t.view.go_to_line(go_line_ - 1);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    const lua::Problem* worst = t.checked.problems.empty() ? nullptr : &t.checked.problems.front();
    const float mark = ImGui::GetTextLineHeight();
    const auto say = [&](Icon icon, ImU32 ink, const std::string& text) {
        const ImVec2 cursor = ImGui::GetCursorScreenPos();
        const float y = cursor.y + (ImGui::GetFrameHeight() - mark) * 0.5f;
        if (icon != Icon::Nothing) {
            draw_icon(ImGui::GetWindowDrawList(), {cursor.x, y}, mark, icon, ink);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + mark + style::px(4));
        }
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, ink);
        ImGui::TextUnformatted(style::shortened(text, ImGui::GetContentRegionAvail().x).c_str());
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered()) style::item_tip(text.c_str());
        return ImGui::IsItemClicked();
    };
    if (worst == nullptr && t.checked_revision != t.document.revision()) return;  // not known yet
    if (worst == nullptr) {
        say(Icon::Nothing, style::kSecondary,
            t.checked.scripts.empty() ? tr("panels.lua.no_script")
                                      : tr("panels.lua.fine", {std::to_string(t.checked.scripts.size())}));
    } else {
        const std::string text = worst->error ? tr("panels.lua.error", {std::to_string(worst->line), worst->text})
                                              : tr("panels.lua.unknown", {std::to_string(worst->line), worst->text});
        if (say(Icon::Warning, worst->error ? style::kDanger : style::kWarning, text) && worst->line > 0)
            t.view.go_to_line(worst->line - 1);
        if (ImGui::IsItemHovered()) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
}

void LuaEditor::draw_reference() {
    if (style::search("##look", tr("panels.lua.reference.search"), reference_search_, sizeof reference_search_))
        scroll_reference_ = true;
    Tab* t = tab();
    // What the caret is in, else what was chosen here.
    const lua::Name* shown = t != nullptr && t->view.described() != nullptr ? t->view.described() : chosen_name_;
    const auto& all = lua::Language::get().all();
    std::vector<const lua::Name*> rows;
    const std::string wanted = lower(reference_search_);
    for (const lua::Name& n : all) {
        if (n.help.empty() && n.signature.empty()) continue;
        if (wanted.empty() || lower(n.name).find(wanted) != std::string::npos ||
            lower(n.help).find(wanted) != std::string::npos)
            rows.push_back(&n);
    }
    if (!wanted.empty())
        std::stable_partition(rows.begin(), rows.end(),
                              [&](const lua::Name* n) { return lower(n->name).find(wanted) != std::string::npos; });
    const float help_height = std::min(style::px(190), ImGui::GetContentRegionAvail().y * 0.45f);
    if (ImGui::BeginChild("##names", {0.f, -help_height - ImGui::GetStyle().ItemSpacing.y}, ImGuiChildFlags_Borders)) {
        const style::Font mono(style::Face::Mono);
        ImGuiListClipper clip;
        clip.Begin(static_cast<int>(rows.size()));
        const auto current = std::find(rows.begin(), rows.end(), chosen_name_);
        if (scroll_reference_ && current != rows.end())
            clip.IncludeItemByIndex(static_cast<int>(current - rows.begin()));
        while (clip.Step()) {
            for (int i = clip.DisplayStart; i < clip.DisplayEnd; ++i) {
                const lua::Name& n = *rows[static_cast<std::size_t>(i)];
                ImGui::PushID(&n);
                ImGui::PushStyleColor(ImGuiCol_Text, token_color(n.kind == lua::Kind::Command ? lua::Token::Command
                                                                 : n.kind == lua::Kind::Field ? lua::Token::Field
                                                                                              : lua::Token::Library));
                const std::string label = n.place == lua::Place::Library  ? n.table + "." + n.name
                                          : n.place == lua::Place::Script ? "s:" + n.name
                                                                          : n.name;
                if (ImGui::Selectable(label.c_str(), &n == chosen_name_, ImGuiSelectableFlags_AllowDoubleClick)) {
                    chosen_name_ = shown = &n;
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && t != nullptr && t->ours)
                        t->view.insert(
                            n.kind == lua::Kind::Command || n.kind == lua::Kind::Function ? n.name + "()" : n.name,
                            n.kind == lua::Kind::Command || n.kind == lua::Kind::Function ? 1 : 0);
                }
                if (scroll_reference_ && &n == chosen_name_) ImGui::SetScrollHereY();
                ImGui::PopStyleColor();
                ImGui::PopID();
            }
        }
        scroll_reference_ = false;
    }
    ImGui::EndChild();
    if (ImGui::BeginChild("##help", {0.f, 0.f}, ImGuiChildFlags_Borders)) {
        if (shown == nullptr) {
            ImGui::PushTextWrapPos();
            style::note("%s", tr("panels.lua.reference.note"));
            ImGui::PopTextWrapPos();
        } else {
            ImGui::PushTextWrapPos();
            {
                const style::Font mono(style::Face::Mono);
                ImGui::TextColored(
                    style::vec(token_color(shown->kind == lua::Kind::Field ? lua::Token::Field : lua::Token::Command)),
                    "%s", written(*shown).c_str());
            }
            ImGui::TextUnformatted(shown->help.c_str());
            for (const lua::Parameter& p : shown->parameters) {
                if (p.kind != "label") continue;
                style::note("%s", tr("panels.lua.label_note"));
                break;
            }
            ImGui::PopTextWrapPos();
        }
    }
    ImGui::EndChild();
}

void LuaEditor::draw_dialogs() {
    const std::string new_title = tr_id("panels.lua.new.title", "new_script"),
                      close_title = tr_id("panels.lua.close.title", "close_script");
    if (ask_new_) {
        ask_new_ = false;
        ImGui::OpenPopup(new_title.c_str());
    }
    style::centre_next_dialog();
    ImGui::SetNextWindowSize({style::px(540), 0.f});
    if (ImGui::BeginPopupModal(new_title.c_str(), nullptr,
                               ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        const auto& all = lua::templates();
        (void)style::text_row(tr("panels.lua.name"), new_name_, sizeof new_name_, "MYLAMP", tr("panels.lua.name.tip"));
        const bool entered =
            ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
        const auto name_of = [](const lua::Template& t) {
            return tr(("panels.template." + std::string(t.id)).c_str());
        };
        style::row(tr("panels.lua.template"));
        if (ImGui::BeginCombo("##template", name_of(all[new_template_]))) {
            for (std::size_t i = 0; i < all.size(); ++i)
                if (style::combo_item(name_of(all[i]), i == new_template_)) new_template_ = i;
            ImGui::EndCombo();
        }
        ImGui::PushTextWrapPos();
        style::note("%s", tr(("panels.template." + std::string(all[new_template_].id) + ".tip").c_str()));
        std::string low = lower(new_name_);
        if (const auto mod = host_.mod())
            style::note(
                "%s",
                tr("panels.lua.new.path", {mod->name, "scripts/mods/" + (low.empty() ? "..." : low) + ".lua"}).c_str());
        else
            style::warning("%s", tr("panels.no_mod"));
        if (!new_error_.empty()) style::problem("%s", new_error_.c_str());
        ImGui::PopTextWrapPos();
        const auto answer = style::dialog_buttons(
            tr("panels.lua.create"), {.weight = style::Weight::Primary,
                                      .icon = Icon::Add,
                                      .key = "Enter",
                                      .blocked = new_name_[0] == '\0' ? tr("panels.lua.bad_name") : nullptr});
        if (answer == style::Answer::Accept || (entered && new_name_[0] != '\0')) {
            if (make_script(new_name_, all[new_template_], &new_error_)) {
                new_name_[0] = '\0';
                ImGui::CloseCurrentPopup();
            }
        } else if (answer == style::Answer::Cancel) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    if (closing_ < tabs_.size() && !ImGui::IsPopupOpen(close_title.c_str())) ImGui::OpenPopup(close_title.c_str());
    style::centre_next_dialog();
    if (ImGui::BeginPopupModal(close_title.c_str(), nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        if (closing_ >= tabs_.size()) {
            ImGui::CloseCurrentPopup();
        } else {
            ImGui::TextUnformatted(tr("panels.lua.close.text", {file_name(tabs_[closing_]->path)}).c_str());
            ImGui::Spacing();
            const auto done = [&](bool closed) {
                if (closed) close(closing_);
                closing_ = ~std::size_t{0};
                ImGui::CloseCurrentPopup();
            };
            if (style::button(tr_id("panels.lua.save", "save").c_str(),
                              {.weight = style::Weight::Primary, .icon = Icon::Save})) {
                const std::size_t before = std::exchange(current_, closing_);
                const auto saved = save();
                current_ = before;
                if (!saved) host_.notify(saved.error(), ToastKind::Error);
                done(static_cast<bool>(saved));
            }
            ImGui::SameLine();
            if (style::button(tr_id("panels.lua.discard", "discard").c_str(), {.weight = style::Weight::Danger}))
                done(true);
            ImGui::SameLine();
            if (style::button(tr_id("editor.cancel", "cancel").c_str()) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                done(false);
        }
        ImGui::EndPopup();
    }
}

void LuaEditor::shortcuts() {
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return;
    Tab* t = tab();
    const auto chord = [](ImGuiKeyChord keys) { return ImGui::IsKeyChordPressed(keys); };
    if (chord(ImGuiMod_Ctrl | ImGuiKey_N)) new_script();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_O)) host_.show_panel(PanelKind::Scripts);
    if (chord(ImGuiKey_F1)) reference_ = !reference_;
    if (t == nullptr) return;
    if (chord(ImGuiMod_Ctrl | ImGuiKey_S) && t->ours) {
        if (const auto saved = save(); !saved)
            host_.notify(saved.error(), ToastKind::Error);
        else
            host_.notify(tr("panels.saved", {file_name(t->path)}), ToastKind::Success);
    }
    if (chord(ImGuiKey_F5)) save_and_play();
    if (chord(ImGuiMod_Ctrl | ImGuiKey_F) || chord(ImGuiMod_Ctrl | ImGuiKey_H)) {
        const auto s = t->view.selection();
        if (!s.empty() && s.last() - s.first() < 100) {
            const std::string_view text =
                std::string_view(t->document.text())
                    .substr(static_cast<std::size_t>(s.first()), static_cast<std::size_t>(s.last() - s.first()));
            if (text.find('\n') == std::string_view::npos) copy_into(find_, sizeof find_, text);
        }
        find_open_ = focus_find_ = true;
        mark_found(*t);
    }
    if (chord(ImGuiKey_F3)) find_next(false);
    if (chord(ImGuiMod_Shift | ImGuiKey_F3)) find_next(true);
    if (chord(ImGuiKey_F12)) {
        const std::string word = lua::quoted_at(t->document.text(), t->view.caret());
        follow(!word.empty() ? word : lua::call_at(t->document.text(), t->view.caret()).written);
    }
    if (chord(ImGuiMod_Ctrl | ImGuiKey_W)) {
        if (t->document.changed())
            closing_ = current_;
        else
            close(current_);
    }
    if (find_open_ && ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !t->view.completing()) {
        find_open_ = false;
        mark_found(*t);
        t->view.focus();
    }
}

void LuaEditor::draw() {
    ImGui::PushID("lua_editor");
    shortcuts();
    draw_bar();
    draw_dialogs();
    if (!tabs_.empty()) draw_tabs();
    Tab* t = tab();
    const float reference_width =
        reference_ && ImGui::GetContentRegionAvail().x > style::px(620) ? style::px(270) : 0.f;
    if (ImGui::BeginChild("##text",
                          {reference_width > 0.f ? -reference_width - ImGui::GetStyle().ItemSpacing.x : 0.f, 0.f})) {
        if (t == nullptr) {
            if (style::empty_state(tr("panels.lua.empty"), tr("panels.lua.open"), Icon::Folder))
                host_.show_panel(PanelKind::Scripts);
        } else {
            check(*t);
            // Where it comes from, in one line.
            const char* from = t->ours           ? tr("panels.from_my_mod")
                               : t->of_other_mod ? tr("panels.from_other_mod")
                                                 : tr("panels.from_disc");
            ImGui::TextColored(style::vec(t->ours ? style::kSuccess : style::kSecondary), "%s", from);
            ImGui::SameLine();
            style::path_text(t->path);
            if (find_open_) draw_find();
            t->view.draw("##code_view", {0.f, -ImGui::GetFrameHeightWithSpacing()}, !t->ours, library_.content());
            draw_foot();
        }
    }
    ImGui::EndChild();
    if (reference_width > 0.f) {
        ImGui::SameLine();
        if (ImGui::BeginChild("##reference_side")) draw_reference();
        ImGui::EndChild();
    }
    ImGui::PopID();
}

// --- By words --------------------------------------------------------------------------------------------------------

sh::Result<std::string> LuaEditor::command(std::span<const std::string> words) {
    using R = sh::Result<std::string>;
    const std::string what = words.empty() ? "state" : words[0];
    const auto word = [&](std::size_t i) { return i < words.size() ? words[i] : std::string(); };
    const auto number = [&](std::size_t i) {
        int value = 0;
        const std::string w = word(i);
        (void)std::from_chars(w.data(), w.data() + w.size(), value);
        return value;
    };
    const auto rest = [&](std::size_t from) {
        std::string text;
        for (std::size_t i = from; i < words.size(); ++i) text += (i > from ? " " : "") + words[i];
        return text;
    };
    if (what == "open") {
        if (!open_script(word(1)))
            open(word(1), number(2));
        else if (number(2) > 0)
            tab()->view.go_to_line(number(2) - 1);
        return tab() != nullptr ? R::ok(current()) : R::fail("no such script");
    }
    if (what == "new") {
        if (words.size() < 2) return new_script(), R::ok("dialog");
        const auto& all = lua::templates();
        const auto it = std::find_if(all.begin(), all.end(), [&](const auto& t) { return word(2) == t.id; });
        std::string error;
        return make_script(word(1), it == all.end() ? all.front() : *it, &error) ? R::ok(current()) : R::fail(error);
    }
    if (what == "reference") return reference_ = number(1) != 0, R::ok("");
    Tab* t = tab();
    if (t == nullptr) return what == "state" ? R::ok("nothing open") : R::fail("nothing open");
    if (what == "copy") return copy_to_mod(), t->ours ? R::ok(t->path) : R::fail("not copied");
    if (what == "save") {
        const auto saved = save();
        return saved ? R::ok(t->path) : R::fail(saved.error());
    }
    if (what == "play") return save_and_play(), R::ok("");
    if (what == "line") return t->view.go_to_line(number(1) - 1), R::ok("");
    if (what == "type") {
        if (!t->ours) return R::fail(tr("panels.lua.read_only"));
        std::string text = rest(1);
        for (std::size_t at = 0; (at = text.find("\\n", at)) != std::string::npos;) text.replace(at, 2, "\n");
        return t->view.insert(text), R::ok("");
    }
    if (what == "complete") return t->view.open_completion(), R::ok("");
    if (what == "find") {
        copy_into(find_, sizeof find_, rest(1));
        find_open_ = true;
        find_next(false);
        return R::ok(found_note_);
    }
    if (what == "undo") return t->view.undo(false), R::ok("");
    if (what == "close") return close(current_), R::ok("");
    if (what == "state") {
        check(*t, true);
        std::string out = t->path + (t->ours ? " (mod" : " (read only") + (t->document.changed() ? ", changed)" : ")");
        for (const lua::Problem& p : t->checked.problems) out += "\n" + std::to_string(p.line) + ": " + p.text;
        return R::ok(out);
    }
    return R::fail("open, new, copy, save, play, line, type, complete, find, undo, close, reference, state");
}

}  // namespace blasto::editor
