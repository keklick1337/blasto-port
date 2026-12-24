#include "app/application.h"

#include "app/game/disc_import.h"
#include "engine/config/config_console.h"
#include "engine/console/instance.h"
#include "engine/crash/crash_handler.h"
#include "engine/desktop/video_driver.h"
#include "engine/desktop/window_icon.h"
#include "engine/devtools/stats_overlay.h"
#include "engine/hooks/hooks_console.h"
#include "engine/log/sh_log.h"
#include "engine/loop/exit_watch.h"
#include "engine/mods/mods_admin.h"
#include "engine/mods/mods_console.h"
#include "engine/platform/phone.h"
#include "engine/version/engine_version.h"
#include "render/rhi/shader_overrides.h"

#include "imgui.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>

namespace blasto::app {

namespace fs = std::filesystem;
using sh::audio::Group;

namespace {

std::string time_stamp() {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    char text[32];
    std::strftime(text, sizeof text, "%Y%m%d-%H%M%S", std::localtime(&now));
    return text;
}

}  // namespace

// Beside the program when it lies in a folder of the player's own (one folder to copy, one to delete), else in the
// user's data directory.
fs::path user_directory(const fs::path& given, const fs::path& program_dir) {
    if (!given.empty()) return fs::absolute(given);
    if (writable(program_dir)) return program_dir;
    // Set but empty means "not set" (XDG Base Directory Specification); SDL would make it the root of the disk.
    if (const char* xdg = SDL_getenv("XDG_DATA_HOME"); xdg && *xdg == '\0')
        SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "XDG_DATA_HOME");
    fs::path found = program_dir;
    if (char* dir = SDL_GetPrefPath(nullptr, "blasto-pc")) {
        found = dir;
        SDL_free(dir);
    }
    return found;
}

Application::Application(Options options)
    : options_(std::move(options)),
      settings_(config_),
      sampler_(input_),
      output_(mixer_),
      clock_(kTicksPerSecond),
      console_(sh::console::global_registry()) {}

Application::~Application() { stop(); }

void Application::choose_directories() {
    const char* base = SDL_GetBasePath();
    program_dir_ = sh::phone::kPhone ? sh::phone::program_folder() : base ? fs::path(base) : fs::current_path();
    if (!program_dir_.has_filename()) program_dir_ = program_dir_.parent_path();
    gamedata_dir_ = program_dir_ / "gamedata";
    user_dir_ = user_directory(options_.user_dir, program_dir_);
    std::error_code ec;
    fs::create_directories(user_dir_, ec);
    data_dir_ = data_directory(program_dir_, user_dir_);
}

void Application::open_files() {
    auto& mods = sh::mods::registry();
    if (!mods.configured()) {
        sh::mods::RegistryConfig c;
        c.dirs = {program_dir_ / "mods"};
        if (user_dir_ != program_dir_) c.dirs.push_back(user_dir_ / "mods");
        c.state_file = user_dir_ / "load_order.json";
        c.base_dir = gamedata_dir_;
        mods.configure(std::move(c));
        if (!mods.plan().mods.empty() || !mods.plan().warnings.empty())
            for (const std::string& line : mods.report(false)) SH_LOG_INFO(FS, "%s", line.c_str());
        else SH_LOG_INFO(FS, "no mods");
        sh::mods::add_reloader("text", [this] { return load_language(), std::string("read again"); });
    }
    files_.clear();
    files_.add_layer(sh::vfs::make_directory_layer(gamedata_dir_, "gamedata"), 0);
    if (data_dir_ != gamedata_dir_) files_.add_layer(sh::vfs::make_directory_layer(data_dir_, "imported"), 1);
    files_.add_layer(sh::vfs::make_lookup_layer(
                         "mods", [&mods](std::string_view path) { return mods.find(path); },
                         [&mods](std::string_view dir) {
                             std::vector<std::string> names;
                             for (const auto* mod : mods.active()) {
                                 std::error_code ec;
                                 for (const auto& e : fs::directory_iterator(mod->candidate.root / dir, ec))
                                     names.push_back(e.path().filename().string());
                             }
                             return names;
                         }),
                     10);
}

void Application::load_language() {
    strings_.base().clear();
    strings_.language().clear();
    const auto read = [&](sh::i18n::Strings::Table& table, const std::string& language) {
        const std::string path = "text/" + language + ".json";
        for (const auto& bytes : files_.read_all(path))
            if (const auto r = sh::i18n::Strings::merge(table, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}); !r)
                SH_LOG_WARN(FS, "%s: %s", path.c_str(), r.error().c_str());
    };
    read(strings_.base(), "en");
    if (settings_.language.get() != "en") read(strings_.language(), settings_.language.get());
    if (renderer_) renderer_->ui_font().prefer(settings_.language.get());
}

