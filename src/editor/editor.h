// The level editor: the levels that are open, what is chosen in them and everything that can be done, for the windows
// (ui/), the keys and the console alike. docs/EDITOR.md is its manual.
#pragma once

#include "editor/document/check.h"
#include "editor/document/document.h"
#include "editor/document/parameters.h"
#include "editor/document/piece.h"
#include "editor/document/selection.h"
#include "editor/host.h"
#include "editor/style/style.h"
#include "editor/style/toasts.h"
#include "editor/view/camera.h"
#include "editor/view/gallery.h"
#include "editor/view/knowledge.h"
#include "editor/view/level_view.h"
#include "formats/common/status.h"
#include "render/frame/renderer.h"
#include "view/sky.h"

#include <array>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

union SDL_Event;

namespace blasto::editor {

enum class Mode : unsigned char { Things, Corners, Edges, Faces };
enum class Tool : unsigned char { Select, Move, Rotate, Scale, Place, Shape, Paint };
enum class ShapeKind : unsigned char { Plane, Wall, Box, Room, Ramp, Stairs, Cylinder };

// How the editor is set up; kept in editor.json.
struct Setup {
    bool snap = true;
    int step = 64;              // of the grid, units
    double angle = 15.0;        // degrees
    bool snap_to_grid = false;  // to the lines of the grid; else in steps from where it was
    bool snap_to_corner = false;
    bool path_along = true;
    bool both_halves = true;  // of a four-sided face are chosen together
    bool grid = true;
    LevelLook look;
    bool sky = true;
    bool labels = true, models = true, ranges = false, paths = true, all_paths = false;
    std::array<bool, kKinds> shown{true, true, true, true, true, true, true, true};
    std::array<bool, 5> roles{true, true, true, true, true};  // by Role
    double view_angle = 60.0, speed = 6000.0, turn_speed = 1.0;
    double texels = 1.0 / 16;
    int shape_height = 512, shape_sides = 12, shape_steps = 8;
    float scale = 0.f;       // of the windows; 0: as the display has it
    std::string mod, level;  // the last ones
    std::string layout;      // of the windows, as ImGui writes it
    std::array<bool, 16> windows{};
};

// A level that is open.
struct OpenLevel {
    OpenLevel(std::unique_ptr<Document> document, std::shared_ptr<Knowledge> knowledge, sh::frame::Renderer& renderer,
              view::TextureStore& textures);

    std::unique_ptr<Document> doc;
    std::shared_ptr<Knowledge> knowledge;
    LevelView view;
    std::unique_ptr<Gallery> gallery;  // over `knowledge`
    view::Sky sky;
    Camera camera;
    Selection chosen;
    std::int32_t number = -1;
    bool new_level = false;                        // it has never been saved
    std::vector<Id> placements_in_file;            // by their numbers in the file as it was read or saved
    std::optional<std::vector<Problem>> problems;  // of `checked`
    std::uint64_t checked = 0;
    std::set<Id> hidden_polygons;
    std::set<Ref> hidden_things;
};

class Editor {
public:
    explicit Editor(Host& host);
    ~Editor();
    Editor(const Editor&) = delete;
    Editor& operator=(const Editor&) = delete;

    // --- course ------------------------------------------------------------------------------------------------
    // Shows the editor with this level, the last one when it is empty. `mod`: takes what is saved.
    sh::Result<void> start(const std::string& level, const std::string& mod);
    bool active() const { return active_; }
    bool playing() const { return playing_; }
    // Back from a level that was played.
    void resume();
    // Asks about unsaved changes when there are some.
    void close();
    // The program shall end: true when nothing would be lost, else it asks and ends the program itself.
    bool may_quit();
    void close_now();

    void handle_event(const SDL_Event& event);
    bool wants_mouse_look() const { return flying_; }
    void render(double seconds);  // the 3D picture; between begin_frame() and end_frame()
    void windows();               // inside an ImGui frame
    void before_windows();        // style and scale, outside of one

    // --- levels ------------------------------------------------------------------------------------------------
    OpenLevel* level() { return current_ < levels_.size() ? levels_[current_].get() : nullptr; }
    const OpenLevel* level() const { return const_cast<Editor*>(this)->level(); }
    Document* doc() { return level() != nullptr ? level()->doc.get() : nullptr; }
    sh::Result<void> open(const std::string& name);
    sh::Result<void> new_level(const std::string& name);
    void show(std::size_t number);
    void close_level(std::size_t number);  // asks
    const std::vector<std::unique_ptr<OpenLevel>>& levels() const { return levels_; }
    std::size_t current() const { return current_; }
    sh::Result<void> save();
    sh::Result<void> save_all();
    bool unsaved() const;
    void play(bool from_camera, int start = 0);

    // --- the mod ------------------------------------------------------------------------------------------------
    struct Mod {
        std::string id, name;
        std::filesystem::path root;
        bool active = false;
    };
    std::vector<Mod> mods() const;
    const Mod& mod() const { return mod_; }  // empty id: none
    sh::Result<void> use_mod(const std::string& id);
    sh::Result<void> create_mod(const std::string& id, const std::string& name);

    // --- choosing -----------------------------------------------------------------------------------------------
    enum class Pick : unsigned char { Replace, Add, Toggle };
    void choose(Ref ref, Pick how = Pick::Replace);
    void choose(const Selection& selection, Pick how = Pick::Replace);
    void choose_none();
    void choose_all();
    void invert();
    void choose_linked(bool flat, bool same);
    void choose_alike();  // same object or same texture
    void focus();
    void set_mode(Mode mode);

