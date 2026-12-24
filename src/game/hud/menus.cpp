#include "game/hud/menus.h"

#include "game/actors/actors.h"
#include "game/effects/effects.h"
#include "game/level/level_system.h"
#include "game/level/level_table.h"
#include "game/player/player_system.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"

#include <algorithm>
#include <utility>

namespace blasto {

namespace {

constexpr s32 kFirstFrameWithMenus = 20;
constexpr s32 kGalleryLevel = 3;  // BABES
constexpr s32 kHubLevel = 17, kHubStart = 2, kSecondHub = 21;
constexpr s32 kCheatDisco = 0x4000;
constexpr s32 kCheatUpsideDown = 0x8000;
constexpr s32 kFlagNoReturn = 0x2000;  // Actor::flags of the player [C8]
constexpr s32 kDiveSound = 0x24, kSplashSound = 0x2A, kSplashVolume = 50;

// The sounds are those of the first player; another one's dive is not heard.
void show_text(World& world, s32 x, s32 y, std::array<s32, 3> color, std::string text) {
    Event& event = world.emit(EventType::ShowText);
    event.args = {x, y, color[0], color[1], color[2]};
    event.text = std::move(text);
}

}  // namespace

void Menus::sync(StateIo& io) {
    for (s32* value : {&title_ticks_, &map_section_, &gallery_unlocked_, &waiting_for_continue_}) io.sync(*value);
}

Menus::Page Menus::page() const {
    const GameState& game = world_.game();
    if (game.map_level != 0) return Page::Map;
    if (game.paused == 0) return Page::None;
    if (waiting_for_continue_ != 0) return Page::Continue;
    if (game.title_state != 0) return Page::Title;
    return Page::Pause;
}

bool Menus::can_return_to_hub() const {
    if (levels(world_).story().epod_seen == 0) return false;
    for (const LevelInstance* level = world_.level(world_.first_level()); level != nullptr;
         level = world_.level(level->next))
        if (level->level_id == kHubLevel || level->level_id == kSecondHub) return false;
    for (const PlayerState& player : world_.players()) {
        const Actor* body = world_.actor(player.actor);
        if (player.connected != 0 && body != nullptr && (body->flags & kFlagNoReturn) != 0) return false;
    }
    return true;
}

bool Menus::pressed(u32 button) const {
    const PlayerSystem& players = world_.system<PlayerSystem>();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerBody& body = players.body(slot);
        if (world_.player(slot).connected != 0 && (static_cast<u32>(body.held & ~body.held_before) & button) != 0)
            return true;
    }
    return false;
}

void Menus::update() {
    answer_requests();
    GameState& game = world_.game();
    if (game.frame < kFirstFrameWithMenus || game.next_level != kNextLevelNone) return;
    for (int slot = 0; slot < kMaxPlayers; ++slot)
        if (world_.player(slot).connected != 0) update_water(slot);
    // The buttons of BABES.EXE: start leads back to the title.
    if (game.level_id == kGalleryLevel) {
        if (pressed(kButtonTriangle)) game.cheat_flags ^= kCheatDisco;
        if (pressed(kButtonStart)) game.next_level = kNextLevelMenu;
        return;
    }
    update_pause();
    if (game.frame > kFirstFrameWithMenus && game.paused == 0 && levels(world_).story().save_requested == 0)
        ++game.game_time;
}

void Menus::update_water(int slot) {
    PlayerState& player = world_.player(slot);
    const Actor* body = world_.actor(player.actor);
    const Actor* camera = world_.actor(player.camera);
    if (body == nullptr || camera == nullptr) return;
    if (player.water_tint_forced != 0) {
        player.water_tint_active = 1;
        return;
    }
    // With the picture upside down the camera counts as under water in the air.
    const bool turned = (world_.game().cheat_flags & kCheatUpsideDown) != 0 || player.controls_mirrored != 0;
    const bool was_under = (player.camera_under_water != 0) != turned;
    const bool under = body->water_y < camera->pos.y;
    if (under != was_under && player.controls_mirrored == 0) {
        SoundSystem& sounds = world_.system<SoundSystem>();
        if (under)
            sounds.play(sounds.main_bank(), kDiveSound);
        else
            sounds.stop(sounds.main_bank(), kDiveSound);
        sounds.play(sounds.main_bank(), kSplashSound, kSplashVolume);
    }
    player.water_tint_active = under ? 1 : 0;
    player.camera_under_water = under != turned ? 1 : 0;
}