std::vector<Language> Application::languages() const {
    constexpr std::string_view kEnd = ".json";
    std::vector<Language> found;
    for (const std::string& file : files_.list("text")) {
        if (!file.ends_with(kEnd)) continue;
        Language language{.code = file.substr(0, file.size() - kEnd.size()), .name = {}};
        sh::i18n::Strings::Table table;
        for (const auto& bytes : files_.read_all("text/" + file))
            (void)sh::i18n::Strings::merge(table, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
        const auto name = table.find("language.name");
        language.name = name != table.end() ? name->second : language.code;
        found.push_back(std::move(language));
    }
    std::stable_partition(found.begin(), found.end(), [](const Language& l) { return l.code == "en"; });
    return found;
}

// Of the languages there are, the one the system asks for first.
std::string Application::preferred_language() const {
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    std::string found = "en";
    for (int i = 0; i < count; ++i) {
        std::string code = locales[i]->language;
        const std::string_view country = locales[i]->country != nullptr ? locales[i]->country : "";
        // Taiwan, Hong Kong and Macau write the traditional characters.
        if (code == "zh" && (country == "TW" || country == "HK" || country == "MO")) code = "zh-Hant";
        if (!files_.exists("text/" + code + ".json")) continue;
        found = code;
        break;
    }
    SDL_free(locales);
    return found;
}

void Application::start_log() {
    if (!options_.log_file.empty()) {
        std::error_code ec;
        fs::create_directories(fs::absolute(options_.log_file).parent_path(), ec);
        if (!ShLog_StartNamedFile(options_.log_file.string().c_str()))
            std::fprintf(stderr, "cannot write the log %s\n", options_.log_file.string().c_str());
    } else if (settings_.log_file.get()) {
        ShLog_StartFile(user_dir_.string().c_str());
    }
    sh::crash::install((user_dir_ / "logs" / "crash.txt").string(), std::string("Blasto PC ") + sh::version::full());
}

void Application::prepare_crash_notice() {
    const std::string log = ShLog_FilePath();
    sh::crash::set_notice("Blasto PC has stopped because of an error of its own. What happened is written in\n" +
                              (log.empty() ? user_dir_ / "logs" / "crash.txt" : fs::absolute(log)).string() +
                              "\nPlease send this file along when you report it. Your saved games are not affected.",
                          !options_.fixed_step && !sh::desktop::headless_video());
}

// What a player of today expects, where the defaults keep a picture that can be compared with the console's.
void Application::choose_first_settings() {
    settings_.language.set(preferred_language());
    if (sh::phone::kPhone) return;  // has its own
    settings_.apply_preset("enhanced");
    // A window for the import, whose screen takes a dropped file; the game then fills the display.
    SDL_Rect usable;
    if (!SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable) || usable.w < 640 || usable.h < 480) return;
    const int width = std::min(usable.w * 3 / 4, usable.h * 3 / 4 * 16 / 9);
    settings_.window_width.set(width);
    settings_.window_height.set(width * 9 / 16);
}

sh::Result<void> Application::start() {
    using R = sh::Result<void>;
    sh::desktop::prepare_video_driver();
    sh::desktop::set_app_identity(sh::version::full());
    choose_directories();
    std::vector<std::string> warnings;
    std::error_code ec;
    first_start_ = !fs::exists(user_dir_ / "config.cfg", ec) && keeps_settings();
    if (auto r = config_.load(user_dir_ / "config.cfg", &warnings); !r) warnings.push_back(r.error());
    if (sh::phone::kPhone && !fs::exists(config_.file(), ec)) settings_.choose_for_phone();
    config_.on_late_warning([](const std::string& text) { SH_LOG_WARN(CONFIG, "%s", text.c_str()); });
    // The game adds settings later: those are set after its init().
    for (const auto& [name, value] : options_.settings)
        if (config_.find(name) != nullptr)
            if (auto r = config_.set(name, value); !r) warnings.push_back("--set " + name + ": " + r.error());
    if (ShLog_ApplySpec(settings_.log.get().c_str()) != 0) warnings.push_back("log: some entries are not understood");
    start_log();
    SH_LOG_INFO(GAME, "Blasto PC %s", sh::version::full());
    if (!writable(user_dir_))
        SH_LOG_WARN(GAME, "cannot write in %s: settings and saved games will not be kept", user_dir_.string().c_str());
    if (!fs::is_directory(gamedata_dir_ / "text", ec) || !fs::is_directory(program_dir_ / "assets", ec))
        SH_LOG_WARN(GAME, "files of the program are missing beside it (gamedata/, assets/): unpack all of it anew");
    for (const std::string& w : warnings) SH_LOG_WARN(CONFIG, "%s", w.c_str());

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) return R::fail(std::string("SDL did not start: ") + SDL_GetError());
    sdl_ = true;
    report_machine();
    SH_LOG_INFO(FS, "program in %s, settings and saves in %s, data in %s", shown_path(program_dir_).c_str(),
                shown_path(user_dir_).c_str(), shown_path(data_dir_).c_str());
    prepare_crash_notice();
    open_files();
    if (first_start_) choose_first_settings();
    load_language();

    sh::rhi::set_shader_log([](int level, const std::string& text) {
        ShLog_Write(SH_LOGCAT_RENDER, level != 0 ? SH_LOGLV_WARN : SH_LOGLV_INFO, "%s", text.c_str());
    });

    sh::rhi::set_shader_file_reader([this](std::string_view path) { return files_.read_text(path); });

    if (sh::phone::kPhone) {
        settings_.renderer.set("vulkan");  // the only one there, and always the whole screen
        settings_.fullscreen.set("desktop");
    }
    const std::string& full = settings_.fullscreen.get();
    auto params = sh::gpu::device_params(settings_.renderer.get(), settings_.window_width.get(),
                                         settings_.window_height.get(), full == "desktop" ? 2 : full == "exclusive" ? 1 : 0,
                                         0);
    params.vulkan_validation = settings_.vulkan_validation.get();
    params.pipeline_cache_dir = (user_dir_ / "cache").string();
    params.game_version = sh::version::full();
    params.raise = !sh::desktop::headless_video();
    host_ = sh::gpu::DeviceHost::create(params);
    if (!host_) return R::fail("No graphics device: OpenGL 3.3 or Vulkan is needed. The log has the details.");
    host_->set_lost_handler([this](const char* where) {
        SH_LOG_ERROR(RENDER, "the graphics device was lost (%s)", where);
        show_error("The graphics device stopped working. The log has the details.");
        quit_ = true;
    });
    (void)sh::desktop::set_window_icon(host_->window(), program_dir_ / "assets" / "icon");
    renderer_ = std::make_unique<sh::frame::Renderer>(*host_);
    renderer_->apply(settings_.frame());
    renderer_->ui_font().prefer(settings_.language.get());

    if (options_.fixed_step) output_.open_silent();
    else output_.open_device(settings_.audio_latency.get());
    settings_.apply_volumes(mixer_);
    if (!options_.audio_capture.empty() && !output_.start_capture(options_.audio_capture))
        SH_LOG_WARN(AUDIO, "cannot write %s", options_.audio_capture.string().c_str());

    // A run that has to be the same every time does not listen to the player's devices.
    if (!options_.fixed_step) input_.start((program_dir_ / "assets" / "gamecontrollerdb.txt").string());
    input_.set_pad_settings(settings_.pads());
    console_.attach(host_->window());
    console_.console().set_history_file(user_dir_ / "console_history.txt");
    if (!panels_.start(host_->window(), *renderer_)) SH_LOG_WARN(RENDER, "no developer panels");
    register_commands();
    follow_settings();
    return R::ok();
}