    // --- steps; each of them one that can be taken back ----------------------------------------------------------
    sh::Result<void> undo(int steps = 1);
    sh::Result<void> redo(int steps = 1);
    void remove();
    void copy();
    void cut();
    void paste(std::optional<Vec3i> at = std::nullopt);  // at the pointer or before the eye
    void duplicate();
    void move(const Vec3d& by);
    void turn(int axis, double degrees);
    void size(const Vec3d& factor);
    void drop_to_floor();
    void to_grid();
    void extrude(double distance);
    void hide(bool chosen);  // else everything else
    void show_all();
    Ref place(const std::string& object, const Vec3i& at, std::int32_t yaw = 0, const std::string& script = {});
    Ref place_kind(Kind kind, const Vec3i& at);
    void add_shape(ShapeKind kind, const Vec3i& from, const Vec3i& to, int turns = 0);
    void to_object();
    void to_level();
    void apply_texture(Id texture);
    void faces_to_water();
    // A .glb or .obj of another program, put down before the eye.
    sh::Result<void> import_mesh(const std::filesystem::path& file, double scale);
    sh::Result<void> import_picture(const std::filesystem::path& file);  // a texture of this level
    // The number of a picture by its name, taken into the level from anywhere in the game.
    sh::Result<Id> take_texture(const std::string& name);
    // Changes every chosen polygon in one step.
    void change_faces(const char* label, const std::function<void(Document&, const Polygons&)>& change);

    const std::vector<Problem>& problems();
    Vec3d where_new_things_go() const;  // under the pointer, else where one looks
    std::string text_of(const Problem& problem) const;
    void go_to(const Problem& problem);

    // --- the console ----------------------------------------------------------------------------------------------
    // "select 12", "move 0 -64 0", "save": docs/EDITOR.md, "Commands". The answer is for the console.
    sh::Result<std::string> command(const std::vector<std::string>& words);

    // --- for the windows -------------------------------------------------------------------------------------------
    struct Action {
        const char* id;    // of the command, and of its texts "editor.do.<id>"
        const char* menu;  // which menu it stands in, "" for none
        int key = 0;       // ImGuiKeyChord
        Icon icon = Icon::Nothing;
        std::function<void()> run;
        std::function<bool()> possible;  // empty: always
        std::function<bool()> on;        // for what can be switched
        int key2 = 0;
    };
    const std::vector<Action>& actions() const { return actions_; }
    const Action* action(std::string_view id) const;
    bool run_action(std::string_view id);

    void toast(const std::string& text, ToastKind kind = ToastKind::Info);
    void report(const sh::Result<void>& result, const std::string& done = {});
    double now() const { return time_; }

    Host& host;
    Setup setup;
    Mode mode = Mode::Things;
    Tool tool = Tool::Select;
    ShapeKind shape = ShapeKind::Box;
    std::string to_place;  // the character the Place tool puts down
    std::string place_script;
    Kind place_what = Kind::Placement;
    std::string texture;           // of the Paint tool and of new shapes, by name
    ViewRect view;                 // where the picture is
    std::optional<Vec3d> pointer;  // the place of the level under the mouse
    std::optional<Ref> hovered;
    ToastQueue toasts;
    bool show_under_water = false;  // the tint of the picture below the surface

private:
    friend class Workspace;
    friend class Tools;
    friend class PanelWindows;
    void make_actions();
    void load_setup();
    void save_setup();
    void draw_scene(double seconds);
    void draw_things(view::Scene& scene);
    void draw_overlay(ImDrawList* list);
    void give_back_settings();
    sh::Result<void> read_level(const std::string& name, std::shared_ptr<const fmt::Level>& level,
                                fmt::LevelPlacement& placement);
    sh::Result<void> write(OpenLevel& level);
    sh::Result<std::map<std::string, std::string>> level_files(const OpenLevel& level) const;
    open::LevelEntry list_entry(const OpenLevel& level) const;  // of the level in the list of levels
    sh::Result<void> write_list_entry(const OpenLevel& level);
    void files_written();         // of the mod
    void read_knowledge_again();  // scripts or models changed
    void add_level(std::unique_ptr<Document> document, std::int32_t number, bool fresh);
    Transform start_transform() const;
    void duplicate_in_place();  // the copies are chosen and stand where the originals do
    // Walls one unit high along the border of what is chosen, which a drag draws out; needs an Edit. The unit's way.
    Vec3d begin_extrusion();
    Vec3d pivot() const;
    void step(const char* label, const Matrix3& matrix, const Vec3d& by, double turn = 0.0);
    double snapped(double value, double step) const;

    std::vector<std::unique_ptr<OpenLevel>> levels_;
    std::size_t current_ = 0;
    std::vector<Action> actions_;
    std::unique_ptr<class Workspace> workspace_;
    std::unique_ptr<class Tools> tools_;
    std::unique_ptr<class PanelWindows> panels_;
    view::Scene scene_;
    std::optional<sh::frame::Settings> settings_kept_;  // of the picture, from before the editor
    Piece clipboard_;
    Mod mod_;
    bool quit_after_ = false;  // when the question about unsaved changes is answered
    bool active_ = false, playing_ = false, flying_ = false, setup_read_ = false;
    double time_ = 0.0, frame_seconds_ = 0.0;
    float turn_x_ = 0.f, turn_y_ = 0.f;  // of the mouse while flying
};

}  // namespace blasto::editor
