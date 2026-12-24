// Which music plays, how loud, and what it reacts to. The notes themselves are played by the view.
#include "game/sound/sound_system.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {

namespace {

constexpr s32 kGodModeVariable = 5;
constexpr s32 kEnemy = 2;  // Actor::collision_kind

}  // namespace

void MusicState::sync(StateIo& io) {
    io.sync(track), io.sync(loaded), io.sync(playing), io.sync(paused), io.sync(faded_out), io.sync(needs_start);
    io.sync(started), io.sync(serial), io.sync(sound), io.sync(danger), io.sync(boss_near), io.sync(variables);
}

const SoundState* SoundSystem::music_sound() const {
    if (music_.loaded == 0 || music_.track < 0) return nullptr;
    const LevelSounds& row = levels_[static_cast<std::size_t>(music_.track)];
    for (int slot = 0; slot < kBankSlots; ++slot) {
        const LoadedBank& bank = banks_[static_cast<std::size_t>(slot)];
        const SoundBank* data = data_of(bank.id);
        if (data == nullptr || data->directory != "sounds/" + row.music_bank + "/") continue;
        if (music_.sound < 0 || music_.sound >= static_cast<s32>(bank.sounds.size())) return nullptr;
        return &bank.sounds[static_cast<std::size_t>(music_.sound)];
    }
    return nullptr;
}

// --- Choice -------------------------------------------------------------------------------------------------------

void SoundSystem::change_music(s32 track, bool start) {  // [80076CF0, 80076D74, 80076F54]
    if (track == -1) return;
    if (track == music_.track) {
        if (start) fade_in_music();
        return;
    }
    const std::string& file = levels_[static_cast<std::size_t>(track)].music_bank;
    const auto bank_slot = [&](const std::string& name) {
        for (int slot = 0; slot < kBankSlots; ++slot) {
            const SoundBank* data = data_of(banks_[static_cast<std::size_t>(slot)].id);
            if (data != nullptr && data->directory == "sounds/" + name + "/") return slot;
        }
        return -1;
    };
    reverb_.on = 0;
    if (music_.loaded != 0) {
        stop_music();
        // While the next music is read, a running fade finds nothing that plays and jumps to its end.
        for (const Fade& fade : fades_) {
            if (fade.kind != FadeKind::MusicVolume) continue;
            if (SoundState* sound = state(fade.slot, fade.sound)) sound->volume = static_cast<u8>(fade.target);
        }
        std::erase_if(fades_, [](const Fade& fade) { return fade.kind == FadeKind::MusicVolume; });
        if (levels_[static_cast<std::size_t>(music_.track)].music_bank != file) {
            close_bank(bank_slot(levels_[static_cast<std::size_t>(music_.track)].music_bank));
        }
    }
    music_.loaded = 0;
    music_.track = -1;
    music_.needs_start = 1;
    music_.faded_out = 0;
    if (bank_slot(file) < 0) {
        const auto data = read_sound_bank(read_, file);
        if (data == nullptr) return;
        data_[data->id] = data;
        open_bank(data->id, file);
    }
    if (level_ != -1) {
        link_banks();
        const LevelSounds& row = levels_[static_cast<std::size_t>(level_)];
        set_reverb(row.reverb_type, row.reverb_depth);
    }
    music_.loaded = 1;
    music_.track = track;
    music_.sound = levels_[static_cast<std::size_t>(track)].first_sound;
    if (start) {
        begin_music(kSoundKeep);
        music_.needs_start = 0;
    }
}

void SoundSystem::play_music(std::string_view level) { change_music(find_level(level), true); }
void SoundSystem::load_music(std::string_view level) { change_music(find_level(level), false); }

void SoundSystem::start_music() {  // [800790A4]
    if (music_.loaded == 0) return;
    if (music_.needs_start != 0) {
        begin_music(kSoundDefault);
        music_.needs_start = 0;
        return;
    }
    fade_in_music();
}

// --- Start, stop, pause -------------------------------------------------------------------------------------------

void SoundSystem::begin_music(s32 volume) {  // [800734D8]
    stop_music();
    auto* sound = const_cast<SoundState*>(music_sound());
    if (sound == nullptr) return;
    if (volume == kSoundDefault) sound->volume = sound->default_volume;
    music_.playing = 1;
    music_.started = 0;
    music_.paused = 0;
    try_music();
    Event& event = world_.emit(EventType::PlayMusic);
    event.name = Name8(levels_[static_cast<std::size_t>(music_.track)].level);
}

void SoundSystem::try_music() {  // [80072BDC, kind 2]
    const SoundState* sound = music_sound();
    if (sound == nullptr || sound->volume == 0) {
        music_.paused = 1;
        return;
    }
    music_.started = 1;
    ++music_.serial;
}

void SoundSystem::stop_music() {
    if (music_.playing == 0) return;
    music_.playing = 0;
    music_.started = 0;
    music_.paused = 0;
    world_.emit(EventType::StopMusic);
}

void SoundSystem::pause_music(bool paused) {  // [800736D4]
    if (music_.playing == 0 || (music_.paused != 0) == paused) return;
    if (paused) {
        if (music_.started != 0) music_.paused = 1;
        return;
    }
    music_.paused = 0;
    if (music_.started == 0) try_music();
}

void SoundSystem::update_pause() {  // [part of 800A3CA8, 800A2E5C]
    const GameState& game = world_.game();
    const bool title = game.title_state != 0 && (game.title_state & 0x40) == 0;
    const bool paused = game.paused != 0 && !title && heard_while_paused_ == 0;
    pause_music(paused);
    effects_paused_ = paused || game.map_level != 0 ? 1 : 0;
}

// --- Volume -------------------------------------------------------------------------------------------------------