void Application::follow_settings() {
    config_.on_any_change([this] { frame_dirty_ = true; });
    config_.on_change(settings_.fullscreen, [this] { apply_fullscreen(); });
    config_.on_change(settings_.language, [this] { load_language(); });
    config_.on_change(settings_.log, [this] { (void)ShLog_ApplySpec(settings_.log.get().c_str()); });
}

// A run with settings of its own is a test or a visit: it leaves the file alone.
bool Application::keeps_settings() const { return options_.settings.empty() && !options_.fixed_step; }

void Application::save_settings(bool always) {
    save_after_ = 0.0;
    if (!(always || config_.dirty()) || !keeps_settings()) return;
    if (const auto r = config_.save(); !r) SH_LOG_WARN(CONFIG, "%s", r.error().c_str());
}

// Everything of the player's is written first; from here on nothing may keep the process alive for ever.
void Application::begin_exit(int code) {
    if (sh::loop::ExitWatch::armed()) return;
    if (host_ && settings_.fullscreen.get() == "off" && !sh::desktop::headless_video() && keeps_settings()) {
        int w = 0, h = 0;
        host_->window_size(&w, &h);
        if (w >= 320 && h >= 240 && !(SDL_GetWindowFlags(host_->window()) & SDL_WINDOW_MAXIMIZED)) {
            settings_.window_width.set(w);
            settings_.window_height.set(h);
        }
    }
    save_settings();
    sh::loop::ExitWatch::arm(code);
}

void Application::stop() {
    if (!sdl_) return;
    using sh::loop::ExitWatch;
    ExitWatch::step("sound");
    output_.close();
    mixer_.stop_all();
    ExitWatch::step("controllers");
    input_.stop();
    ExitWatch::step("renderer");
    panels_.stop();
    renderer_.reset();
    ExitWatch::step("graphics device");
    host_.reset();
    ExitWatch::step("SDL");
    SDL_Quit();
    sdl_ = false;
    SH_LOG_INFO(GAME, "ended after %ld frames", frame_);
    ShLog_Shutdown();
}

void Application::show_error(const std::string& text) const {
    SH_LOG_ERROR(GAME, "%s", text.c_str());
    if (sh::desktop::headless_video()) return;
    sh::loop::ExitWatch::hold();
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Blasto PC", text.c_str(), host_ ? host_->window() : nullptr);
}

int Application::run(Game& game) {
    if (const auto r = start(); !r) {
        show_error(r.error());
        begin_exit(1);
        stop();
        return 1;
    }
    if (sh::phone::kPhone) SDL_AddEventWatch(&Application::watch_phone, this);
    services_ = std::make_unique<Services>(Services{
        .program_dir = program_dir_,
        .user_dir = user_dir_,
        .gamedata_dir = gamedata_dir_,
        .data_dir = data_dir_,
        .launch = options_.launch,
        .first_start = first_start_,
        .config = config_,
        .files = files_,
        .mods = sh::mods::registry(),
        .hooks = sh::hooks::bus(),
        .commands = console_.console().registry(),
        .strings = strings_,
        .input = input_,
        .audio = mixer_,
        .renderer = *renderer_,
        .profiler = profiler_,
        .clock = clock_,
        .panels = panels_,
        .aids = {.paused = [this] { return user_pause_; },
                 .pause = [this](bool on) { user_pause_ = on; },
                 .step = [this](int ticks) { user_pause_ = true, single_steps_ += ticks; },
                 .flying = [this] { return fly_on_; },
                 .fly = [this](bool on) { set_fly_camera(on); },
                 .fly_pose = [this] { return CameraPose{fly_.position(), fly_.yaw(), fly_.pitch(), fly_.speed()}; },
                 .complaints = [this](std::string_view category, std::size_t most) { return complaints(category, most); }},
        .script_layers =
            [this](const std::string& path) {
                std::vector<std::string> warnings;
                std::error_code ec;
                fs::path mods;  // any existing folder of the registry stands for all of them
                for (const fs::path& dir : sh::mods::registry().config().dirs)
                    if (mods.empty() && fs::is_directory(dir, ec)) mods = dir;
                auto layers = sh::mods::lua_layers(mods, gamedata_dir_, path, warnings);
                for (const std::string& w : warnings) SH_LOG_WARN(SCRIPT, "%s", w.c_str());
                return layers;
            },
        .languages = [this] { return languages(); },
        .reload_files = [this] { open_files(); load_language(); },
        .apply_preset = [this](const std::string& name) { return settings_.apply_preset(name); },
        .quit = [this] { quit_ = true; },
        .progress = [this](float done, const std::string& what) { draw_progress(done, what); },
    });
    int code = 0;
    if (const auto r = game.init(*services_); !r) {
        show_error(r.error());
        code = 1;
    } else {
        game_ = &game;
        input_.load_bindings(config_);
        for (const auto& [name, value] : options_.settings)
            if (auto r = config_.set(name, value); !r) SH_LOG_WARN(CONFIG, "--set %s: %s", name.c_str(), r.error().c_str());
        if (!options_.fixed_step && options_.settings.empty())
            if (std::error_code ec; !fs::exists(config_.file(), ec)) save_settings(true);
        report_display(host_->window());
        settings_report_.begin(config_);
        script_.assign(options_.commands.begin(), options_.commands.end());
        clock_.reset();
        std::uint64_t last = sh::loop::now_ns();
        while (!quit_) {
            const std::uint64_t now = sh::loop::now_ns();
            const double real = static_cast<double>(now - last) * 1e-9;
            last = now;
            times_.add(real);
            if (!options_.fixed_step && !in_background_) {
                logged_times_.add(real);
                if ((log_times_after_ -= real) <= 0.0) {
                    log_times_after_ = 60.0;
                    SH_LOG_INFO(RENDER, "%s", logged_times_.report().c_str());
                }
            }
            pacer_.set_period(display_period());
            frame(options_.fixed_step ? 1.0 / 60.0 : std::min(pacer_.step(real), 0.25));
            if (options_.frames > 0 && frame_ >= options_.frames) quit_ = true;
        }
    }
    game_ = nullptr;
    begin_exit(code);
    sh::loop::ExitWatch::step("game");
    if (code == 0) game.shutdown();
    SDL_RemoveEventWatch(&Application::watch_phone, this);
    services_.reset();
    stop();
    return code;
}

