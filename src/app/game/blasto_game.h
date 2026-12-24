// The program's Game: from the disc image to the last credits.
#pragma once

#include "app/game.h"
#include "app/game/debug_aids.h"
#include "app/game/debug_view.h"
#include "app/game/editor_host.h"
#include "app/game/journal.h"
#include "app/game/menu_sounds.h"
#include "app/game/play_view.h"
#include "app/game/session.h"
#include "app/screens/controls.h"
#include "app/screens/debug_menu.h"
#include "app/screens/disc_screen.h"
#include "app/screens/game_menus.h"
#include "app/screens/screen_runner.h"
#include "app/touch/touch_controls.h"
#include "view/texture_store.h"

#include <filesystem>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::app {

class BlastoGame final : public Game {
public:
    sh::Result<void> init(Services& services) override;
    void frame_input(double seconds) override;
    void tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) override;
    void render(const FrameInfo& frame) override;
    void shutdown() override;
    void handle_event(const SDL_Event& event) override;
    void go_away() override;
    void interrupt() override;
    bool wants_mouse_look() const override;
    bool toggle_editor() override;
    bool stop_trying() override;
    bool may_quit() override;
    bool toggle_debug_menu() override;
    bool debug_menu_open() const override { return debug_ && debug_->is_open(); }
    std::optional<CameraPose> camera_pose() const override;
    std::vector<std::string> debug_lines() const override;

private:
    sh::Result<void> import_data(const std::filesystem::path& image, const std::atomic<bool>& cancel,
                                 const DiscScreen::Progress& progress);
    sh::Result<void> imported_from(const std::filesystem::path& image);
    sh::Result<void> start_program();
    void add_commands();
    // Over the game that is played now; fails with the reason when it cannot be.
    sh::Result<void> open_debug_menu(std::string_view page = {});
    // Over whatever is shown now; level and mod may be empty: the one that is played, else the last ones.
    sh::Result<void> open_editor(const std::string& level, const std::string& mod);
    bool editing() const { return editor_ && editor_->active(); }
    bool trying() const { return editor_ && editor_->playing(); }

    // --- Course of the program ---
    void forget_loading();
    void leave_session();
    void show_title();
    void new_game();
    void start_level(s32 level, s32 start = 0);  // at once
    void load_level(s32 level, std::function<void()> then = {}, s32 start = 0);
    void load_behind_screen(std::function<std::unique_ptr<Session>()> make,
                            std::function<void(std::unique_ptr<Session>)> then);
    void begin_new(std::unique_ptr<Session> session);
    void play_demo();
    LevelTable level_table() const { return LevelTable(data_source(s_->files)); }
    bool in_gallery() const;  // the stage of the babes
    void end_game(bool won);
    void begin(std::unique_ptr<Session> session, std::string_view how);  // from here on it is played
    void follow(const Outcome& outcome);           // what the player chose in the front end
    sh::Result<void> load(const std::filesystem::path& save);
    bool can_save() const;
    void save(bool automatic, const std::filesystem::path& file = {}, int picture_after = 0);
    bool take_pictures();  // for saved games; true: this frame goes without the menus

    // Somebody before this screen: the first with keyboard and mouse or a controller, others with controllers.
    struct LocalPlayer {
        std::unique_ptr<PlayView> view;
        GameActions::View look;  // turned since the last tick
        PressKeeper presses;
        u32 held_from_menu = 0;  // buttons that closed a menu: nothing for the game until they are let go
        s32 sent_health = 0, sent_invert = -1;  // options the game was told; of the first one below
    };

    // --- Within a tick ---
    PlayerInput player_input(const sh::input::Snapshot& snapshot, int slot);
    void draw_borders();
    TouchControls::Facts touch_facts() const;
    bool plays() const;               // a level, with nothing over it
    bool afloat(int slot) const;      // in water, in the air with the jet pack, on a ledge
    bool turns_view(int slot) const;  // the modern controls, and nothing holds them up
    void after_tick();

    enum class Playing { Game, Demo };

    Services* s_ = nullptr;
    sh::config::StringVar* disc_image_ = nullptr;
    sh::config::BoolVar* game_finished_ = nullptr;
    GameActions actions_;
    TestRun test_run_;
    std::unique_ptr<TouchControls> touch_;
    std::unique_ptr<DiscScreen> disc_;  // until the game's data is there; all below is made after it
    std::unique_ptr<view::TextureStore> textures_;
    std::unique_ptr<Session> session_;
    std::vector<LocalPlayer> players_;
    std::unique_ptr<MenuSounds> menu_sound_;
    std::unique_ptr<ScreenRunner> screens_;  // while one of them is shown, the game stands still
    std::unique_ptr<GameMenus> menus_;
    std::unique_ptr<EditorHost> editor_;
    bool editor_wanted_ = false;  // a menu asked for it
    std::unique_ptr<Session> beside_editor_;  // the game that was played when the editor was opened
    DebugAids aids_;
    DebugPicture debug_picture_;
    std::unique_ptr<DebugMenu> debug_;
    bool debug_wanted_ = false;  // a menu asked for it
    Journal journal_;
    view::Scene overlay_;
    std::unique_ptr<sh::input::Sampler> look_sampler_;  // once in each picture
    // The next picture is drawn without menus and then the save screen opens with it.
    bool save_screen_wanted_ = false;
    std::vector<std::uint8_t> save_picture_;
    bool save_screen_ready_ = false;
    std::filesystem::path unpictured_;  // a saved game that is to get its picture in `picture_after_` ticks
    int picture_after_ = 0;
    double menu_time_ = 0.0;                            // seconds the menus have not stepped yet

    Playing playing_ = Playing::Game;
    std::vector<std::uint16_t> demo_;
    int next_demo_ = 0;
    s32 autosaved_level_ = -1;
    bool wants_pause_ = false;  // from outside the game: the next tick presses the button for it
    s32 last_frame_ = 0;        // GameState::frame, which begins again with a level
    int next_picture_ = 0;
    std::future<std::unique_ptr<Session>> loading_;
    std::function<void(std::unique_ptr<Session>)> loaded_;
    s32 sent_talk_ = 10, sent_health_ = 0, sent_invert_ = -1;  // options the game was told
};

}  // namespace blasto::app
