// The windows of the level editor around the picture: menus, bars, lists, properties, dialogs.
#pragma once

#include "editor/editor.h"
#include "editor/panels/host.h"
#include "editor/ui/widgets.h"

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace blasto::editor {

class Workspace {
public:
    enum Window { Outliner, Inspector, Library, Textures, Level, Problems, History, kOwn, kWindows = kOwn + 5 };
    static Window window_of(PanelKind panel) { return static_cast<Window>(kOwn + static_cast<int>(panel)); }

    // For the console, the settings of the windows and their places.
    static constexpr std::array<const char*, kWindows> kIds = {"outliner", "inspector", "library", "textures",
                                                               "level",    "problems",  "history", "lua",
                                                               "scripts",  "files",     "models",  "sounds"};

    explicit Workspace(Editor& editor) : e_(editor) { show_own_windows(); }
    ~Workspace();

    void draw();

    void show_dialog(const std::string& name) { asked_dialog_ = name; }
    void show_window(Window window) { open_[window] = true, to_front_ = window; }
    void reset_layout() { lay_out_ = true; }
    void ask_to_close() { closing_level_ = -1, show_dialog("unsaved"); }
    void ask_to_close(std::size_t level) { closing_level_ = static_cast<int>(level), show_dialog("unsaved"); }
    void ask_to_import(const std::string& file);
    void ask_for_mod() { show_dialog("mod"); }
    std::array<bool, 16>& open_windows() { return open_; }
    void files_changed() { pictures_.clear(); }
    void knowledge_changed() { choices_of_ = nullptr; }
    bool panel_focused() const { return panel_focused_; }  // the keys are its own

    // The pictures of all levels: the path of the file, the name in the level.
    struct Picture {
        std::string path, name, level;
        int width = 0, height = 0;
    };
    const std::vector<Picture>& all_pictures();

private:
    // A step of the document that goes on for as long as a field is held.
    int gesture() const { return gesture_ * 2 + 2; }

    void menus();
    void menu_items(const char* menu);
    void toolbar();
    void level_tabs();
    void status_bar();
    void dock();
    void windows();
    void action_button(const char* id, bool divider = false);

    void outliner();
    void inspector();
    void inspect_placements(const std::vector<Id>& ids);
    void script_file(const std::string& name);
    void inspect_object(Id id);
    void inspect_place(Ref ref);
    void inspect_faces();
    void uv_field(const Polygons& faces);
    void library();
    void textures();
    void level_window();
    void problems();
    void history();

    void dialogs();
    void dialog_open_level();
    void dialog_new_level();
    void dialog_mod();
    void dialog_unsaved();
    void dialog_import();
    void dialog_help();
    bool begin_dialog(const char* name, const char* title, float width);

    const std::vector<Choice>& object_choices();
    const std::vector<Choice>& script_choices();
    const std::vector<ParameterUse>& uses_of(const std::string& script);

    void show_own_windows() {
        for (std::size_t i = 0; i < open_.size(); ++i) open_[i] = i < kOwn;
    }

    Editor& e_;
    bool panel_focused_ = false;
    std::array<bool, 16> open_{};
    int to_front_ = -1, front_from_ = 0;
    bool lay_out_ = false, laid_out_ = false;
    unsigned dock_id_ = 0;
    int gesture_ = 0;
    unsigned last_active_ = 0;

    std::string asked_dialog_, dialog_;
    int closing_level_ = -1;
    std::array<char, 128> name_field_{}, id_field_{};
    std::array<char, 512> path_field_{};
    std::string dialog_error_;
    std::array<char, 64> outliner_search_{}, library_search_{}, texture_search_{}, open_search_{};
    std::set<Ref> outlined_;  // what the list last scrolled to
    std::string texture_level_;
    std::vector<Picture> pictures_;
    const OpenLevel* choices_of_ = nullptr;
    std::vector<Choice> objects_, scripts_;
    std::map<std::string, std::vector<ParameterUse>> uses_;
    int library_role_ = -1;
    sh::frame::ViewId preview_;
    view::Scene preview_scene_;
    double import_scale_ = 1.0;
    std::optional<std::pair<Id, std::size_t>> uv_held_;
    std::array<double, 2> uv_move_{};
    fmt::Rgb8 colour_{128, 128, 128};
    double frame_seconds_ = 0.0;
};

}  // namespace blasto::editor
