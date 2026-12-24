// What the program runs: the main loop (application.h) owns the window, the devices and the clock and calls a Game.
//
// The order of a frame:
//   events            the console and the developer panels take theirs, the rest goes to InputSystem and handle_event()
//   frame_input()     once: the turn of the view, which every picture shows and the next tick takes over
//   tick()            0..5 times: 30 a second, always the same step; the only place where the game's state changes
//   render()          once: draws the state between the last two ticks (FrameInfo::alpha)
//   overlays, post-processing, present
//
// Everything runs on the main thread. init() may take long: call Services::progress between its steps.
#pragma once

#include "audio/output.h"
#include "engine/config/config.h"
#include "engine/console/registry.h"
#include "engine/devtools/imgui_layer.h"
#include "engine/hooks/hook_bus.h"
#include "engine/loop/profiler.h"
#include "engine/loop/tick_clock.h"
#include "engine/mods/mods.h"
#include "engine/mods/registry.h"
#include "engine/vfs/vfs.h"
#include "i18n/strings.h"
#include "input/input.h"
#include "render/frame/renderer.h"

#include <array>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

union SDL_Event;

namespace blasto::app {

inline constexpr double kTicksPerSecond = 30.0;

// The command line (options.h) as far as it concerns the game.
struct LaunchOptions {
    std::filesystem::path image;  // --image: the disc image (.cue, .bin, ...); empty: look for one
    std::string level;            // --level: start in this level
    bool editor = false;          // --editor: the level editor (docs/EDITOR.md)
    std::string mod;              // --mod: takes what is saved in it
    int players = 1;              // --players: on one screen (docs/MULTIPLAYER.md)
    // Unattended runs, for comparisons with the oracle (docs/ORACLE.md).
    std::filesystem::path input;  // --input: what the player does, tick by tick
    std::vector<std::filesystem::path> other_inputs;  // --input again: of the second player and so on
    std::filesystem::path trace;  // --trace: a line of JSON for each tick; "-" = the standard output
    bool trace_full = false;      // --trace-full: every field of every actor
    int ticks = 0;                // --ticks: the program ends after so many; 0 = never
    // --shot every:K DIR, --shot at:N DIR: pictures of ticks as DIR/00030.png
    int shot_every = 0, shot_at = 0;
    std::filesystem::path shot_dir;
};

// Where a camera is: world space of mesh3d (+Y up; yaw 0 looks along -Z).
struct CameraPose {
    sh::gfx::Vec3 position;
    float yaw = 0.f, pitch = 0.f;
    float speed = 1.f;  // units a second
};

// What the program itself has for a developer, for the debug menu of the game: the same as its keys.
struct ProgramAids {
    std::function<bool()> paused;               // F6
    std::function<void(bool on)> pause;
    std::function<void(int ticks)> step;        // while it is paused
    std::function<bool()> flying;               // F4
    std::function<void(bool on)> fly;
    std::function<CameraPose()> fly_pose;       // the last one when it is off
    std::function<std::vector<std::string>(std::string_view category, std::size_t most)> complaints;  // of the log, the newest first
};

// A language of the texts: one file gamedata/text/<code>.json, of the program or of a mod.
struct Language {
    std::string code;
    std::string name;  // in the language itself
};

struct Services {
    std::filesystem::path program_dir;   // the exe's: gamedata/, mods/, assets
    std::filesystem::path user_dir;      // config.cfg, saves, logs, screenshots: program_dir when it can be written to
    std::filesystem::path gamedata_dir;  // <program_dir>/gamedata
    std::filesystem::path data_dir;      // holds convert/: gamedata_dir, or <user_dir>/gamedata when that is read-only
    LaunchOptions launch;
    bool first_start = false;            // there was no config.cfg yet, and somebody is there to play

    sh::config::Config& config;
    sh::vfs::Vfs& files;                 // gamedata/ under the enabled mods: files.read("convert/textures/...")
    sh::mods::Registry& mods;
    sh::hooks::Bus& hooks;
    sh::console::Registry& commands;     // add the game's commands in init()
    sh::i18n::Strings& strings;
    sh::input::InputSystem& input;       // add the game's actions in init(); bindings are loaded after it
    sh::audio::Mixer& audio;
    sh::frame::Renderer& renderer;
    sh::loop::Profiler& profiler;
    sh::loop::TickClock& clock;
    sh::devtools::ImGuiLayer& panels;
    ProgramAids aids;

    // The base file and the enabled mods' copies of a script, for script::State::run_layers().
    std::function<sh::mods::LuaLayers(const std::string& path)> script_layers;
    std::function<std::vector<Language>()> languages;                    // English first
    std::function<void()> reload_files;                                  // after new files were written (the import)
    std::function<bool(const std::string& name)> apply_preset;           // of the post-processing settings
    std::function<void()> quit;                                          // after this frame
    std::function<void(float done, const std::string& what)> progress;   // draws a loading screen (0..1) now
};

struct FrameInfo {
    float alpha = 1.f;       // 0 = the state before the last tick, 1 = after it
    double seconds = 0.0;    // since the last frame, for effects of the picture only; 0 while the time stands (F6)
    double real_seconds = 0.0;  // the same while the time stands
    double time = 0.0;       // since the start
    // The developer's fly camera, when it is on: use it instead of the game's camera.
    const sh::gfx::Mat4* fly_view = nullptr;
};

class Game {
public:
    virtual ~Game() = default;

    // A failure ends the program with the message.
    virtual sh::Result<void> init(Services& services) = 0;
    // Once in each frame, after the events and before the ticks: what has to follow the hand faster than the ticks do.
    virtual void frame_input(double /*seconds*/) {}
    // One step of the simulation. `input` holds the actions of each player since the last tick; none is pressed while
    // the console or a panel has the keyboard.
    virtual void tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) = 0;
    // Draws into services.renderer: draw_scene(), canvas(). Not called while the window is minimised.
    virtual void render(const FrameInfo& frame) = 0;
    // The window and the devices still exist.
    virtual void shutdown() {}

    virtual void handle_event(const SDL_Event&) {}
    // The player leaves the program for another one, on a phone: it may never come back from there. Saves what is
    // worth it and stops the game with its menu.
    virtual void go_away() {}
    // Stops the game with its menu: something else needs the player (a call).
    virtual void interrupt() {}
    // Hides the pointer and gives its motion to Snapshot::mouse_dx/dy. Asked every frame.
    virtual bool wants_mouse_look() const { return false; }
    // The key of the editor (F2): opens it, or leads back out of it. False: there is nothing to edit.
    virtual bool toggle_editor() { return false; }
    // F5 in a level that is tried out from the editor: back to it.
    virtual bool stop_trying() { return false; }
    // The window shall close. False: something would be lost; the game asks and calls Services::quit.
    virtual bool may_quit() { return true; }
    // The key of the debug menu (F10): opens and closes it. False: not now, or the player does not want it.
    virtual bool toggle_debug_menu() { return false; }
    // It is open and needs the keys and the pointer, also while the fly camera is on.
    virtual bool debug_menu_open() const { return false; }
    // Where the fly camera starts.
    virtual std::optional<CameraPose> camera_pose() const { return std::nullopt; }
    // Lines for the frame counter's larger levels (entities, scripts).
    virtual std::vector<std::string> debug_lines() const { return {}; }
};

}  // namespace blasto::app
