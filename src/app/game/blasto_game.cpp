#include "app/game/blasto_game.h"

#include "app/game/debug_commands.h"
#include "app/game/disc_import.h"
#include "app/game/save_picture.h"
#include "app/game/saves.h"
#include "app/screens/movie_screen.h"
#include "app/screens/options_pages.h"
#include "engine/log/sh_log.h"
#include "engine/mods/mods_admin.h"
#include "engine/platform/phone.h"
#include "engine/script/script_state.h"
#include "formats/blasto/level_files.h"
#include "formats/open/key_demo.h"
#include "game/data_files.h"
#include "game/level/level_system.h"
#include "game/script/script_system.h"
#include "game/weapons/weapons.h"
#include "view/world/opening.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <utility>

namespace blasto::app {

using Status = sh::Result<void>;

namespace {

// Two players are above each other, so that both have a wide picture; three and four have a quarter each.
sh::draw2d::Rect part_of_screen(int slot, int players) {
    if (players == 1) return {0.f, 0.f, 1.f, 1.f};
    if (players == 2) return {0.f, slot == 0 ? 0.f : 0.5f, 1.f, 0.5f};
    return {static_cast<float>(slot % 2) * 0.5f, static_cast<float>(slot / 2) * 0.5f, 0.5f, 0.5f};
}

}  // namespace

Status BlastoGame::init(Services& services) {
    s_ = &services;
    disc_image_ = &services.config.add_string("disc_image", "", "The disc image the game's data was read from.");
    add_game_settings(services.config);
    add_touch_settings(services.config);
    game_finished_ = &services.config.add_bool("game_finished", false,
                                               "The game was won once: the babes and the codes of the title.");
    actions_.add(services.input);
    look_sampler_ = std::make_unique<sh::input::Sampler>(services.input);
    if (auto opened = test_run_.open(services.launch); !opened) return opened;
    add_commands();
    if (data_installed(services.data_dir)) return start_program();
    const auto image = find_image(
        services.launch.image, disc_image_->get(),
        {services.program_dir, services.program_dir / "data", services.user_dir, std::filesystem::current_path()});
    const auto import = [this](const std::filesystem::path& file, const std::atomic<bool>& cancel,
                               const DiscScreen::Progress& progress) { return import_data(file, cancel, progress); };
    if ((services.launch.level.empty() || services.launch.editor) && !test_run_.active()) {
        disc_ = std::make_unique<DiscScreen>(services, import);
        if (image) disc_->begin(*image);
        return Status::ok();
    }
    // Nobody is there to choose a file.
    if (!image) return Status::fail("No disc image of Blasto (USA) found: give one with --image FILE.");
    if (auto imported = import(*image, false, [](std::string_view, double) {}); !imported) return imported;
    return imported_from(*image);
}

// Everything that needs the files of the disc.
Status BlastoGame::start_program() {
    Services& services = *s_;
    textures_ = std::make_unique<view::TextureStore>(
        services.renderer.textures(),
        [&files = services.files](const std::string& path) { return files.read_text(path); });
    sh::mods::add_reloader("pictures", [this] {
        return textures_ ? std::to_string(textures_->reload()) + " read again" : std::string("none");
    });
    const int players = services.launch.players;
    services.input.set_players(players);
    for (int slot = 0; slot < players; ++slot) {
        LocalPlayer player;
        player.view = std::make_unique<PlayView>(services, *textures_, slot, part_of_screen(slot, players));
        players_.push_back(std::move(player));
    }
    players_[0].view->show_debug(&debug_picture_);
    menu_sound_ = std::make_unique<MenuSounds>(services.audio, data_source(services.files).read);
    screens_ = std::make_unique<ScreenRunner>(services, *textures_, *menu_sound_);
    menus_ = std::make_unique<GameMenus>(screens_->shell());
    debug_ = std::make_unique<DebugMenu>(
        screens_->shell(), aids_, debug_picture_,
        DebugMenu::Doors{.world = [this] { return session_ ? &session_->world() : nullptr; },
                         .may_leave = [this] { return !trying(); },
                         .go = [this](s32 level, s32 start) { load_level(level, {}, start); },
                         .movie = [this](const std::string& name) { screens_->show(make_movie_screen({name}, {})); }});
    touch_ = std::make_unique<TouchControls>(services, actions_);
    screens_->shell().arrange_touch = [this] {
        // What was pressed meanwhile was not for the menu behind it.
        touch_->arrange([this] { screens_->forget_presses(); });
    };
    // Not from inside the menu that asks for it: the editor takes the game away under it.
    if (!sh::phone::kPhone && players == 1) screens_->shell().open_editor = [this] { editor_wanted_ = true; };
    if (services.first_start) (void)services.config.set("fullscreen", "desktop");
    if (services.launch.editor) return open_editor(services.launch.level, services.launch.mod);

    if (services.launch.level.empty() && !test_run_.active()) {
        screens_->show(screens_->make("boot"));
        return Status::ok();
    }
    const auto level = find_level(level_table(), services.launch.level.empty() ? "SPORT1" : services.launch.level);
    if (!level) return Status::fail("There is no level " + services.launch.level + ".");
    start_level(*level);
    return Status::ok();
}

// Runs on another thread than the program.
Status BlastoGame::import_data(const std::filesystem::path& image, const std::atomic<bool>& cancel,
                               const DiscScreen::Progress& progress) {
    std::string why;
    if (!import::is_game_disc(image, &why)) return Status::fail(why);
    auto request = import_request(image, s_->data_dir);
    request.cancel = &cancel;
    const auto began = std::chrono::steady_clock::now();
    const auto report = import::import_disc(request, progress);
    if (!report) return Status::fail(report.error());
    SH_LOG_INFO(GAME, "imported %llu files, %.0f MB in %.1f s", static_cast<unsigned long long>(report.value().files),
                static_cast<double>(report.value().bytes) / 1e6,
                std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
    return Status::ok();
}

Status BlastoGame::imported_from(const std::filesystem::path& image) {
    // What a phone's player picked is no file one could find again.
    if (!sh::phone::kPhone) disc_image_->set(std::filesystem::absolute(image).string());
    sh::phone::call("forgetDocuments");
    s_->reload_files();
    return start_program();
}

// ---- Course of the program ------------------------------------------------------------------------------------------

// A level that is still being made is of no use any more: the console asked for something else.
void BlastoGame::forget_loading() {
    if (loading_.valid()) loading_.wait();
    loading_ = {};
    loaded_ = {};
}

void BlastoGame::leave_session() {
    forget_loading();
    if (debug_) debug_->close();
    if (screens_) screens_->shell().open_debug_menu = {};
    if (session_) journal_.end(session_->world(), "game left");
    save_screen_wanted_ = save_screen_ready_ = false;
    unpictured_.clear();
    session_.reset();
    for (LocalPlayer& player : players_) player.view->reset();
}

void BlastoGame::show_title() {
    leave_session();
    menu_sound_->music("SHELL");
    screens_->show(screens_->make("title"));
}

// The story up to the first level. A skipped movie takes those after it along.
void BlastoGame::new_game() {
    leave_session();
    menu_sound_->stop_music();
    screens_->show(make_movie_screen({"EXIT", "BOSCINT", "BLASTINT"}, {}));
}

void BlastoGame::begin(std::unique_ptr<Session> session, std::string_view how) {
    session_ = std::move(session);
    for (LocalPlayer& player : players_) {
        player.view->connect(session_->world());
        player.held_from_menu = ~0u;
        player.sent_health = 0;
        player.sent_invert = -1;
    }
    menus_->reset();
    debug_->close();
    aids_.connect(session_->world());
    // Not from inside the menu that asks for it, which is closed by this.
    screens_->shell().open_debug_menu = [this] { debug_wanted_ = true; };
    menu_sound_->enter_game();
    playing_ = Playing::Game;
    autosaved_level_ = -1;
    last_frame_ = 0;
    // A new world has the original's options; the next ticks bring the player's.
    sent_talk_ = 10;
    sent_invert_ = -1;  // a stored game brings its own
    sent_health_ = 0;
    journal_.begin(session_->world(), how);
}

void BlastoGame::begin_new(std::unique_ptr<Session> session) {
    begin(std::move(session), "begins");
    session_->world().game().cheat_flags |= static_cast<s32>(screens_->state().cheats);
}

void BlastoGame::start_level(s32 level, s32 start) {
    forget_loading();
    begin_new(std::make_unique<Session>(s_->files, level, start));
}

// The world is made on another thread while the loading picture moves.
void BlastoGame::load_behind_screen(std::function<std::unique_ptr<Session>()> make,
                                    std::function<void(std::unique_ptr<Session>)> then) {
    leave_session();
    menu_sound_->stop_music();
    loading_ = std::async(std::launch::async, [make = std::move(make)] {
        const auto began = std::chrono::steady_clock::now();
        auto session = make();
        SH_LOG_INFO(MAP, "the world is ready after %.0f ms",
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        return session;
    });
    loaded_ = std::move(then);
    screens_->show(make_loading_screen(
        next_picture_++, [this] { return loading_.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }));
}

void BlastoGame::load_level(s32 level, std::function<void()> then, s32 start) {
    SH_LOG_INFO(GAME, "loading level %s", std::string(level_table().name(level)).c_str());
    load_behind_screen([this, level, start] { return std::make_unique<Session>(s_->files, level, start); },
                       [this, then = std::move(then)](std::unique_ptr<Session> session) {
                           begin_new(std::move(session));
                           if (then) then();
                       });
}

// Four levels take turns.  // [80038E14, 80061D9C]
void BlastoGame::play_demo() {
    constexpr std::array<s32, 4> kLevels = {1, 15, 17, 8};
    const s32 level = kLevels[static_cast<std::size_t>(next_demo_++ % 4)];
    const std::string name = "KEY" + std::to_string(level) + "_1";
    const auto file = read_data_file(data_source(s_->files), "convert/demos/" + name + ".json",
                                     "convert/raw/LEVEL1/KEYDEMOS/" + name + ".KEY");
    if (!file) return show_title();
    auto keys = file->raw ? fmt::parse_key_demo(bytes_of(file->bytes)) : open::read_key_demo(file->bytes);
    if (!keys) return show_title();
    load_level(level, [this, demo = std::move(keys.value())] {
        demo_ = demo;
        playing_ = Playing::Demo;
    });
}

bool BlastoGame::in_gallery() const { return session_ && session_->level_name() == "BABES"; }

void BlastoGame::end_game(bool won) {
    const bool other_ending = session_ && session_->world().game().blasto_nude != 0;
    const bool demo = playing_ == Playing::Demo;
    leave_session();
    playing_ = Playing::Game;
    if (!won || demo) return show_title();
    game_finished_->set(true);
    FrontEndState& state = screens_->state();
    screens_->show(make_movie_screen({other_ending ? "ENDINGN" : "ENDING"}, [this, &state] {
        menu_sound_->music("SHELL");
        return make_credits_screen(state);
    }));
}

void BlastoGame::follow(const Outcome& outcome) {
    switch (outcome.kind) {
        case Outcome::Kind::None:
            if (loading_.valid()) return std::exchange(loaded_, {})(loading_.get());
            return session_ ? void() : load_level(0);  // the end of the opening movies
        case Outcome::Kind::NewGame:
            return new_game();
        case Outcome::Kind::Quit:
            return s_->quit();
        case Outcome::Kind::Demo:
            return play_demo();
        case Outcome::Kind::Babes:
            return load_level(find_level(level_table(), "BABES").value_or(0));
        case Outcome::Kind::LoadGame:
            if (const auto loaded = load(outcome.save); !loaded) {
                SH_LOG_ERROR(GAME, "%s", loaded.error().c_str());
                const auto info = Saves::read_info(outcome.save);
                const bool no_level = info && !find_level(level_table(), info.value().level_name);
                const char* why = no_level ? "THE MOD WITH THIS LEVEL IS OFF" : "THIS FILE IS DAMAGED";
                screens_->show(make_load_screen(screens_->state(), screens_->shell().tr(why)));
            }
            return;
    }
}

Status BlastoGame::load(const std::filesystem::path& save) {
    const auto info = Saves::read_info(save);
    if (!info) return Status::fail(info.error());
    SH_LOG_INFO(SAVE, "loading %s: %s, saved %s", save.filename().string().c_str(), info.value().level_name.c_str(),
                info.value().date.c_str());
    auto state = Saves::read_state(save);
    if (!state) return Status::fail(state.error());
    const auto known = find_level(level_table(), info.value().level_name);
    if (!known) return Status::fail("there is no level " + info.value().level_name + ": is its mod switched off?");
    const auto whole = std::make_shared<bool>(false);
    load_behind_screen(
        [this, whole, level = *known, state = std::move(state.value())] {
            auto session = std::make_unique<Session>(s_->files, level);
            *whole = session->world().load_state(state);
            // What a state of another version left behind is of no use.
            return *whole ? std::move(session) : std::make_unique<Session>(s_->files, level);
        },
        [this, whole, level = *known, info = info.value(),
         name = save.filename().string()](std::unique_ptr<Session> session) {
            begin(std::move(session), *whole ? "goes on" : "begins anew");
            autosaved_level_ = level;
            if (*whole) return;
            SH_LOG_WARN(GAME, "%s is from another version or was made with other mods: its level begins anew",
                        name.c_str());
            menus_->notify(screens_->shell().tr("SAVED WITH ANOTHER VERSION OR OTHER MODS: THE LEVEL BEGINS ANEW"));
            World& world = session_->world();
            world.game().continues = info.continues;
            world.player(0).lives = static_cast<s16>(std::max(info.lives, 0));
        });
    return Status::ok();
}

bool BlastoGame::can_save() const { return session_ && playing_ == Playing::Game && !in_gallery() && !trying(); }

void BlastoGame::save(bool automatic, const std::filesystem::path& file, int picture_after) {
    if (!can_save()) return;
    aids_.release(session_->world());
    const auto written = Saves(s_->user_dir / "saves").write(session_->world(), automatic, file);
    if (!written) SH_LOG_ERROR(SAVE, "%s", written.error().c_str());
    else unpictured_ = written.value(), picture_after_ = picture_after;
    menus_->notify(screens_->shell().tr(written ? "GAME SAVED" : "CANNOT SAVE"));
}

// ---- Within a tick --------------------------------------------------------------------------------------------------

bool BlastoGame::turns_view(int slot) const {
    if (!plays() || in_gallery() || screens_->shell().text("control_style") != "modern") return false;
    const World& world = session_->world();
    return world.player(slot).controls_locked == 0 && world.game().paused == 0;
}

bool BlastoGame::afloat(int slot) const {
    const auto mode = static_cast<MovementMode>(session_->world().player(slot).movement_mode);
    return mode == MovementMode::Jetpack || mode == MovementMode::UnderWater || mode == MovementMode::Hanging;
}

TouchControls::Facts BlastoGame::touch_facts() const {
    using Mode = TouchControls::Mode;
    if (screens_->active())
        return {.mode = screens_->plays_movie() ? Mode::Movie : Mode::Menu, .back = screens_->has_back()};
    if (!session_ || test_run_.active()) return {};
    if (playing_ == Playing::Demo) return {.mode = Mode::Menu};
    if (debug_->is_open()) return {.mode = Mode::Menu};
    if (menus_->active()) return {.mode = Mode::Menu, .back = menus_->has_back()};
    TouchControls::Facts facts{.mode = Mode::Play, .play = situation_of(session_->world(), 0)};
    facts.play.modern = screens_->shell().text("control_style") == "modern";
    return facts;
}

void BlastoGame::frame_input(double seconds) {
    if (touch_) touch_->update(seconds, touch_facts());
    if (!look_sampler_) return;
    for (std::size_t n = 0; n < players_.size(); ++n) {
        const int slot = static_cast<int>(n);
        GameActions::View& look = players_[n].look;
        const sh::input::Snapshot snapshot =
            look_sampler_->sample(slot);  // also when nobody wants it: later it is no news
        if (!turns_view(slot)) {
            look.yaw = look.pitch = 0.f;
            continue;
        }
        const Shell& shell = screens_->shell();
        const auto speed = [&](const char* setting) {
            return static_cast<float>(std::atof(shell.text(setting).c_str())) / players_[n].view->zoom();
        };
        look.mouse = speed("mouse_sensitivity");
        look.stick = speed("stick_sensitivity");
        look.finger = speed("touch_sensitivity");
        look.invert = shell.on("invert_look");
        look.invert_stick = shell.on("invert_stick");
        const std::string help = shell.text("aim_help");
        look.exact_aim =
            help == "off" || (help == "auto" && slot == 0 && !s_->input.uses_pad(0) && !s_->input.uses_touch());
        actions_.turn(snapshot, seconds, look);
    }
}

PlayerInput BlastoGame::player_input(const sh::input::Snapshot& snapshot, int slot) {
    const Shell& shell = screens_->shell();
    const bool modern = shell.text("control_style") == "modern";
    LocalPlayer& player = players_[static_cast<std::size_t>(slot)];
    PlayerInput in = in_gallery() ? actions_.read_gallery(snapshot)
                     : modern     ? actions_.read_modern(snapshot, player.look, afloat(slot))
                                  : actions_.read(snapshot);
    in.buttons = player.presses.step(in.buttons, actions_.pressed(snapshot));
    if (playing_ == Playing::Demo) {
        if (in.buttons != 0) session_->world().game().next_level = kNextLevelMenu;
        constexpr s32 kFirstTick = 20, kLastKeys = 10;
        const std::size_t at = static_cast<std::size_t>(std::max(session_->world().game().frame - kFirstTick, 0));
        in = {};
        if (session_->world().game().frame >= kFirstTick && at < demo_.size()) in.buttons = demo_[at];
        if (at + kLastKeys >= demo_.size() || session_->world().player(0).lives != 5)
            session_->world().game().next_level = kNextLevelMenu;
        return in;
    }
    if (menus_->active() || debug_->is_open()) {
        player.held_from_menu = ~0u;
        PlayerInput nothing;
        nothing.has_view = in.has_view;
        in = nothing;
    } else {
        player.held_from_menu &= in.buttons;
        in.buttons &= ~player.held_from_menu;
    }
    if (slot == 0 && std::exchange(wants_pause_, false) && !menus_->active()) in.buttons |= kButtonStart;
    if (slot != 0) {
        // The menus and most options are the first one's.
        if (const s32 health = shell.number("health_display"); health != player.sent_health) {
            in.request = MenuRequest::HealthDisplay;
            in.request_value = static_cast<s16>(player.sent_health = health);
        } else if (const s32 invert = shell.on("invert_swim") ? 1 : 0; invert != player.sent_invert) {
            in.request = MenuRequest::InvertSwim;
            in.request_value = static_cast<s16>(player.sent_invert = invert);
        }
        return in;
    }
    if (const auto request = menus_->take_request()) {
        in.request = request->first;
        in.request_value = static_cast<s16>(request->second);
        return in;
    }
    if (const s32 talk = shell.number("verbosity"); talk != sent_talk_) {
        in.request = MenuRequest::Talkativeness;
        in.request_value = static_cast<s16>(sent_talk_ = talk);
    } else if (const s32 health = shell.number("health_display"); health != sent_health_) {
        in.request = MenuRequest::HealthDisplay;
        in.request_value = static_cast<s16>(sent_health_ = health);
    } else if (const s32 invert = shell.on("invert_swim") ? 1 : 0; invert != sent_invert_) {
        in.request = MenuRequest::InvertSwim;
        in.request_value = static_cast<s16>(sent_invert_ = invert);
    }
    return in;
}

void BlastoGame::tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) {
    if (!session_ || screens_->active() || editing()) return;
    if (!debug_->lets_tick()) return;
    std::array<PlayerInput, kMaxPlayers> now;
    for (std::size_t n = 0; n < players_.size(); ++n) {
        const auto scripted = test_run_.input(session_->ticks(), static_cast<int>(n));
        now[n] = scripted ? *scripted : player_input(input[n], static_cast<int>(n));
    }
    const bool demo = playing_ == Playing::Demo;  // a recording goes its way only undisturbed
    if (!demo) aids_.before_tick(session_->world());
    session_->tick(std::span(now).first(demo ? 1 : players_.size()));
    if (!demo) aids_.after_tick(session_->world(), now[0]);
    for (LocalPlayer& player : players_) player.view->after_tick(session_->world());
    test_run_.after_tick(session_->world(), session_->ticks());
    journal_.after_tick(session_->world());
    after_tick();
}

void BlastoGame::after_tick() {
    World& world = session_->world();
    if (const s32 end = levels(world).finished(); end != 0) {
        if (trying())
            return editor_->stop_playing(std::string(s_->strings(end == kLevelUnreadable ? "editor.play.unreadable" : "editor.play.ended")));
        const std::string level(session_->level_name());
        end_game(end == kNextLevelWon);
        if (end == kLevelUnreadable)
            screens_->show(make_message_screen(
                screens_->state(),
                s_->strings.format("message.level_unreadable", {level, (s_->data_dir / "convert").string()})));
        return;
    }
    if (test_run_.active() || playing_ == Playing::Demo || trying()) return;
    if (picture_after_ > 0) --picture_after_;
    // The world has made another level of itself.
    if (const s32 frame = world.game().frame; std::exchange(last_frame_, frame) > frame)
        screens_->show(make_loading_screen(next_picture_++));
    const bool auto_on = screens_->shell().on("autosave");
    for (const Event& event : world.events()) {
        if (event.type == EventType::PlayMovie) screens_->show(make_movie_screen({std::string(event.name.view())}, {}));
        if (event.type != EventType::OpenSaveScreen) continue;
        if (auto_on)
            save(true);
        else
            save_screen_wanted_ = true;
    }
    constexpr s32 kSettled = 30;  // everything of the level is there
    const GameState& game = world.game();
    if (auto_on && game.frame == kSettled && game.level_id != autosaved_level_) {
        autosaved_level_ = game.level_id;
        constexpr int kTitleGone = 210;  // until then the name of the level is in the picture
        save(true, {}, kTitleGone);
    }
}

bool BlastoGame::plays() const {
    return session_ && !editing() && !screens_->active() && !menus_->active() && !debug_->is_open() &&
           playing_ == Playing::Game && !test_run_.active();
}

bool BlastoGame::wants_mouse_look() const { return plays() && !s_->input.uses_touch(); }

void BlastoGame::interrupt() {
    wants_pause_ = session_ && !editing() && !screens_->active() && !menus_->active() && !debug_->is_open() &&
                   playing_ == Playing::Game;
}

void BlastoGame::go_away() {
    interrupt();
    if (!session_ || editing() || trying() || !screens_->shell().on("autosave") || playing_ != Playing::Game ||
        in_gallery() || test_run_.active())
        return;
    const Saves saves(s_->user_dir / "saves");
    aids_.release(session_->world());
    if (const auto written = saves.write(session_->world(), true, saves.left_file()); !written)
        SH_LOG_ERROR(GAME, "%s", written.error().c_str());
}

void BlastoGame::handle_event(const SDL_Event& event) {
    if (disc_)
        disc_->handle_event(event);
    else if (editing())
        editor_->editor().handle_event(event);
    else if (touch_)
        touch_->handle(event);
}

void BlastoGame::render(const FrameInfo& frame) {
    if (disc_) {
        const auto image = disc_->finished();
        if (!image) return disc_->draw(frame.seconds);
        disc_.reset();
        if (const auto started = imported_from(*image); !started) {
            SH_LOG_ERROR(GAME, "%s", started.error().c_str());
            return s_->quit();
        }
        s_->input.load_bindings(s_->config);  // of the menus, which are new
    }
    if (!screens_) return;
    if (std::exchange(editor_wanted_, false)) {
        if (const auto opened = open_editor({}, {}); !opened) {
            SH_LOG_ERROR(GAME, "%s", opened.error().c_str());
            menus_->notify(opened.error());
        } else {
            screens_->close();  // else it would lie over the level when that is tried; the way back is the title
        }
        screens_->forget_presses();  // the click was for the menu
    }
    if (editing()) return editor_->render(frame.seconds);
    screens_->state().game_finished = game_finished_->get();
    if (touch_->arranging()) (void)screens_->read_input();  // the key that ends it is not for the menu under it
    if (screens_->active()) {
        if (!touch_->arranging())
            if (const auto outcome = screens_->update(frame.seconds)) follow(*outcome);
        if (screens_->active()) {
            screens_->draw(frame);
            return touch_->draw();
        }
    }
    if (!session_) return;
    if (std::exchange(debug_wanted_, false)) {
        if (const auto opened = open_debug_menu(); !opened) menus_->notify(opened.error());
        screens_->forget_presses();
    }
    constexpr double kStep = 1.0 / 60.0;
    menu_time_ = std::min(menu_time_ + (debug_->is_open() ? frame.real_seconds : frame.seconds), 0.25);
    if (touch_->arranging()) menu_time_ = 0.0;
    if (menu_time_ > kStep * 0.5) {
        MenuInput input = screens_->read_input();
        for (; menu_time_ > kStep * 0.5; menu_time_ -= kStep) {
            const bool aside = debug_->is_open();
            menus_->step(session_->world(), aside ? MenuInput{} : input);
            if (aside) debug_->step(input);
            if (screens_->active()) break;  // it left the level or shows a movie
            input.clear_edges();
        }
    }
    if (screens_->active()) return screens_->draw(frame);
    if (std::exchange(save_screen_ready_, false)) {
        aids_.release(session_->world());
        screens_->show(make_save_screen(session_->world(), std::move(save_picture_)));
        return screens_->draw(frame);
    }
    if (menus_->take_save_request() && can_save()) save_screen_wanted_ = true;
    if (menus_->take_load_request() && !trying()) {
        screens_->show(make_load_screen_in_game());
        return screens_->draw(frame);
    }
    const bool still = debug_->stands_still();
    FrameInfo shown = frame;
    if (still) shown.seconds = 0.0;
    for (LocalPlayer& player : players_)
        player.view->draw(session_->world(), shown, still || test_run_.active(), {player.look.yaw, player.look.pitch});
    draw_borders();
    view::FrameTime time;
    time.seconds = shown.seconds;
    overlay_.begin(time, {}, s_->renderer.aspect());
    const bool with_menus = !take_pictures();
    if (with_menus && !debug_->is_open()) menus_->draw(session_->world(), overlay_);
    if (with_menus) debug_->draw(overlay_);
    if (playing_ == Playing::Demo && view::world_shows(session_->world().game()))
        screens_->shell().sprite(overlay_, "DEMO", {.x = 430, .y = 18, .w = 64, .h = 16, .light = 255},
                                 view::Blend::Add);
    overlay_.draw_screen(s_->renderer.canvas());
    if (with_menus) touch_->draw();
    if (auto file = test_run_.shot(session_->ticks()); !file.empty()) s_->renderer.capture_png(std::move(file));
}

// Whether this frame is to be seen without the menus over it.
bool BlastoGame::take_pictures() {
    if (std::exchange(save_screen_wanted_, false)) {
        s_->renderer.capture([this](const sh::frame::Image& image) {
            save_picture_ = save_picture(image);
            save_screen_ready_ = true;
        }, true);
        return true;
    }
    if (unpictured_.empty() || picture_after_ > 0 || session_->world().game().white_flash != 0) return false;
    s_->renderer.capture([file = std::exchange(unpictured_, {})](const sh::frame::Image& image) {
        std::error_code ec;
        if (const auto png = save_picture(image); !png.empty() && std::filesystem::exists(file, ec)) Saves::write_picture(file, png);
    }, true);
    return true;
}

// Black lines between the parts of a split screen.
void BlastoGame::draw_borders() {
    if (players_.size() < 2) return;
    auto& canvas = s_->renderer.canvas();
    const float left = canvas.left(), right = canvas.right(), height = canvas.height();
    constexpr float kWidth = 1.f;
    const sh::draw2d::Color black{0.f, 0.f, 0.f, 1.f};
    canvas.rect({left, (height - kWidth) / 2.f, right - left, kWidth}, black);
    if (players_.size() > 2) canvas.rect({(left + right - kWidth) / 2.f, 0.f, kWidth, height}, black);
}

void BlastoGame::shutdown() {
    sh::mods::clear_reloaders();
    disc_.reset();
    if (loading_.valid()) loading_.wait();
    editor_.reset();
    beside_editor_.reset();
    touch_.reset();
    debug_.reset();
    menus_.reset();
    screens_.reset();
    menu_sound_.reset();
    players_.clear();
    session_.reset();
    textures_.reset();
}

// ---- The level editor -----------------------------------------------------------------------------------------------

Status BlastoGame::open_editor(const std::string& level, const std::string& mod) {
    if (!screens_) return Status::fail("the game's data is not there yet");
    if (editing() && level.empty()) return Status::ok();
    if (!editor_) {
        editor_ = std::make_unique<EditorHost>(
            *s_, *textures_,
            EditorHost::Doors{.begin = [this](std::unique_ptr<Session> session) { 
                                  begin(std::move(session), "is tried from the editor");
                                  menus_->notify(std::string(s_->strings("editor.play.hint")));
                              },
                              .end =
                                  [this] {
                                      leave_session();
                                      menu_sound_->stop_music();
                                  },
                              .left =
                                  [this] {
                                      if (beside_editor_) begin(std::move(beside_editor_), "goes on after the editor");
                                      else if (!screens_->active()) show_title();
                                  }});
    }
    const bool from_game = session_ && !trying() && !editing() && !screens_->active();
    std::string wanted = level;
    if (from_game && wanted.empty()) wanted = session_->level_name();
    const auto opened = editor_->open(wanted, mod);
    if (!opened) return opened;
    debug_->close();
    menu_sound_->stop_music();
    if (!from_game) return Status::ok();
    // The game stands still beside it and goes on when the editor is left.
    if (level.empty()) {
        const PlayerState& player = session_->world().player(0);
        constexpr double kTurn = 3.14159265358979 / 2048.0;
        editor_->look_from({player.camera_pos.x, player.camera_pos.y, player.camera_pos.z}, player.camera_rot.y * kTurn, -player.camera_rot.x * kTurn);
    }
    beside_editor_ = std::move(session_);
    for (LocalPlayer& player : players_) player.view->reset();
    return Status::ok();
}

bool BlastoGame::toggle_editor() {
    if (trying()) return editor_->stop_playing(), true;
    if (editing()) return editor_->editor().close(), true;
    if (!session_ || screens_->active() || test_run_.active() || players_.size() != 1 || in_gallery()) return false;
    if (const auto opened = open_editor({}, {}); !opened) SH_LOG_ERROR(GAME, "%s", opened.error().c_str());
    return true;
}

bool BlastoGame::may_quit() {
    if (trying()) editor_->stop_playing();
    return !editing() || editor_->editor().may_quit();
}

bool BlastoGame::stop_trying() {
    if (!trying()) return false;
    editor_->stop_playing();
    return true;
}

// ---- The debug menu -------------------------------------------------------------------------------------------------

Status BlastoGame::open_debug_menu(std::string_view page) {
    if (page == "off") return debug_->close(), Status::ok();
    if (!session_ || editing() || screens_->active() || playing_ == Playing::Demo)
        return Status::fail("no level is played");
    if (test_run_.active()) return Status::fail("a recording is played or compared");
    if (in_gallery()) return Status::fail("not in the gallery");
    if (debug_->is_open()) debug_->close();
    if (!menus_->resume()) return Status::fail("the game waits for an answer of its own menu");
    debug_->open(page);
    screens_->forget_presses();
    return Status::ok();
}

bool BlastoGame::toggle_debug_menu() {
    if (debug_menu_open()) return debug_->close(), true;
    return screens_ && screens_->shell().on("debug_menu") && bool(open_debug_menu());
}

std::optional<CameraPose> BlastoGame::camera_pose() const {
    return !players_.empty() && session_ ? players_[0].view->camera_pose() : std::nullopt;
}

std::vector<std::string> BlastoGame::debug_lines() const {
    if (!session_) return {};
    const World& world = session_->world();
    const PlayerState& p = world.player(0);
    const Actor* actor = world.actor(p.actor);
    char text[160];
    std::snprintf(text, sizeof text, "%s  frame %d  time %d", std::string(session_->level_name()).c_str(),
                  world.game().frame, world.game().game_time);
    std::vector<std::string> lines{text};
    if (actor) {
        std::snprintf(text, sizeof text, "player %d %d %d  yaw %d  mode %d  health %d", actor->pos.x, actor->pos.y,
                      actor->pos.z, actor->rot.y, p.movement_mode, actor->health);
        lines.push_back(text);
    }
    std::snprintf(text, sizeof text, "camera %d %d %d  %d %d", p.camera_pos.x, p.camera_pos.y, p.camera_pos.z,
                  p.camera_rot.x, p.camera_rot.y);
    lines.push_back(text);
    return lines;
}

void BlastoGame::add_commands() {
    using namespace sh::console;
    const auto add = [&](CommandSpec spec) {
        spec.group = "game";
        const std::string name = spec.name;
        if (const auto added = s_->commands.add(std::move(spec)); !added)
            SH_LOG_ERROR(CONSOLE, "%s: %s", name.c_str(), added.error().c_str());
    };
    add({.name = "level",
         .help = "Starts a level; without a name, says which one is played.",
         .args = {{.name = "name", .optional = true, .help = "SPORT1, CITY1, ... or a number"},
                  {.name = "start", .type = ArgType::Int, .optional = true, .help = "one of its start points, from 1"}},
         .run = [this](Context& c, const Args& a) {
             if (!a.has(0)) {
                 if (session_) c.out.info(std::string(session_->level_name()));
                 return Status::ok();
             }
             const auto level = find_level(level_table(), a.str(0));
             if (!level) return Status::fail("no level " + a.str(0));
             if (!screens_) return Status::fail("the game's data is not there yet");
             screens_->close();
             start_level(*level, static_cast<s32>(std::clamp(a.integer(1, 1), 1LL, 100LL)) - 1);
             return Status::ok();
         }});
    add({.name = "editor",
         .help = "The level editor; with words, one of its commands: editor move 0 -64 0 (docs/EDITOR.md)",
         .args = {{.name = "command", .type = ArgType::Rest, .optional = true}},
         .run = [this](Context& c, const Args& a) {
             std::vector<std::string> words;
             std::istringstream line(a.has(0) ? a.joined(0) : "");
             for (std::string word; line >> word;) words.push_back(word);
             if (words.empty() || (!editing() && !trying())) {
                 const bool opens = words.size() >= 1 && words[0] == "open";
                 if (!words.empty() && !opens) return Status::fail("the editor is not open: \"editor\" or \"editor open SPORT1\"");
                 return open_editor(opens && words.size() > 1 ? words[1] : "", {});
             }
             if (trying()) {
                 if (words[0] != "resume") return Status::fail("the level is being played: \"editor resume\"");
                 return editor_->stop_playing(), Status::ok();
             }
             const auto answer = editor_->editor().command(words);
             if (!answer) return Status::fail(answer.error());
             if (!answer.value().empty()) c.out.info(answer.value());
             return Status::ok();
         }});
    add({.name = "screen",
         .help = "Shows a screen of the front end.",
         .args = {{.name = "name",
                   .type = ArgType::Enum,
                   .values = {"boot", "title", "options", "sound", "speech", "controls", "load", "credits",
                              "setup"}}},
         .run = [this](Context&, const Args& a) {
             if (!screens_) return Status::fail("the game's data is not there yet");
             leave_session();
             if (a.str(0) != "boot") menu_sound_->music("SHELL");
             screens_->show(screens_->make(a.str(0)));
             return Status::ok();
         }});
    add({.name = "save",
         .help = "Saves the game into a slot; without a number, into the first that is free.",
         .args = {{.name = "slot", .type = ArgType::Int, .optional = true}},
         .run = [this](Context&, const Args& a) {
             if (!can_save()) return Status::fail("there is nothing to save");
             const long long slot = a.integer(0, 0);
             if (a.has(0) && (slot < 1 || slot > 9999)) return Status::fail("a slot is a number from 1");
             save(false, a.has(0) ? Saves(s_->user_dir / "saves").slot_file(static_cast<int>(slot)) : std::filesystem::path{});
             return Status::ok();
         }});
    add({.name = "load",
         .help = "Goes on with a saved game; without a name, with the newest.",
         .args = {{.name = "name", .optional = true, .help = "of a file in saves/: auto, 0001, ..."}},
         .run = [this](Context&, const Args& a) {
             if (!screens_) return Status::fail("the game's data is not there yet");
             const Saves saves(s_->user_dir / "saves");
             std::filesystem::path file;
             std::string newest;
             for (const SaveInfo& info : saves.list()) {
                 const bool wanted = a.has(0) ? info.file.stem().string() == a.str(0) : info.date > newest;
                 if (wanted) file = info.file, newest = info.date;
             }
             if (file.empty()) return Status::fail("no such saved game");
             return load(file);
         }});
    add({.name = "pos", .help = "Position of the player and the camera.", .run = [this](Context& c, const Args&) {
             for (const std::string& line : debug_lines()) c.out.info(line);
             return Status::ok();
         }});
    add({.name = "lua",
         .help = "Runs a line in the scripts of the game: lua game.player.health = 6000",
         .group = "debug",
         .args = {{.name = "code", .type = ArgType::Rest}},
         .run = [this](Context& c, const Args& a) {
             if (!session_) return Status::fail("no game is running");
             std::string output;
             const bool ok = session_->world().scripts().lua().snippet(a.str(0), output);
             if (!ok) return Status::fail(output);
             if (!output.empty()) c.out.info(output);
             return Status::ok();
         }});
    add({.name = "script",
         .help = "Starts a script of the game on the player, by its name.",
         .group = "debug",
         .args = {{.name = "name"}},
         .run = [this](Context&, const Args& a) {
             if (!session_) return Status::fail("no game is running");
             World& world = session_->world();
             const s32 number = world.scripts().start(world.player(0).actor, Name8(a.str(0)), "OBJ");
             return number != 0 ? Status::ok() : Status::fail("no script " + a.str(0));
         }});
    const auto toggle = [&](const char* name, const char* help, bool Cheats::* value) {
        add({.name = name,
             .help = help,
             .group = "cheats",
             .args = {{.name = "on", .type = ArgType::Bool, .optional = true}},
             .run = [this, name, value](Context& c, const Args& a) {
                 bool& on = aids_.cheats.*value;
                 on = a.has(0) ? a.boolean(0) : !on;
                 if (session_ && !on) session_->world().player(0).invulnerable = 0;
                 c.out.info(std::string(name) + (on ? " on" : " off"));
                 return Status::ok();
             }});
    };
    toggle("god", "Nothing hurts the player.", &Cheats::god);
    toggle("noclip", "The player flies through everything: jump rises, dive sinks.", &Cheats::noclip);
    add({.name = "go",
         .help = "Puts the player somewhere else.",
         .group = "cheats",
         .args = {{.name = "x", .type = ArgType::Int},
                  {.name = "y", .type = ArgType::Int},
                  {.name = "z", .type = ArgType::Int}},
         .run = [this](Context&, const Args& a) {
             if (!session_) return Status::fail("no game is running");
             const Vec3i pos{static_cast<s32>(a.integer(0)), static_cast<s32>(a.integer(1)),
                             static_cast<s32>(a.integer(2))};
             aids_.ask("the player goes elsewhere", [pos](World& w) { debug::place_player(w, 0, pos); });
             return Status::ok();
         }});
    add({.name = "give",
         .help = "Hands a special weapon to the player.",
         .group = "cheats",
         .args =
             {{.name = "weapon",
               .type = ArgType::Enum,
               .values = {"rapid", "flame", "seeker", "aliens", "ice", "nuke", "mega"}},
              {.name = "ammo", .type = ArgType::Int, .optional = true, .help = "as much as a pickup when left out"}},
         .run = [this](Context&, const Args& a) {
             if (!session_) return Status::fail("no game is running");
             constexpr std::array<std::string_view, 7> kNames{"rapid", "flame", "seeker", "aliens",
                                                              "ice",   "nuke",  "mega"};
             const auto number = std::find(kNames.begin(), kNames.end(), a.str(0)) - kNames.begin();
             session_->world().system<Weapons>().give(0, kWeaponRapid + static_cast<s32>(number),
                                                      static_cast<s32>(std::clamp(a.integer(1, 0), 0LL, 999LL)), 0);
             return Status::ok();
         }});
    add_debug_commands(s_->commands, {.aids = aids_,
                                      .picture = debug_picture_,
                                      .world = [this] { return session_ ? &session_->world() : nullptr; },
                                      .open_menu = [this](std::string_view page) {
                                          return screens_ ? open_debug_menu(page) : Status::fail("no level is played");
                                      }});
}

}  // namespace blasto::app