// Of the display while pictures wait for it, else 0.
double Application::display_period() {
    if (settings_.vsync.get() == "off" || sh::desktop::headless_video()) return 0.0;
    if (display_wait_-- > 0) return display_period_;
    display_wait_ = 60;  // the window may be on another one now
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(host_->window()));
    double rate = mode != nullptr ? static_cast<double>(mode->refresh_rate) : 0.0;
    if (const int cap = settings_.fps_cap.get(); cap > 0 && cap < rate) rate = 0.0;
    return display_period_ = rate > 1.0 ? 1.0 / rate : 0.0;
}

void Application::frame(double seconds) {
    profiler_.begin_frame();
    ShLog_SetFrame(static_cast<unsigned>(frame_));
    Sh_LogPeriodicFlush();
    {
        const sh::loop::ProfileScope scope(profiler_, "events");
        events();
        run_script();
        update_focus();
        follow_phone();
        update_fly_camera(seconds);
        if (frame_dirty_) {
            frame_dirty_ = false;
            settings_report_.follow(config_);
            save_after_ = 2.0;  // the player may still be turning a dial
            renderer_->apply(settings_.frame());
            settings_.apply_volumes(mixer_);
            if (silenced_) mixer_.set_master_volume(0.f);
            input_.set_pad_settings(settings_.pads());
            limiter_.set_cap(settings_.fps_cap.get());
            console_.set_enabled(settings_.console_enabled.get());
            console_.set_scale(settings_.console_scale.get());
        }
    }
    game_->frame_input(held_ ? 0.0 : seconds);
    {
        const sh::loop::ProfileScope scope(profiler_, "ticks");
        int ticks = clock_.advance(seconds);
        if (single_steps_ > 0) ticks = std::exchange(single_steps_, 0);
        for (int i = 0; i < ticks; ++i) {
            std::array<sh::input::Snapshot, sh::input::kPlayers> snapshots;
            for (int p = 0; p < input_.players(); ++p) snapshots[static_cast<std::size_t>(p)] = sampler_.sample(p);
            game_->tick(snapshots);
        }
    }
    if (!held_) time_ += seconds;
    if (save_after_ > 0.0 && (save_after_ -= seconds) <= 0.0) save_settings();
    output_.advance(seconds);
    console_.update(seconds);
    ++frame_;
    const bool last = options_.frames > 0 && frame_ == options_.frames;
    if (last && !options_.screenshot.empty()) renderer_->capture_png(options_.screenshot);

    if (!in_background_ && renderer_->begin_frame()) {
        {
            const sh::loop::ProfileScope scope(profiler_, "render");
            FrameInfo info;
            info.alpha = user_pause_ ? 1.f : clock_.alpha();
            info.seconds = held_ ? 0.0 : seconds;
            info.real_seconds = seconds;
            info.time = time_;
            const sh::gfx::Mat4 view = fly_.view();
            if (fly_on_) info.fly_view = &view;
            game_->render(info);
        }
        const sh::loop::ProfileScope scope(profiler_, "overlays");
        const int level = settings_.show_fps.get();
        if (level > 0) {
            std::vector<std::string> lines;
            if (level >= 2) {
                lines.push_back("tick " + std::to_string(clock_.count()) + "  voices " + std::to_string(mixer_.voices()));
                for (std::string& line : game_->debug_lines()) lines.push_back(std::move(line));
            }
            sh::devtools::draw_stats(*renderer_, profiler_, stats_, level, lines);
        }
        panels_.draw();
        console_.draw(*renderer_);
    }
    {
        const sh::loop::ProfileScope scope(profiler_, "present");
        if (quit_ || last) {  // a driver can wait for ever in this one too
            begin_exit(0);
            sh::loop::ExitWatch::step("last picture");
        }
        if (!in_background_) renderer_->end_frame();
        stats_ = renderer_->take_stats();
        if (!options_.fixed_step) limiter_.wait();
    }
    profiler_.end_frame();
}

