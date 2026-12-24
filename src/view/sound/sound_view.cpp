#include "view/sound/sound_view.h"

#include "engine/log/sh_log.h"
#include "game/math/angles.h"
#include "game/sound/sound_system.h"
#include "game/world.h"

#include <algorithm>

namespace blasto::view {

using sh::audio::Group;

namespace {

constexpr s32 kFull = 127;  // the player's volumes work in the mixer, on its groups
constexpr s32 kGodModeVariable = 5;
constexpr s32 kBossVariable = 7;
constexpr double kTicksPerSecond = 30.0;

Group group_of(u8 category) {
    switch (static_cast<SoundCategory>(category)) {
        case SoundCategory::Music:
            return Group::Music;
        case SoundCategory::Speech:
            return Group::Speech;
        default:
            return Group::Effects;
    }
}

bool is_tracked(const SoundState& sound) { return sound.kind == static_cast<u8>(SoundKind::Tracked); }

}  // namespace

void SoundView::reset() {
    for (const SoundVoices& shot : shots_) player_.cut(shot);
    for (const auto& [key, sound] : tracked_) player_.cut(sound.voices);
    shots_.clear();
    tracked_.clear();
    player_.stop_music(true);
    player_.forget_music_variables();
    player_.stop_speech();
    music_serial_ = 0;
    variable_serials_ = {};
    speech_serial_ = 0;
    speech_ticks_ = -1;
    fresh_ = true;
}

void SoundView::after_tick(const World& world) {
    const auto* sounds = world.find_system<SoundSystem>();
    if (sounds == nullptr) return;
    load_banks(*sounds);
    const ReverbState& reverb = sounds->reverb();
    player_.set_reverb(reverb.on != 0 ? reverb.type : 0, reverb.depth);
    play_events(world, *sounds);
    follow_tracked(world, *sounds);
    follow_music(*sounds);
    follow_speech(*sounds);
    fresh_ = false;
}

void SoundView::load_banks(const SoundSystem& sounds) {
    bool changed = false;
    std::vector<std::shared_ptr<const SoundBank>> all;
    for (std::size_t slot = 0; slot < banks_.size(); ++slot) {
        auto bank = sounds.shared_bank(static_cast<int>(slot));
        if (bank != banks_[slot]) {
            banks_[slot] = bank;
            changed = true;
        }
        if (bank != nullptr) all.push_back(std::move(bank));
    }
    if (changed) player_.keep_banks(all);
}

SoundView::Heard SoundView::heard(const World& world, const SoundSystem& sounds, Heard there, s32 full_volume,
                                  const Vec3i& pos) const {
    if (listener_ == world.nearest_player(pos)) return there;
    const Actor* body = world.actor(world.player(listener_).actor);
    if (body == nullptr) return there;
    return {sounds.attenuate(distance_squared(pos, body->pos), full_volume), sounds.bearing(listener_, pos)};
}

// --- Sounds ---------------------------------------------------------------------------------------------------------

void SoundView::start_shot(const World& world, const SoundSystem& sounds, const Event& event) {
    for (std::size_t slot = 0; slot < banks_.size(); ++slot) {
        const LoadedBank& bank = sounds.banks()[slot];
        if (bank.id != event.bank || bank.id == 0) continue;
        if (event.args[0] < 0 || event.args[0] >= static_cast<s32>(bank.sounds.size())) return;
        const SoundState& sound = bank.sounds[static_cast<std::size_t>(event.args[0])];
        Heard at{event.args[1], event.args[2]};
        if (event.args[5] >= 0) at = heard(world, sounds, at, event.args[5], event.pos);
        const Stereo volume = place(at.volume, at.pan, kFull, player_.mixer().mono());
        SoundVoices voices = player_.start(banks_[sound.voice_slot % banks_.size()], sound.program, event.args[4] >> 8,
                                           event.args[4] & 0xFF, volume, false, group_of(sound.category));
        if (voices) shots_.push_back(std::move(voices));
        return;
    }
}

void SoundView::play_events(const World& world, const SoundSystem& sounds) {
    std::erase_if(shots_, [&](const SoundVoices& shot) { return !player_.playing(shot); });
    begun_.clear();
    for (const Event& event : world.events()) {
        if (event.type == EventType::PlaySound) {
            if (event.player >= 0 && event.player != listener_) continue;
            if (event.args[3] == 0) {
                start_shot(world, sounds, event);
            } else if (fresh_) {
                begun_.push_back(static_cast<u32>(event.args[3]));
            }
        } else if (event.type == EventType::StopAllSounds) {
            for (const SoundVoices& shot : shots_) player_.release(shot);
            for (const auto& [key, sound] : tracked_) player_.release(sound.voices);
            shots_.clear();
        }
    }
}

void SoundView::follow_tracked(const World& world, const SoundSystem& sounds) {
    // In the first tick of a world the events tell which sounds are new; of the others only those come back that go on
    // for ever.
    const bool mono = player_.mixer().mono();
    for (auto& [key, sound] : tracked_) sound.seen = false;
    for (std::size_t slot = 0; slot < banks_.size(); ++slot) {
        const LoadedBank& bank = sounds.banks()[slot];
        for (std::size_t number = 0; number < bank.sounds.size(); ++number) {
            const SoundState& state = bank.sounds[number];
            if (!is_tracked(state) || state.voices == -1) continue;
            Tracked& sound = tracked_[static_cast<u32>(slot << 16 | number)];
            sound.seen = true;
            Heard at{state.volume, state.pan};
            if (state.positional != 0) at = heard(world, sounds, at, state.full_volume, state.pos);
            const Stereo volume = place(at.volume, at.pan, kFull, mono);
            const std::shared_ptr<const SoundBank>& samples = banks_[state.voice_slot % banks_.size()];
            if (sound.serial != state.serial) {
                player_.release(sound.voices);
                sound = {.serial = state.serial, .note = state.note, .fine = state.fine, .at = volume, .seen = true};
                if (samples == nullptr) continue;
                if (fresh_ && std::ranges::find(begun_, state.serial) == begun_.end() &&
                    !player_.loops(*samples, state.program, state.started_note)) {
                    continue;
                }
                sound.voices = player_.start(samples, state.program, state.started_note, state.fine, volume, true,
                                             group_of(state.category));
                sound.note = state.started_note;
            }
            if (sound.at != volume) {
                sound.at = volume;
                player_.set_volume(sound.voices, volume);
            }
            if (sound.note != state.note || sound.fine != state.fine) {
                sound.note = state.note;
                sound.fine = state.fine;
                player_.set_note(sound.voices, state.note, state.fine);
            }
            if (sound.paused != sounds.effects_paused()) {
                sound.paused = !sound.paused;
                player_.pause(sound.voices, sound.paused);
            }
        }
    }
    std::erase_if(tracked_, [&](const auto& entry) {
        if (entry.second.seen) return false;
        player_.pause(entry.second.voices, false);
        player_.release(entry.second.voices);
        return true;
    });
}

// --- Music ----------------------------------------------------------------------------------------------------------

void SoundView::follow_music(const SoundSystem& sounds) {
    const MusicState& music = sounds.music();
    for (std::size_t i = 0; i < variable_serials_.size(); ++i) {
        if (variable_serials_[i] == music.variables[i].serial) continue;
        variable_serials_[i] = music.variables[i].serial;
        player_.set_music_variable(static_cast<s32>(i), music.variables[i].value);
    }
    // The game says every tick whether the player is invulnerable; the markers of the music do not get far with it.
    player_.set_music_variable(kGodModeVariable, music.variables[kGodModeVariable].value);
    player_.set_danger(music.danger);
    if (music.boss_near != 0 && player_.music_variable(kBossVariable) == 0)
        player_.set_music_variable(kBossVariable, 1);

    const SoundState* sound = sounds.music_sound();
    if (music.playing == 0 || music.started == 0 || sound == nullptr) {
        if (music_serial_ != 0) player_.stop_music();
        music_serial_ = 0;
        return;
    }
    player_.set_music_volume(place(sound->volume, sound->pan, kFull, player_.mixer().mono()));
    if (music_serial_ != music.serial) {
        music_serial_ = music.serial;
        if (music_track_ != music.track || music_ == nullptr) {
            music_track_ = music.track;
            std::string error;
            music_ = read_music(player_.read(), sounds.levels()[static_cast<std::size_t>(music.track)].music, &error);
            if (music_ == nullptr) SH_LOG_WARN(AUDIO, "music: %s", error.c_str());
        }
        const auto& bank = banks_[sound->voice_slot % banks_.size()];
        // The entry says with which section the set begins and how often it is played.
        const BankSound* entry = bank != nullptr && music.sound < static_cast<s32>(bank->sounds.size())
                                     ? &bank->sounds[static_cast<std::size_t>(music.sound)]
                                     : nullptr;
        player_.play_music(bank, music_, entry != nullptr ? std::max(entry->sequence, 0) : 0,
                           entry != nullptr ? entry->program : 0);
    }
    player_.pause_music(music.paused != 0);
}

// --- Speech ---------------------------------------------------------------------------------------------------------

void SoundView::follow_speech(const SoundSystem& sounds) {
    const SpeechState& speech = sounds.speech();
    if (speech.playing == 0) {
        if (speech_serial_ != 0) player_.stop_speech();
        speech_serial_ = 0;
        return;
    }
    if (speech_serial_ != speech.serial) {
        speech_serial_ = speech.serial;
        speech_ticks_ = -1;
        const SpeechLine* line = sounds.speech_line(speech.file, speech.line);
        const double from = fresh_ && speech.ticks > 1 ? speech.ticks / kTicksPerSecond : 0.0;
        if (line != nullptr) {
            player_.play_speech(line->file, place(speech.volume, speech.pan, kFull, player_.mixer().mono()), from);
        } else {
            player_.stop_speech();
        }
        return;
    }
    // The line stands still while the simulation does not count on.
    player_.pause_speech(speech.ticks == speech_ticks_);
    speech_ticks_ = speech.ticks;
}

}  // namespace blasto::view