void SoundSystem::music_volume_changed() {  // [800739A8]
    const SoundState* sound = music_sound();
    if (music_.playing == 0 || sound == nullptr) return;
    pause_music(sound->volume == 0);
}

void SoundSystem::fade_music(s32 volume, s32 frames, s32 mode) {  // [80073B0C]
    auto* sound = const_cast<SoundState*>(music_sound());
    if (sound == nullptr) return;
    int slot = 0;
    while (slot < kBankSlots && state(slot, music_.sound) != sound) ++slot;
    if (volume == kSoundDefault) volume = sound->default_volume;
    const bool stop = volume == kSoundFadeAndStop;
    if (stop) volume = 0;
    if (music_.playing == 0) {
        sound->volume = static_cast<u8>(volume);
        return;
    }
    const auto jump = [&] {
        sound->volume = static_cast<u8>(volume);
        music_volume_changed();
        if (stop) stop_music();
    };
    Fade* fade = find_fade(FadeKind::MusicVolume, slot, music_.sound);
    if (frames == 0) {
        remove_fade(fade);
        jump();
        return;
    }
    const s32 difference = volume - sound->volume;
    if (difference == 0) return;
    if (mode == 3 && fade != nullptr) {
        const s32 rest = volume - fade->target;
        if (rest == 0) {
            remove_fade(fade);
            jump();
            return;
        }
        frames = std::max(std::abs(difference * frames / rest), 1);
    }
    if (fade == nullptr) fade = make_fade(FadeKind::MusicVolume, slot, music_.sound);
    if (frames > std::abs(difference)) {
        fade->reload = static_cast<s16>(std::abs(frames / difference));
        fade->slow = 1;
        fade->count = fade->reload;
        fade->step = difference < 0 ? s16{-1} : s16{1};
    } else {
        fade->slow = 0;
        fade->step = static_cast<s16>(difference / frames);
    }
    fade->target = static_cast<s16>(volume);
    fade->stop = stop ? 1 : 0;
    Event& event = world_.emit(EventType::FadeMusic);
    event.args[0] = volume;
    event.args[1] = frames;
}

void SoundSystem::fade_out_music(s32 frames) {
    if (music_.loaded == 0 || music_.faded_out != 0) return;
    fade_music(0, frames == -1 ? 90 : frames, 3);
    music_.faded_out = 1;
}

void SoundSystem::fade_in_music(s32 frames) {
    if (music_.loaded != 0) fade_music(kSoundDefault, frames == -1 ? 90 : frames, 3);
    music_.faded_out = 0;
}

// --- What the music reacts to -------------------------------------------------------------------------------------

void SoundSystem::set_music_variable(s32 variable, s32 value) {
    if (variable < 0 || variable >= static_cast<s32>(music_.variables.size())) return;
    MusicState::Variable& v = music_.variables[static_cast<std::size_t>(variable)];
    v.value = static_cast<u8>(std::clamp(value, 0, 0x7F));
    ++v.serial;
    Event& event = world_.emit(EventType::SetMusicVariable);
    event.args[0] = variable;
    event.args[1] = v.value;
}

// The more living enemies are near and the nearer they are, the higher.  // [800779DC]
void SoundSystem::update_danger() {
    const GameState& game = world_.game();
    if (game.sound_update_disabled != 0 || !world_.first_level()) return;
    if (game.next_level != kNextLevelNone && game.seamless_level_change == 0) return;
    near_enemies_ = 0;
    near_other_targets_ = 0;
    bool boss = false;
    s32 score = 0;
    for (const Actor* actor = world_.actor(game.all_actors); actor != nullptr;
         actor = world_.actor(actor->next_actor)) {
        const s32 distance = csqrt(actor->player_distance_squared) >> 6;
        if (distance <= 0 || game.danger_distance_max < distance || actor->health <= 0) continue;
        const Model* model = world_.model(actor->model);
        if (model != nullptr && model->name.view().starts_with("TINY")) boss = true;
        switch (actor->collision_kind) {
            case kEnemy:
            case 0x800:
            case 0x4000: {
                const s32 beyond = std::max(distance - game.danger_distance_min, 0);
                const s32 span = game.danger_distance_max - game.danger_distance_min;
                const s32 each = game.danger_enemy_count != 0 ? 100 / game.danger_enemy_count : 0;
                ++near_enemies_;
                if (span != 0) score += each * (span - beyond) / span;
                break;
            }
            case 0x40:
            case 8:
            case 0x400:
                ++near_other_targets_;
                break;
            default:
                break;
        }
    }
    const bool in_city = level_ != -1 && levels_[static_cast<std::size_t>(level_)].level == "CITY1";
    music_.boss_near = boss && in_city ? 1 : 0;
    if (boss_was_near_ != 0 && !boss) {
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const Actor* player = world_.actor(world_.player(slot).actor);
            if (player == nullptr) continue;
            voice_event_line(slot, 0x47, player->rot.y);
            break;
        }
    }
    boss_was_near_ = boss ? 1 : 0;

    score = std::clamp(score, 0, 100);
    if (near_enemies_ != 0 && score < 10) score = 10;
    // It rises at once and falls slowly, faster when nobody is left.
    if (score < music_.danger) {
        const s32 wait = score == 0 ? 1 : 7;
        score = music_.danger;
        if ((game.frame & wait) == 0) --score;
    }
    music_.danger = score;

    s32 god_mode = 0;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (world_.player(slot).connected != 0 && world_.player(slot).invulnerable == 1) god_mode = 1;
    }
    if (music_.variables[kGodModeVariable].value != god_mode) set_music_variable(kGodModeVariable, god_mode);
}

}  // namespace blasto