void Application::events() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_WINDOW_CLOSE_REQUESTED: quit_ = quit_ || game_->may_quit(); continue;
            case SDL_EVENT_WINDOW_FOCUS_LOST: focused_ = false; break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED: focused_ = true; break;
            case SDL_EVENT_FINGER_DOWN: may_ask_again_ = true; break;
            default: break;
        }
        if (console_.handle(e) || panels_.handle(e) || program_key(e)) continue;
        if (fly_on_ && !game_->debug_menu_open()) {
            if (e.type == SDL_EVENT_MOUSE_MOTION) fly_dx_ += e.motion.xrel, fly_dy_ += e.motion.yrel;
            else if (e.type == SDL_EVENT_MOUSE_WHEEL) fly_steps_ += static_cast<int>(std::lround(e.wheel.y));
        }
        input_.handle(e);
        game_->handle_event(e);
    }
    for (Held& h : held_keys_)
        if (--h.frames <= 0) input_.inject(h.input, false);
    std::erase_if(held_keys_, [](const Held& h) { return h.frames <= 0; });
    const bool flies = fly_on_ && !game_->debug_menu_open(), taken = console_.open() || flies;
    input_.set_keyboard_captured(taken || panels_.has_workspace());
    input_.set_mouse_captured(taken || panels_.visible());
    const bool looks = panels_.visible() ? panels_.wants_mouse_look() : flies || game_->wants_mouse_look();
    input_.set_mouse_look(host_->window(), focused_ && !console_.open() && looks);
}

bool Application::program_key(const SDL_Event& e) {
    if (e.type != SDL_EVENT_KEY_DOWN || e.key.repeat) return false;
    if (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)) return toggle_fullscreen(), true;
    switch (e.key.scancode) {
        case SDL_SCANCODE_F2:
            if ((e.key.mod & SDL_KMOD_SHIFT) != 0 || !game_->toggle_editor()) panels_.set_visible(!panels_.visible());
            return true;
        case SDL_SCANCODE_F5: return game_->stop_trying();
        case SDL_SCANCODE_F3: settings_.show_fps.set((settings_.show_fps.get() + 1) % 4); return true;
        case SDL_SCANCODE_F4:
            if ((e.key.mod & SDL_KMOD_ALT) != 0 || panels_.has_workspace()) return false;
            set_fly_camera(!fly_on_);
            return true;
        case SDL_SCANCODE_F6: user_pause_ = !user_pause_; return true;
        case SDL_SCANCODE_F7: user_pause_ = true; ++single_steps_; return true;
        case SDL_SCANCODE_F10: return game_->toggle_debug_menu();
        case SDL_SCANCODE_F11: toggle_fullscreen(); return true;
        case SDL_SCANCODE_F12: screenshot({}, (e.key.mod & SDL_KMOD_SHIFT) != 0); return true;
        default: return false;
    }
}

// Unattended runs have no focus to lose.
void Application::update_focus() {
    const bool away = !focused_ && settings_.pause_unfocused.get() && !options_.fixed_step && !sh::desktop::headless_video();
    const bool hold = away || user_pause_;
    if (hold == held_) return;
    held_ = hold;
    clock_.set_paused(hold);
    for (const Group g : {Group::Effects, Group::Music, Group::Speech, Group::Movie}) mixer_.pause_group(g, hold);
}

// These never reach the queue, only who watches: SDL calls from inside events(), and stops the program there until it
// is in front again.
bool Application::watch_phone(void* self, SDL_Event* event) {
    switch (event->type) {
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
        case SDL_EVENT_DID_ENTER_FOREGROUND:
        case SDL_EVENT_LOW_MEMORY: static_cast<Application*>(self)->phone_event(event->type); break;
        default: break;
    }
    return true;
}

void Application::phone_event(std::uint32_t type) {
    if (type == SDL_EVENT_LOW_MEMORY) {
        if (!in_background_) SH_LOG_WARN(GAME, "the system is short of memory");  // said of every program put aside
        return;
    }
    in_background_ = type == SDL_EVENT_WILL_ENTER_BACKGROUND;
    SH_LOG_INFO(GAME, in_background_ ? "into the background" : "back in the foreground");
    if (!in_background_) return;
    follow_phone();  // gives the sound back
    input_.release_all();
    if (game_) game_->go_away();
    save_settings();
    ShLog_Flush();
}

// Asks for the sound when something is to be heard, and is silent while a call has it. Who has lost it for good, to
// a music player, gets it back with the next touch.
void Application::follow_phone() {
    if (!sh::phone::kPhone) return;
    using sh::phone::SoundFocus;
    const bool wants = !in_background_ && settings_.volume_master.get() > 0;
    if (wants != wants_sound_) {
        wants_sound_ = wants;
        if (wants) sh::phone::ask_for_sound();
        else sh::phone::give_sound_back();
    }
    if (wants && std::exchange(may_ask_again_, false) && sh::phone::sound_focus() == SoundFocus::Lost)
        sh::phone::ask_for_sound();
    const bool silenced = wants && sh::phone::sound_focus() != SoundFocus::Held;
    if (silenced != silenced_) {
        silenced_ = silenced;
        SH_LOG_INFO(AUDIO, silenced ? "another program has the sound" : "the sound is back");
        if (silenced && game_) game_->interrupt();
        mixer_.set_master_volume(silenced ? 0.f : static_cast<float>(settings_.volume_master.get()) / 100.f);
    }
    for (std::string& line : sh::phone::take_console_lines()) script_.push_back(std::move(line));
    if (!in_background_) sh::phone::ask_refresh_rate(host_->window(), settings_.fps_cap.get());
}

void Application::set_fly_camera(bool on) {
    if (on == fly_on_) return;
    if (on) {
        const auto pose = game_ ? game_->camera_pose() : std::nullopt;
        if (!pose) {
            SH_LOG_INFO(GAME, "no camera to leave here");
            return;
        }
        fly_.start(pose->position, pose->yaw, pose->pitch, pose->speed);
    }
    fly_on_ = on;
    fly_dx_ = fly_dy_ = 0.f;
    fly_steps_ = 0;
}

