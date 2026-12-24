#include "editor/document/import_mesh.h"
#include "editor/ui/panel_windows.h"
#include "editor/ui/workspace.h"

#include <imgui.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace blasto::editor {
namespace {

void set(std::span<char> field, const std::string& text) {
    std::snprintf(field.data(), field.size(), "%s", text.c_str());
}

}  // namespace

bool Workspace::begin_dialog(const char* name, const char* title, float width) {
    if (dialog_ != name) return false;
    const std::string id = tr_id(title, name);
    if (!ImGui::IsPopupOpen(id.c_str())) ImGui::OpenPopup(id.c_str());
    style::centre_next_dialog();
    ImGui::SetNextWindowSize({style::px(width), 0.f});
    if (!ImGui::BeginPopupModal(id.c_str(), nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        dialog_.clear();
        return false;
    }
    return true;
}

void Workspace::ask_to_import(const std::string& file) {
    set(path_field_, file);
    show_dialog("import_mesh");
}

void Workspace::dialogs() {
    if (!asked_dialog_.empty()) {
        dialog_ = std::exchange(asked_dialog_, {});
        dialog_error_.clear();
        name_field_[0] = id_field_[0] = open_search_[0] = 0;
    }
    if (dialog_.empty()) return;
    if (dialog_ == "open_level")
        dialog_open_level();
    else if (dialog_ == "new_level")
        dialog_new_level();
    else if (dialog_ == "mod")
        dialog_mod();
    else if (dialog_ == "unsaved")
        dialog_unsaved();
    else if (dialog_ == "import_mesh")
        dialog_import();
    else if (dialog_ == "help")
        dialog_help();
    else
        dialog_.clear();
}

void Workspace::dialog_open_level() {
    if (!begin_dialog("open_level", "editor.do.open_level", 640.f)) return;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    style::search("##search", tr("editor.search"), open_search_.data(), open_search_.size());
    std::string open;
    if (ImGui::BeginChild("levels", {0.f, style::px(360.f)}, ImGuiChildFlags_Borders)) {
        const open::LevelEntry* first = nullptr;
        for (const open::LevelEntry& l : e_.host.levels().levels()) {
            std::string title;
            for (const std::string& line : l.title) title += (title.empty() ? "" : " ") + line;
            std::replace(title.begin(), title.end(), '+', '?');  // the letters of the disc have it there
            if (!fits_search(open_search_.data(), l.name + " " + title)) continue;
            if (first == nullptr) first = &l;
            const bool here = std::any_of(e_.levels().begin(), e_.levels().end(),
                                          [&](const auto& o) { return o->doc->name() == l.name; });
            ImGui::PushID(l.name.c_str());
            if (ImGui::Selectable("##row", here, ImGuiSelectableFlags_AllowOverlap)) open = l.name;
            ImGui::SameLine(style::px(8.f));
            ImGui::TextUnformatted(l.name.c_str());
            ImGui::SameLine(style::px(110.f));
            ImGui::TextDisabled("%s", title.c_str());
            ImGui::PopID();
        }
        if (first != nullptr && open_search_[0] != 0 && ImGui::IsKeyPressed(ImGuiKey_Enter)) open = first->name;
    }
    ImGui::EndChild();
    if (!dialog_error_.empty()) style::problem("%s", dialog_error_.c_str());
    if (style::button(tr("editor.do.new_level"), {.icon = Icon::Add})) show_dialog("new_level");
    ImGui::SameLine();
    const float width = style::px(84.f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width);
    if (style::button(tr("editor.cancel"), {.key = "Esc", .width = width}) ||
        ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        dialog_.clear();
    if (!open.empty()) {
        if (const auto opened = e_.open(open); !opened)
            dialog_error_ = opened.error();
        else
            dialog_.clear();
    }
    if (dialog_.empty()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Workspace::dialog_new_level() {
    if (!begin_dialog("new_level", "editor.do.new_level", 420.f)) return;
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    style::text_row(tr("editor.name"), name_field_.data(), 9, "MYLEVEL", tr("editor.new_level.name_tip"));
    style::note("%s", tr("editor.new_level.note"));
    if (!dialog_error_.empty()) style::problem("%s", dialog_error_.c_str());
    const auto answer = style::dialog_buttons(tr("editor.create"));
    if (answer == style::Answer::Accept || ImGui::IsKeyPressed(ImGuiKey_Enter, false)) {
        if (const auto made = e_.new_level(name_field_.data()); !made)
            dialog_error_ = made.error();
        else
            dialog_.clear();
    } else if (answer == style::Answer::Cancel) {
        dialog_.clear();
    }
    if (dialog_.empty()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Workspace::dialog_mod() {
    if (!begin_dialog("mod", "editor.mod.title", 480.f)) return;
    style::note("%s", tr("editor.mod.note"));
    const auto mods = e_.mods();
    if (ImGui::BeginChild("mods", {0.f, style::px(180.f)}, ImGuiChildFlags_Borders)) {
        for (const Editor::Mod& m : mods) {
            ImGui::PushID(m.id.c_str());
            if (ImGui::Selectable("##row", m.id == e_.mod().id, ImGuiSelectableFlags_AllowOverlap)) {
                if (const auto used = e_.use_mod(m.id); !used)
                    dialog_error_ = used.error();
                else
                    dialog_.clear();
            }
            ImGui::SameLine(style::px(8.f));
            ImGui::TextUnformatted(m.name.c_str());
            ImGui::SameLine(style::px(220.f));
            ImGui::TextDisabled("%s", m.id.c_str());
            if (!m.active) {
                ImGui::SameLine(style::px(380.f));
                ImGui::TextDisabled("%s", tr("editor.mod.off"));
            }
            ImGui::PopID();
        }
        if (mods.empty()) style::note("%s", tr("editor.mod.empty"));
    }
    ImGui::EndChild();
    if (style::section(tr("editor.mod.new"), mods.empty())) {
        if (style::text_row(tr("editor.name"), name_field_.data(), name_field_.size(), "My levels")) {
            // The folder follows the name.
            std::string id;
            for (const char* c = name_field_.data(); *c != 0; ++c) {
                const auto u = static_cast<unsigned char>(*c);
                if (std::isalnum(u) && u < 128)
                    id += static_cast<char>(std::tolower(u));
                else if (!id.empty() && id.back() != '_')
                    id += '_';
            }
            while (!id.empty() && id.back() == '_') id.pop_back();
            set(id_field_, id);
        }
        style::text_row(tr("editor.mod.id"), id_field_.data(), 64, "my_levels", tr("editor.mod.id_tip"));
        if (style::button(tr("editor.mod.create"),
                          {.weight = style::Weight::Primary,
                           .icon = Icon::Add,
                           .blocked = id_field_[0] == 0 ? tr("editor.mod.needs_name") : nullptr})) {
            if (const auto made = e_.create_mod(id_field_.data(), name_field_.data()); !made)
                dialog_error_ = made.error();
            else
                dialog_.clear(), e_.toast(tr("editor.mod.created", {e_.mod().root.string()}), ToastKind::Success);
        }
    }
    if (!dialog_error_.empty()) style::problem("%s", dialog_error_.c_str());
    if (style::button(tr("editor.cancel"), {.key = "Esc"}) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        dialog_.clear();
    if (dialog_.empty()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Workspace::dialog_unsaved() {
    if (!begin_dialog("unsaved", "editor.unsaved.title", 420.f)) return;
    std::string names;
    for (std::size_t i = 0; i < e_.levels().size(); ++i) {
        const OpenLevel& l = *e_.levels()[i];
        if ((closing_level_ >= 0 && closing_level_ != static_cast<int>(i)) || !l.doc->dirty()) continue;
        names += (names.empty() ? "" : ", ") + l.doc->name();
    }
    const bool scripts = closing_level_ < 0 && e_.panels_->panels().unsaved();
    if (scripts) names += (names.empty() ? "" : ", ") + std::string(tr("editor.unsaved.scripts"));
    ImGui::TextWrapped("%s", tr("editor.unsaved.text", {names}).c_str());
    ImGui::Spacing();
    const auto go_on = [&] {
        dialog_.clear();
        ImGui::CloseCurrentPopup();
        if (closing_level_ < 0) {
            if (scripts) e_.panels_->drop_changes();
            return e_.close_now();
        }
        const auto number = static_cast<std::size_t>(closing_level_);
        if (number < e_.levels().size()) e_.levels()[number]->doc->mark_saved(), e_.close_level(number);
    };
    if (style::button(tr("editor.unsaved.save"), {.weight = style::Weight::Primary, .icon = Icon::Save})) {
        if (closing_level_ >= 0) e_.show(static_cast<std::size_t>(closing_level_));
        auto saved = closing_level_ >= 0 ? e_.save() : e_.save_all();
        if (saved && scripts) saved = e_.panels_->panels().lua.save_all();
        if (saved)
            go_on();
        else if (asked_dialog_.empty())
            e_.toast(saved.error(), ToastKind::Error);
    }
    ImGui::SameLine();
    if (style::button(tr("editor.unsaved.drop"), {.weight = style::Weight::Danger})) go_on();
    ImGui::SameLine();
    if (style::button(tr("editor.cancel"), {.key = "Esc"}) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        dialog_.clear();
        e_.quit_after_ = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void Workspace::dialog_import() {
    if (!begin_dialog("import_mesh", "editor.do.import_mesh", 520.f)) return;
    style::note("%s", tr("editor.import.note"));
    style::text_row(tr("editor.import.file"), path_field_.data(), path_field_.size(), "/path/to/piece.glb");
    if (style::button(tr("editor.import.choose"), {.icon = Icon::Folder}) &&
        !e_.host.choose_file("glb;obj;png", [this](std::filesystem::path file) { ask_to_import(file.string()); }))
        dialog_error_ = tr("editor.import.no_dialog");
    style::number_row(tr("editor.import.scale"), &import_scale_, 0.01f, "%.3f", tr("editor.import.scale_tip"));
    if (!dialog_error_.empty()) style::problem("%s", dialog_error_.c_str());
    const auto answer = style::dialog_buttons(tr("editor.import.do"));
    if (answer == style::Answer::Accept) {
        if (const auto done = e_.import_mesh(path_field_.data(), import_scale_); !done)
            dialog_error_ = done.error();
        else
            dialog_.clear();
    } else if (answer == style::Answer::Cancel) {
        dialog_.clear();
    }
    if (dialog_.empty()) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

void Workspace::dialog_help() {
    if (!begin_dialog("help", "editor.do.help", 640.f)) return;
    if (ImGui::BeginChild("keys", {0.f, style::px(460.f)})) {
        const auto row = [](const std::string& key, const char* text) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            {
                const style::Font mono(style::Face::Mono);
                ImGui::PushStyleColor(ImGuiCol_Text, style::kSecondary);
                ImGui::TextUnformatted(key.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(text);
        };
        if (style::section(tr("editor.help.mouse")) &&
            ImGui::BeginTable("mouse", 2, ImGuiTableFlags_SizingStretchProp)) {
            for (const char* id : {"left", "ctrl_left", "shift_left", "frame", "right", "right_wasd", "middle",
                                   "alt_left", "wheel", "double", "shift_handle", "ctrl_handle"})
                row(tr((std::string("editor.help.") + id + ".key").c_str()),
                    tr((std::string("editor.help.") + id).c_str()));
            ImGui::EndTable();
        }
        if (style::section(tr("editor.help.keys")) && ImGui::BeginTable("keys", 2, ImGuiTableFlags_SizingStretchProp)) {
            for (const Editor::Action& a : e_.actions())
                if (a.key != 0) row(chord_name(a.key), tr((std::string("editor.do.") + a.id).c_str()));
            row("Num 4 6 8 2 9 3", tr("editor.help.nudge"));
            row("F2", tr("editor.help.f2"));
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
    if (style::button(tr("editor.close"), {.key = "Esc"}) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        dialog_.clear();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace blasto::editor
