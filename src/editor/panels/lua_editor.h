// The script editor: several scripts at once in tabs, with colours, completion, descriptions of the commands, the first
// mistake and its line, search and replace. A script of the disc opens read only; "Copy into my mod" makes a copy in
// the mod being edited, at the same path, which the game then reads in its place. New scripts begin from a template.
#pragma once

#include "editor/panels/code_view.h"
#include "editor/panels/host.h"
#include "editor/panels/library.h"

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace blasto::editor {

class LuaEditor {
public:
    LuaEditor(PanelHost& host, Library& library);

    void draw();
    sh::Result<std::string> command(std::span<const std::string> words);

    // Shows the file (a path below gamedata/) at the line, counted from 1; 0: where it was.
    void open(const std::string& path, int line = 0);
    // The script a name stands for; false when there is none.
    bool open_script(std::string_view name);
    void new_script();  // the dialog
    sh::Result<void> save();
    sh::Result<void> save_all();  // every changed one
    void save_and_play();
    void copy_to_mod();
    bool unsaved() const;
    std::string current() const { return tab() != nullptr ? tab()->path : std::string(); }
    // Files changed: those without changes of the user are read again.
    void refresh();

    std::function<void(const std::string& path)> on_where_used;  // the script of this file

private:
    struct Tab {
        std::string path;
        TextDocument document;
        CodeView view{document};
        bool ours = false;  // the mod's copy: it can be changed
        bool of_other_mod = false;
        lua::Checked checked;
        unsigned checked_revision = ~0u;
        double changed_at = 0.0;
        unsigned seen_revision = 0;
        bool bring_up = false;
    };
    Tab* tab() const { return current_ < tabs_.size() ? tabs_[current_].get() : nullptr; }
    void load(Tab& tab);
    void where_from(Tab& tab) const;
    void check(Tab& tab, bool now = false);
    void close(std::size_t index);
    void follow(const std::string& word);
    bool make_script(std::string_view name, const lua::Template& what, std::string* error);
    void find_next(bool backwards);
    void mark_found(Tab& tab);

    void draw_bar();
    void draw_tabs();
    void draw_tab_bar();
    void draw_find();
    void draw_foot();
    void draw_reference();
    void draw_dialogs();
    void shortcuts();

    PanelHost& host_;
    Library& library_;
    std::vector<std::unique_ptr<Tab>> tabs_;
    std::size_t current_ = 0;
    std::size_t closing_ = ~std::size_t{0};  // waits for an answer: what of the changes?

    bool find_open_ = false, focus_find_ = false;
    char find_[128] = "", replace_[128] = "";
    FindOptions find_options_;
    std::string found_note_;

    bool reference_ = true;
    char reference_search_[64] = "";
    const lua::Name* chosen_name_ = nullptr;
    bool scroll_reference_ = false;

    bool ask_new_ = false;
    char new_name_[16] = "";
    std::size_t new_template_ = 0;
    std::string new_error_;
    int go_line_ = 1;
};

}  // namespace blasto::editor