void Application::update_fly_camera(double seconds) {
    if (!fly_on_) return;
    sh::devtools::FlyInput in;
    if (!console_.open() && !(game_ && game_->debug_menu_open())) {
        const bool* keys = SDL_GetKeyboardState(nullptr);
        const auto way = [keys](SDL_Scancode plus, SDL_Scancode minus) {
            return static_cast<float>(keys[plus]) - static_cast<float>(keys[minus]);
        };
        in.forward = way(SDL_SCANCODE_W, SDL_SCANCODE_S);
        in.right = way(SDL_SCANCODE_D, SDL_SCANCODE_A);
        in.up = way(SDL_SCANCODE_E, SDL_SCANCODE_Q);
        in.fast = keys[SDL_SCANCODE_LSHIFT];
        in.slow = keys[SDL_SCANCODE_LCTRL];
    }
    const float turn = 0.0022f * settings_.mouse_sensitivity.get();
    in.turn_x = std::exchange(fly_dx_, 0.f) * turn;
    in.turn_y = -std::exchange(fly_dy_, 0.f) * turn;
    in.speed_steps = std::exchange(fly_steps_, 0);
    fly_.update(in, static_cast<float>(seconds));
}

// Warnings and errors of one category that the console still has.
std::vector<std::string> Application::complaints(std::string_view category, std::size_t most) const {
    std::vector<std::string> found;
    const auto& lines = console_.console().lines();
    for (auto line = lines.rbegin(); line != lines.rend() && found.size() < most; ++line) {
        const bool complains = line->level == sh::console::Level::Error || line->level == sh::console::Level::Warn;
        if (complains && line->text.find(category) != std::string::npos) found.push_back(line->text);
    }
    return found;
}

void Application::apply_fullscreen() {
    SDL_Window* w = host_->window();
    const std::string& mode = settings_.fullscreen.get();
    if (mode == "exclusive") {
        SDL_DisplayMode closest;
        const SDL_DisplayID display = SDL_GetDisplayForWindow(w);
        const SDL_DisplayMode* desktop = SDL_GetDesktopDisplayMode(display);
        const bool found = desktop && SDL_GetClosestFullscreenDisplayMode(display, desktop->w, desktop->h,
                                                                          desktop->refresh_rate, true, &closest);
        SDL_SetWindowFullscreenMode(w, found ? &closest : nullptr);
    } else {
        SDL_SetWindowFullscreenMode(w, nullptr);
    }
    if (!SDL_SetWindowFullscreen(w, mode != "off")) SH_LOG_WARN(RENDER, "fullscreen: %s", SDL_GetError());
    host_->reset();
}

void Application::toggle_fullscreen() { settings_.fullscreen.set(settings_.fullscreen.get() == "off" ? "desktop" : "off"); }

void Application::screenshot(fs::path file, bool clean) {
    if (file.empty()) {
        const fs::path dir = user_dir_ / "screenshots";
        std::error_code ec;
        fs::create_directories(dir, ec);
        const std::string stem = "blasto-" + time_stamp();
        file = dir / (stem + ".png");
        for (int n = 2; fs::exists(file); ++n) file = dir / (stem + "-" + std::to_string(n) + ".png");
    }
    renderer_->capture_png(std::move(file), clean);
}

// Lines wait for the ones before them: `wait` holds the queue for some frames.
void Application::run_script() {
    if (script_wait_ > 0) {
        --script_wait_;
        return;
    }
    while (!script_.empty() && script_wait_ == 0 && !quit_) {
        const std::string line = std::move(script_.front());
        script_.pop_front();
        (void)console_.run(line);
    }
}

void Application::draw_progress(float done, const std::string& what) {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_EVENT_QUIT) quit_ = true;
    console_.update(0.0);
    if (renderer_->begin_frame()) {
        auto& c = renderer_->canvas();
        c.fill({0.02f, 0.03f, 0.06f, 1.f});
        sh::draw2d::TextStyle style;
        style.size = 9.f;
        style.align = sh::draw2d::Align::Center;
        style.color = sh::draw2d::Color::rgb(0xD8E0F0);
        c.text(renderer_->ui_font(), 160.f, 108.f, what, style);
        c.frame({70.f, 124.f, 180.f, 7.f}, 0.75f, sh::draw2d::Color::rgb(0x8090B0));
        c.rect({72.f, 126.f, 176.f * std::clamp(done, 0.f, 1.f), 3.f}, sh::draw2d::Color::rgb(0xF0A030));
    }
    renderer_->end_frame();
}