void Menus::open_pause() {
    world_.game().paused = 1;
    levels(world_).count_objectives();
}

// The buttons that closed it do nothing else in this tick.  // [end of 800A3CA8]
void Menus::close_menu() {
    world_.game().paused = 0;
    for (int slot = 0; slot < kMaxPlayers; ++slot) world_.system<PlayerSystem>().body(slot).held = 0;
}

void Menus::update_pause() {
    GameState& game = world_.game();
    if (levels(world_).story().save_requested != 0 || game.map_level != 0) return;
    const LevelInstance* titled = nullptr;
    if (game.title_state != 0) {
        titled = world_.level(world_.first_level());
        while (titled != nullptr && titled->level_id != title_level()) titled = world_.level(titled->next);
    }
    bool anybody = false, all_lost = true, locked = true;
    for (const PlayerState& player : world_.players()) {
        if (player.connected == 0) continue;
        anybody = true;
        all_lost = all_lost && player.lives < 0;
        locked = locked && player.controls_locked != 0;
    }
    if (!anybody) return;
    if (all_lost) {
        if (game.continues > 0) {
            if (waiting_for_continue_ == 0) open_pause();
            waiting_for_continue_ = 1;
            return;
        }
        if ((game.title_state & kTitleGameOver) == 0) {
            game.title_state = kTitleGameOver;
            game.level_ending = 1;
            for (PlayerState& player : world_.players()) player.controls_locked = 1;
        }
    }
    waiting_for_continue_ = 0;
    const bool game_over = (game.title_state & kTitleGameOver) != 0;
    const bool there = titled == nullptr || titled->state != 0;
    if (game.title_state != 0 && (game_over || titled == nullptr || (there && game.frame - titled->load_frame >= 2))) {
        game.paused = 1;
    } else if (!locked && pressed(kButtonStart)) {
        if (game.paused == 0)
            open_pause();
        else
            game.paused = 0;
    }
    if (game.paused != 0 && game.title_state != 0 && (game_over || there)) update_title();
}

bool Menus::has_episode_picture(s32 level_id) {
    if (level_name(level_id) == world_.level_table().name(level_id)) return true;
    const std::string number = std::to_string(level_id + 1);  // as the script "makepis" names it
    ModelFiles& models = world_.system<ActorSystem>().files();
    const Name8 name("EPSD" + (number.size() < 2 ? "0" + number : number));
    return models.rigid(name) != nullptr || models.skin(name) != nullptr;
}

void Menus::update_title() {
    GameState& game = world_.game();
    if ((game.title_state & (kTitleTexts | kTitleStarted | kTitleReady)) == 0) {
        title_ticks_ = 0;
        // A level of a mod has no picture of an episode, unless it brings one: only its texts then.
        if ((game.title_state & kTitleGameOver) == 0 && !has_episode_picture(title_level())) {
            game.title_state |= kTitleTexts;
            return;
        }
        world_.scripts().start(game.self, (game.title_state & kTitleGameOver) != 0 ? "gamover" : "makepis", "GLOBAL");
        game.paused = 0;
        game.title_state |= kTitleStarted;
        return;
    }
    if ((game.title_state & kTitleStarted) != 0) {
        game.paused = 0;
        return;
    }
    if ((game.title_state & kTitleGameOver) != 0) {
        game.next_level = kNextLevelMenu;
    } else if (title_ticks_++ >= kTitleTicks) {
        game.title_state = 0;
        game.paused = 0;
        // What was let go during the title does not count as let go after it: a gun would start its reload.
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            PlayerBody& body = world_.system<PlayerSystem>().body(slot);
            body.held_before = body.held;
        }
        return;
    }
    game.title_state |= kTitleReady;
}

void Menus::answer_requests() {
    const TickInput& input = world_.input();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerInput& player = input.players[static_cast<std::size_t>(slot)];
        if (world_.player(slot).connected != 0 && player.request != MenuRequest::None)
            answer(slot, player.request, player.request_value);
    }
}

