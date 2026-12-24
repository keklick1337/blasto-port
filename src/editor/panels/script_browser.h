// All scripts of the disc and of the mods: by module and item or by the level that starts them, found by name or by any
// text in them, with what starts the chosen one: commands of other scripts, things placed in levels, moving objects.
#pragma once

#include "editor/panels/host.h"
#include "editor/panels/library.h"

#include <functional>
#include <span>
#include <string>
#include <vector>

namespace blasto::editor {

class ScriptBrowser {
public:
    ScriptBrowser(PanelHost& host, Library& library) : host_(host), library_(library) {}

    void draw();
    sh::Result<std::string> command(std::span<const std::string> words);
    // Chooses the script of this file, or the one with this name.
    bool show(std::string_view path_or_name);
    void refresh();

    std::function<void(const std::string& path, int line)> on_open;

private:
    enum class Group : int { Module, Level };
    void draw_tree();
    void draw_found_names();
    void draw_found_texts();
    void draw_chosen();
    void row(const ScriptInfo& script, bool with_place);
    void choose(const ScriptInfo& script);
    const ScriptInfo* chosen();

    PanelHost& host_;
    Library& library_;
    Group group_ = Group::Module;
    bool in_texts_ = false;
    char search_[96] = "";
    std::string searched_;  // what hits_ are of
    std::vector<ScriptHit> hits_;
    std::string chosen_path_, chosen_name_;
    std::vector<ScriptUse> uses_;
    bool uses_known_ = false, scroll_ = false;
};

}  // namespace blasto::editor