void Application::register_commands() {
    using namespace sh::console;
    Registry& r = console_.console().registry();
    sh::config::register_config_commands(config_, r);
    sh::mods::register_console_commands(r);
    sh::hooks::register_console_commands(r);
    const auto add = [&r](CommandSpec spec) {
        spec.group = spec.group.empty() ? "program" : spec.group;
        const std::string name = spec.name;
        if (const auto added = r.add(std::move(spec)); !added) SH_LOG_ERROR(CONSOLE, "%s: %s", name.c_str(), added.error().c_str());
    };
    const auto ok = [] { return sh::Result<void>::ok(); };

    add({.name = "quit", .aliases = {"exit"}, .help = "Ends the program.", .run = [this, ok](Context&, const Args&) {
             quit_ = true;
             return ok();
         }});
    add({.name = "version", .help = "The program's version.", .run = [ok](Context& c, const Args&) {
             c.out.info(std::string("Blasto PC ") + sh::version::full());
             return ok();
         }});
    add({.name = "screenshot",
         .help = "Saves the next frame as a PNG.",
         .args = {{.name = "file", .optional = true, .help = "default: a new file in screenshots/"},
                  {.name = "clean", .type = ArgType::Enum, .optional = true, .help = "without console and panels",
                   .values = {"clean"}}},
         .run = [this, ok](Context&, const Args& a) {
             screenshot(a.str(0), a.has(1));
             return ok();
         }});
    add({.name = "wait",
         .help = "Holds the lines after it (--exec, exec) for some frames.",
         .args = {{.name = "frames", .type = ArgType::Int}},
         .run = [this, ok](Context&, const Args& a) {
             script_wait_ = static_cast<int>(std::clamp(a.integer(0), 0LL, 1000000LL));
             return ok();
         }});
    add({.name = "exec",
         .help = "Runs the console lines of a file; '#' starts a comment.",
         .args = {{.name = "file", .type = ArgType::Rest}},
         .run = [this, ok](Context&, const Args& a) {
             fs::path file = a.joined(0);
             if (file.is_relative() && !fs::exists(file)) file = user_dir_ / file;
             if (!fs::exists(file)) return sh::Result<void>::fail("no such file: " + a.joined(0));
             std::vector<std::string> lines;
             std::ifstream in(file);
             for (std::string line; std::getline(in, line);)
                 if (const auto at = line.find_first_not_of(" \t\r"); at != std::string::npos && line[at] != '#')
                     lines.push_back(line);
             script_.insert(script_.begin(), lines.begin(), lines.end());
             return ok();
         }});
    add({.name = "key",
         .help = "Holds an input as if pressed: key Space 10",
         .args = {{.name = "input", .help = "a binding: Space, Mouse1; quote names with spaces"},
                  {.name = "frames", .type = ArgType::Int, .optional = true, .help = "2 when left out"}},
         .run = [this, ok](Context&, const Args& a) {
             const auto parsed = sh::input::parse_bindings(a.str(0));
             if (!parsed) return sh::Result<void>::fail(parsed.error());
             for (const auto& b : parsed.value()) {
                 input_.inject(b.first, true);
                 held_keys_.push_back({b.first, static_cast<int>(a.integer(1, 2)) + 1});
             }
             return ok();
         }});
    add({.name = "mouse",
         .help = "Moves the mouse as if by hand, for the view.",
         .args = {{.name = "right", .type = ArgType::Float}, {.name = "down", .type = ArgType::Float, .optional = true}},
         .run = [this, ok](Context&, const Args& a) {
             input_.inject_motion(static_cast<float>(a.number(0)), static_cast<float>(a.number(1)));
             return ok();
         }});
    add({.name = "pointer",
         .help = "Puts the mouse pointer at a place of the window, for the menus; key Mouse1 clicks there.",
         .args = {{.name = "x", .type = ArgType::Float}, {.name = "y", .type = ArgType::Float}},
         .run = [this, ok](Context&, const Args& a) {
             SDL_Event event{};
             event.type = SDL_EVENT_MOUSE_MOTION;
             event.motion.windowID = SDL_GetWindowID(host_->window());
             event.motion.x = static_cast<float>(a.number(0));
             event.motion.y = static_cast<float>(a.number(1));
             SDL_PushEvent(&event);
             return ok();
         }});
    add({.name = "finger",
         .help = "A finger on the screen, for the controls of a touch screen: finger 1 down 0.8 0.7, finger 1 up.",
         .args = {{.name = "number", .type = ArgType::Int},
                  {.name = "what", .type = ArgType::Enum, .values = {"down", "move", "up"}},
                  {.name = "x", .type = ArgType::Float, .optional = true, .help = "0..1 of the window"},
                  {.name = "y", .type = ArgType::Float, .optional = true}},
         .run = [this, ok](Context&, const Args& a) {
             SDL_Event event{};
             event.type = a.str(1) == "down"   ? SDL_EVENT_FINGER_DOWN
                          : a.str(1) == "move" ? SDL_EVENT_FINGER_MOTION
                                               : SDL_EVENT_FINGER_UP;
             event.tfinger.windowID = SDL_GetWindowID(host_->window());
             event.tfinger.fingerID = static_cast<SDL_FingerID>(a.integer(0)) + 1000;
             event.tfinger.x = static_cast<float>(a.number(2));
             event.tfinger.y = static_cast<float>(a.number(3));
             SDL_PushEvent(&event);
             return ok();
         }});
    add({.name = "window",
         .help = "Sets the size of the window.",
         .args = {{.name = "width", .type = ArgType::Int}, {.name = "height", .type = ArgType::Int}},
         .run = [this, ok](Context&, const Args& a) {
             const auto size = [&](int i) {
                 return static_cast<int>(std::clamp(a.integer(static_cast<std::size_t>(i)), 1LL, 16384LL));
             };
             if (!SDL_SetWindowSize(host_->window(), size(0), size(1))) return sh::Result<void>::fail(SDL_GetError());
             return ok();
         }});
    add({.name = "fullscreen", .help = "Switches between the window and the whole screen.",
         .run = [this, ok](Context&, const Args&) {
             toggle_fullscreen();
             return ok();
         }});
    add({.name = "preset",
         .help = "Sets the picture's look.",
         .args = {{.name = "name", .type = ArgType::Enum, .values = {"original", "enhanced", "cinematic", "crt"}}},
         .run = [this, ok](Context&, const Args& a) {
             return settings_.apply_preset(a.str(0)) ? ok() : sh::Result<void>::fail("no such preset");
         }});
    add({.name = "pause", .help = "Stops and continues the ticks (F6).", .group = "debug",
         .run = [this, ok](Context& c, const Args&) {
             user_pause_ = !user_pause_;
             c.out.info(user_pause_ ? "paused" : "running");
             return ok();
         }});
    add({.name = "step", .help = "Runs some ticks while paused (F7: one).", .group = "debug",
         .args = {{.name = "ticks", .type = ArgType::Int, .optional = true}},
         .run = [this, ok](Context&, const Args& a) {
             user_pause_ = true;
             single_steps_ += static_cast<int>(std::clamp(a.integer(0, 1), 1LL, 100000LL));
             return ok();
         }});
    add({.name = "speed", .help = "Speed of the game: 0.05 to 20.", .group = "debug",
         .args = {{.name = "factor", .type = ArgType::Float, .optional = true}},
         .run = [this, ok](Context& c, const Args& a) {
             if (a.has(0)) clock_.set_speed(a.number(0));
             c.out.info("speed " + std::to_string(clock_.speed()));
             return ok();
         }});
    add({.name = "fly",
         .help = "The free camera (F4): W A S D, Q and E, mouse, wheel for the speed, Shift and Ctrl.",
         .group = "debug",
         .args = {{.name = "x", .type = ArgType::Float, .optional = true, .help = "puts it there"},
                  {.name = "y", .type = ArgType::Float, .optional = true},
                  {.name = "z", .type = ArgType::Float, .optional = true},
                  {.name = "yaw", .type = ArgType::Float, .optional = true, .help = "degrees"},
                  {.name = "pitch", .type = ArgType::Float, .optional = true, .help = "degrees"}},
         .run = [this, ok](Context& c, const Args& a) {
             if (!a.has(0)) {
                 set_fly_camera(!fly_on_);
             } else {
                 if (!a.has(2)) return sh::Result<void>::fail("x y z [yaw pitch]");
                 set_fly_camera(true);
                 constexpr double kRadians = 3.14159265358979 / 180.0;
                 fly_.start({static_cast<float>(a.number(0)), static_cast<float>(a.number(1)), static_cast<float>(a.number(2))},
                            static_cast<float>(a.number(3) * kRadians), static_cast<float>(a.number(4) * kRadians),
                            fly_.speed());
                 fly_on_ = true;
             }
             const auto p = fly_.position();
             if (fly_on_)
                 c.out.info("fly " + std::to_string(p.x) + " " + std::to_string(p.y) + " " + std::to_string(p.z) + " " +
                            std::to_string(fly_.yaw() * 57.29578f) + " " + std::to_string(fly_.pitch() * 57.29578f));
             return ok();
         }});
    add({.name = "frametimes", .help = "How evenly the pictures came since the last time it was asked.", .group = "debug",
         .run = [this, ok](Context& c, const Args&) {
             c.out.info(times_.report());
             return ok();
         }});
    add({.name = "panels", .help = "Shows or hides the developer panels (Shift+F2).", .group = "debug",
         .run = [this, ok](Context&, const Args&) {
             panels_.set_visible(!panels_.visible());
             return ok();
         }});
    add({.name = "wireframe", .help = "Draws the edges of the triangles only.", .group = "debug",
         .args = {{.name = "on", .type = ArgType::Bool}},
         .run = [this, ok](Context&, const Args& a) {
             renderer_->meshes().set_wireframe(a.boolean(0));
             return ok();
         }});
    add({.name = "crash", .help = "Ends the program with a fault, to see the report it leaves in the log.", .group = "debug",
         .args = {{.name = "kind", .type = ArgType::Enum, .optional = true, .values = {"fault", "abort", "exception"}}},
         .run = [](Context&, const Args& a) -> sh::Result<void> { sh::crash::provoke(a.has(0) ? a.str(0) : "fault"); }});
    add({.name = "gpu", .help = "The graphics device.", .group = "debug", .run = [this, ok](Context& c, const Args&) {
             const auto& caps = host_->caps();
             c.out.info(std::string(sh::gpu::backend_name(host_->backend())) + ": " + caps.adapter + ", " + caps.version);
             return ok();
         }});
    add({.name = "console", .help = "Opens or closes the console.", .run = [this, ok](Context&, const Args&) {
             console_.set_open(!console_.open());
             return ok();
         }});

    panels_.add_panel("Frame", [this] {
        ImGui::Text("%.1f fps  %.2f ms  worst %.2f ms", profiler_.fps(), profiler_.frame_ms(), profiler_.worst_ms());
        const auto& history = profiler_.history();
        ImGui::PlotLines("##frames", history.data(), static_cast<int>(history.size()), 0, nullptr, 0.f, 33.3f, {-1.f, 60.f});
        ImGui::Text("%u draws, %llu triangles", stats_.scene.draws,
                    static_cast<unsigned long long>(stats_.scene.triangles));
        for (const auto& s : profiler_.sections())
            ImGui::Text("%*s%-14s %6.2f ms, peak %6.2f", s.depth * 2, "", s.name.c_str(), s.ms, s.peak);
        double speed = clock_.speed();
        float value = static_cast<float>(speed);
        if (ImGui::SliderFloat("speed", &value, 0.05f, 4.f)) clock_.set_speed(value);
        ImGui::Checkbox("pause", &user_pause_);
    });
    panels_.add_panel("Settings", [this] {
        for (sh::config::Variable* v : config_.variables()) {
            if (v->name().starts_with("bind_")) continue;
            ImGui::PushID(v);
            if (auto* b = dynamic_cast<sh::config::BoolVar*>(v)) {
                bool on = b->get();
                if (ImGui::Checkbox(v->name().c_str(), &on)) b->set(on);
            } else if (auto* n = dynamic_cast<sh::config::IntVar*>(v)) {
                int i = n->get();
                if (ImGui::SliderInt(v->name().c_str(), &i, n->minimum(), n->maximum())) n->set(i);
            } else if (auto* f = dynamic_cast<sh::config::FloatVar*>(v)) {
                float x = f->get();
                if (ImGui::SliderFloat(v->name().c_str(), &x, f->minimum(), f->maximum())) f->set(x);
            } else if (const auto choices = v->choices(); !choices.empty()) {
                if (ImGui::BeginCombo(v->name().c_str(), v->text().c_str())) {
                    for (const std::string& c : choices)
                        if (ImGui::Selectable(c.c_str(), c == v->text())) (void)v->parse(c);
                    ImGui::EndCombo();
                }
            } else {
                ImGui::Text("%s = %s", v->name().c_str(), v->text().c_str());
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", v->help().c_str());
            ImGui::PopID();
        }
    });
}

}  // namespace blasto::app
