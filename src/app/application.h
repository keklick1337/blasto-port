// The program around a Game (game.h): paths, log, settings, window and devices, the main loop, the developer tools.
#pragma once

#include "app/game.h"
#include "app/options.h"
#include "app/run_report.h"
#include "app/settings.h"
#include "engine/devtools/console_overlay.h"
#include "engine/devtools/fly_camera.h"
#include "engine/loop/frame_limiter.h"
#include "engine/loop/frame_pacer.h"
#include "engine/loop/frame_times.h"

#include <deque>
#include <memory>
#include <string>

namespace blasto::app {

std::filesystem::path user_directory(const std::filesystem::path& given, const std::filesystem::path& program_dir);

class Application {
public:
    explicit Application(Options options);
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Everything from the start of the devices to their end; returns the exit code.
    int run(Game& game);

    // A console line, now.
    bool execute(std::string_view line) { return console_.run(line); }

private:
    sh::Result<void> start();
    void begin_exit(int code);
    void stop();
    bool keeps_settings() const;
    void save_settings(bool always = false);
    void choose_directories();
    void open_files();
    void start_log();
    void prepare_crash_notice();
    void choose_first_settings();
    void load_language();
    std::vector<Language> languages() const;
    std::string preferred_language() const;
    void register_commands();
    void follow_settings();
    void frame(double seconds);
    double display_period();
    void events();
    static bool watch_phone(void* self, SDL_Event* event);
    void phone_event(std::uint32_t type);
    void follow_phone();
    bool program_key(const SDL_Event& event);
    void update_focus();
    void update_fly_camera(double seconds);
    void set_fly_camera(bool on);
    std::vector<std::string> complaints(std::string_view category, std::size_t most) const;
    void apply_fullscreen();
    void toggle_fullscreen();
    void screenshot(std::filesystem::path file, bool clean);
    void run_script();
    void draw_progress(float done, const std::string& what);
    void show_error(const std::string& text) const;

    Options options_;
    std::filesystem::path program_dir_, user_dir_, gamedata_dir_, data_dir_;
    sh::config::Config config_;
    Settings settings_;
    sh::vfs::Vfs files_;
    sh::i18n::Strings strings_;
    sh::input::InputSystem input_;
    sh::input::Sampler sampler_;
    sh::audio::Mixer mixer_;
    sh::audio::Output output_;
    std::unique_ptr<sh::gpu::DeviceHost> host_;
    std::unique_ptr<sh::frame::Renderer> renderer_;
    sh::loop::Profiler profiler_;
    sh::loop::TickClock clock_;
    sh::loop::FrameLimiter limiter_;
    sh::loop::FramePacer pacer_;
    sh::loop::FrameTimes times_;
    sh::loop::FrameTimes logged_times_;  // the same for the log, once a minute
    double log_times_after_ = 60.0;
    SettingsReport settings_report_;
    double display_period_ = 0.0;
    int display_wait_ = 0;  // frames until the display is asked again
    sh::devtools::ConsoleOverlay console_;
    sh::devtools::ImGuiLayer panels_;
    sh::devtools::FlyCamera fly_;
    std::unique_ptr<Services> services_;
    Game* game_ = nullptr;

    bool first_start_ = false;
    bool quit_ = false, sdl_ = false, focused_ = true, user_pause_ = false, held_ = false, frame_dirty_ = true;
    bool fly_on_ = false;
    // The phone: in the background nothing is drawn, and other programs may take the sound.
    bool in_background_ = false, wants_sound_ = false, silenced_ = false, may_ask_again_ = false;
    float fly_dx_ = 0.f, fly_dy_ = 0.f;
    int fly_steps_ = 0, single_steps_ = 0;
    double save_after_ = 0.0;  // seconds until changed settings go to the file; 0: nothing to do
    double time_ = 0.0;
    long frame_ = 0;
    std::deque<std::string> script_;  // console lines still to run (--exec, exec)
    int script_wait_ = 0;
    struct Held {
        sh::input::Input input;
        int frames;
    };
    std::vector<Held> held_keys_;
    sh::frame::FrameStats stats_;
};

}  // namespace blasto::app