void Menus::answer(int slot, MenuRequest request, s32 value) {
    GameState& game = world_.game();
    const Page page = this->page();
    const bool in_menu = page == Page::Pause || page == Page::Continue;
    switch (request) {
        case MenuRequest::None:
            return;
        case MenuRequest::Resume:
            if (page == Page::Pause) close_menu();
            return;
        case MenuRequest::Continue:
            if (page != Page::Continue) return;
            for (PlayerState& player : world_.players())
                if (player.connected != 0) player.lives = kNewContinueLives;
            --game.continues;
            close_menu();
            waiting_for_continue_ = 0;
            return;
        case MenuRequest::GiveUp:
            if (!in_menu) return;
            game.continues = 0;
            game.level_ending = 1;
            for (PlayerState& player : world_.players()) {
                if (player.connected == 0) continue;
                player.lives = -1;
                player.controls_locked = 1;
            }
            return;
        case MenuRequest::ReturnToHub:
            if (page == Page::Pause && can_return_to_hub()) game.next_level = kHubLevel | kHubStart << 6;
            return;
        case MenuRequest::CloseMap:
            if (page != Page::Map) return;
            game.map_level = 0;
            game.paused = 0;
            map_closing_ = false;
            map_section_ = -1;
            return;
        case MenuRequest::HealthDisplay:
            return world_.system<Effects>().set_health_always_shown(slot, value != 0);
        case MenuRequest::Talkativeness:
            return world_.system<SoundSystem>().set_talkativeness(std::clamp(value, 0, 10));
        case MenuRequest::InvertSwim:
            world_.system<PlayerSystem>().body(slot).invert_pitch = value != 0 ? 1 : 0;
            return;
    }
}

// After the frame: the save screen and the map, which stop the original until the player leaves them.
void Menus::save_and_map() {
    GameState& game = world_.game();
    if (std::exchange(levels(world_).story().save_requested, 0) != 0) {
        if (std::ranges::any_of(world_.players(),
                                [](const PlayerState& p) { return p.connected != 0 && p.lives >= 0; })) {
            world_.emit(EventType::OpenSaveScreen);
            // It counts as a pause: what leaves the screen does not make him jump or shoot.
            for (int slot = 0; slot < kMaxPlayers; ++slot) {
                PlayerBody& body = world_.system<PlayerSystem>().body(slot);
                body.buttons_at_pause = body.held;
                body.was_paused = 1;
            }
        }
    }
    if (game.map_level == 0) return;
    if (game.paused != 0) {
        // Open: X or Select closes it. The program that shows the map sends CloseMap instead.
        map_closing_ = map_closing_ || pressed(kButtonCross | kButtonSelect);
        if (map_closing_ && !map_stays_) answer(0, MenuRequest::CloseMap, 0);
        return;
    }
    if (map_held_) return;
    game.paused = 1;
    map_closing_ = false;
    if (map_section_ < 0) return;
    for (PlayerState& player : world_.players()) {
        LevelInstance* level = world_.level(player.level);
        if (player.connected != 0 && level != nullptr && level->level_id == game.map_level - 1)
            return levels(world_).reveal_map_section(*level, map_section_);
    }
}

void register_menus(World& world) {
    Menus& menus = world.add_system<Menus>(world);
    world.on_phase(Phase::Status, [&menus](World& w) {
        if (w.game().reloading == 0) menus.update();
    });
    world.on_phase(Phase::LevelChange, [&menus](World&) { menus.save_and_map(); });

    CommandTable& commands = world.scripts().commands();
    commands.bind("reveal_map_section", [&menus](Call& call) {  // [80092D44]
        const s32 section = call.arg(0) & 0xF;
        const LevelInstance* level = call.world.level(call.player().level);
        if (section > 8 || level == nullptr) return;
        menus.map_section_ = section;
        call.world.game().map_level = static_cast<s16>(level->level_id + 1);
    });
    commands.bind("draw_text", [](Call& call) {  // [800A515C]
        const s32 grey = call.arg(2) / 32;
        std::string text;
        for (int i = 3; i < call.count(); ++i) text += call.text(i);
        show_text(call.world, call.arg(0), call.arg(1), {grey, grey, grey}, std::move(text));
    });
    commands.bind("draw_babe_count", [](Call& call) {  // [800A53D0]
        const s32 part = call.arg(2);
        const std::array<s32, 3> color{part * 255 / 100, part * 160 / 100, part * 64 / 100};
        show_text(call.world, 0x100, 0x50, color, "BABES SAVED x " + std::to_string(call.arg(0)));
        show_text(call.world, 0x100, 0x60, color, "BABES REMAINING x " + std::to_string(call.arg(1)));
    });
    commands.bind("get_babe_count", [](Call& call) {  // [800A54D0]
        levels(call.world).count_objectives();
        call.out(0, call.world.game().babes_saved);
        call.out(1, call.world.game().babes_remaining);
    });
    commands.bind("set_flag_800100ac", [&menus](Call&) { menus.gallery_unlocked_ = 1; });  // [8005D564]
}

}  // namespace blasto
