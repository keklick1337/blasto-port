#include "view/sound/sound_player.h"

#include "engine/log/sh_log.h"

#include <algorithm>
#include <cstdio>

namespace blasto::view {

using sh::audio::Group;
using sh::audio::VoiceId;

namespace {

constexpr u8 kToneReverb = 4;  // BankTone::mode

float share(s32 volume) { return static_cast<float>(volume) / static_cast<float>(kFullVoice); }

// Frames a second of the chip's pitch.
float chip_rate(s32 pitch) { return static_cast<float>(pitch) * static_cast<float>(sh::audio::kRate) / 4096.f; }

std::string sample_path(const SoundBank& bank, s32 number) {
    char name[16];
    std::snprintf(name, sizeof name, "%03d.wav", number);
    return bank.directory + name;
}

}  // namespace

SoundPlayer::SoundPlayer(sh::audio::Mixer& mixer, ReadFile read)
    : mixer_(mixer), read_(std::move(read)), music_(static_cast<VoiceOutput&>(*this)) {
    step_ = mixer_.add_step(MusicPlayer::kStepsPerSecond, [this] { step_music(); });
}

SoundPlayer::~SoundPlayer() {
    mixer_.remove_step(step_);
    stop_music();
    stop_speech();
}

// --- Samples --------------------------------------------------------------------------------------------------------

sh::audio::SoundPtr SoundPlayer::sample(const SoundBank& bank, s32 number) {
    if (number <= 0) return nullptr;
    const std::string path = sample_path(bank, number);
    const std::lock_guard lock(samples_mutex_);
    const auto found = samples_.find(path);
    if (found != samples_.end()) return found->second;
    sh::audio::SoundPtr sound;
    if (const auto file = read_(path)) {
        auto loaded = sh::audio::load_sound({reinterpret_cast<const std::uint8_t*>(file->data()), file->size()});
        if (loaded) {
            sound = std::move(loaded.value());
        } else {
            SH_LOG_WARN(AUDIO, "%s: %s", path.c_str(), loaded.error().c_str());
        }
    } else {
        SH_LOG_WARN(AUDIO, "%s is missing", path.c_str());
    }
    samples_[path] = sound;
    return sound;
}

void SoundPlayer::keep_banks(const std::vector<std::shared_ptr<const SoundBank>>& banks) {
    {
        const std::lock_guard lock(samples_mutex_);
        std::erase_if(samples_, [&](const auto& entry) {
            return std::none_of(banks.begin(), banks.end(),
                                [&](const auto& bank) { return entry.first.starts_with(bank->directory); });
        });
    }
    for (const auto& bank : banks) {
        for (const BankProgram& program : bank->programs) {
            for (const BankTone& tone : program.tones) sample(*bank, tone.sample);
        }
    }
}

// --- Voices ---------------------------------------------------------------------------------------------------------

u64 SoundPlayer::start_voice(const VoiceStart& voice, Group group) {
    const auto sound = sample(*voice.bank, voice.tone->sample);
    if (sound == nullptr || voice.pitch <= 0) return 0;
    sh::audio::PlayParams params;
    params.gains = {share(voice.volume.left), share(voice.volume.right)};
    params.pitch = chip_rate(voice.pitch) / static_cast<float>(sound->rate);
    params.group = group;
    params.priority = voice.tone->priority;
    params.reverb = (voice.tone->mode & kToneReverb) != 0 ? 1.f : 0.f;
    params.adsr = {voice.tone->adsr1, voice.tone->adsr2};
    return mixer_.play(sound, params).value;
}

void SoundPlayer::set_volume(u64 voice, const Stereo& volume) {
    mixer_.set_gains(VoiceId{voice}, share(volume.left), share(volume.right));
}
void SoundPlayer::set_pitch(u64 voice, s32 pitch) { mixer_.set_rate(VoiceId{voice}, chip_rate(pitch)); }
void SoundPlayer::release(u64 voice) { mixer_.stop(VoiceId{voice}); }

SoundVoices SoundPlayer::start(std::shared_ptr<const SoundBank> bank, u8 program, s32 note, s32 fine, const Stereo& at,
                               bool tracked, Group group) {
    SoundVoices out;
    if (bank == nullptr || program >= bank->programs.size()) return out;
    const BankProgram& instrument = bank->programs[program];
    for (const BankTone& tone : instrument.tones) {
        if (note < tone.note_low || note > tone.note_high) continue;
        VoiceStart voice;
        voice.bank = bank.get();
        voice.tone = &tone;
        voice.volume = tracked ? tracked_volume(at, *bank, instrument, tone)
                               : shot_volume(at, *bank, instrument, tone, mixer_.mono());
        voice.pitch = note_pitch(note, fine, tone);
        voice.note = note;
        if (const u64 id = start_voice(voice, group); id != 0) out.voices.push_back({id, &tone});
    }
    out.bank = std::move(bank);
    out.program = program;
    return out;
}

void SoundPlayer::set_volume(const SoundVoices& sound, const Stereo& at) {
    for (const auto& voice : sound.voices) {
        set_volume(voice.id, tracked_volume(at, *sound.bank, sound.bank->programs[sound.program], *voice.tone));
    }
}
void SoundPlayer::set_note(const SoundVoices& sound, s32 note, s32 fine) {
    for (const auto& voice : sound.voices) set_pitch(voice.id, note_pitch(note, fine, *voice.tone));
}
void SoundPlayer::pause(const SoundVoices& sound, bool paused) {
    for (const auto& voice : sound.voices) mixer_.pause(VoiceId{voice.id}, paused);
}
void SoundPlayer::release(const SoundVoices& sound) {
    for (const auto& voice : sound.voices) release(voice.id);
}
void SoundPlayer::cut(const SoundVoices& sound) {
    for (const auto& voice : sound.voices) mixer_.cut(VoiceId{voice.id});
}
bool SoundPlayer::playing(const SoundVoices& sound) const {
    return std::any_of(sound.voices.begin(), sound.voices.end(),
                       [&](const auto& voice) { return mixer_.playing(VoiceId{voice.id}); });
}

bool SoundPlayer::loops(const SoundBank& bank, u8 program, s32 note) {
    if (program >= bank.programs.size()) return false;
    for (const BankTone& tone : bank.programs[program].tones) {
        if (note < tone.note_low || note > tone.note_high) continue;
        const auto sound = sample(bank, tone.sample);
        if (sound != nullptr && sound->loop_start) return true;
    }
    return false;
}

// --- Music ----------------------------------------------------------------------------------------------------------

u64 SoundPlayer::start(const VoiceStart& voice) {  // from step_music
    const u64 id = start_voice(voice, Group::Music);
    if (id == 0) return 0;
    if (music_voices_.size() > 2 * static_cast<std::size_t>(sh::audio::kMaxVoices)) {
        std::erase_if(music_voices_, [&](u64 old) { return !mixer_.playing(VoiceId{old}); });
    }
    music_voices_.push_back(id);
    return id;
}

void SoundPlayer::step_music() {
    if (mixer_.group_paused(Group::Music)) return;
    const std::lock_guard lock(music_mutex_);
    if (!music_paused_) music_.step();
}

void SoundPlayer::play_music(std::shared_ptr<const SoundBank> bank, std::shared_ptr<const MusicTrack> track,
                             s32 section, s32 rounds) {
    stop_music();
    if (bank == nullptr || track == nullptr) return;
    for (const BankProgram& program : bank->programs) {
        for (const BankTone& tone : program.tones) sample(*bank, tone.sample);  // not on the mixer's thread
    }
    const std::lock_guard lock(music_mutex_);
    music_paused_ = false;
    music_.play(std::move(bank), std::move(track), section, rounds);
}

void SoundPlayer::stop_music(bool at_once) {
    const std::lock_guard lock(music_mutex_);
    music_.stop();
    for (const u64 voice : music_voices_) {
        mixer_.pause(VoiceId{voice}, false);
        if (at_once) mixer_.cut(VoiceId{voice});
    }
    music_voices_.clear();
    music_paused_ = false;
}

void SoundPlayer::pause_music(bool paused) {
    const std::lock_guard lock(music_mutex_);
    if (paused == music_paused_) return;
    music_paused_ = paused;
    for (const u64 voice : music_voices_) mixer_.pause(VoiceId{voice}, paused);
}

void SoundPlayer::set_music_volume(const Stereo& at) {
    const bool mono = mixer_.mono();
    const std::lock_guard lock(music_mutex_);
    music_.set_volume(at, mono);
}
void SoundPlayer::set_danger(s32 value) {
    const std::lock_guard lock(music_mutex_);
    music_.set_danger(value);
}
void SoundPlayer::set_music_variable(s32 number, s32 value) {
    const std::lock_guard lock(music_mutex_);
    music_.set_variable(number, value);
}
s32 SoundPlayer::music_variable(s32 number) const {
    const std::lock_guard lock(music_mutex_);
    return music_.variable(number);
}
void SoundPlayer::forget_music_variables() {
    for (s32 i = 0; i < 8; ++i) set_music_variable(i, 0);
}
u32 SoundPlayer::music_sections() const {
    const std::lock_guard lock(music_mutex_);
    return music_.active_sections();
}

// --- Speech ---------------------------------------------------------------------------------------------------------

void SoundPlayer::play_speech(const std::string& file, const Stereo& at, double from_seconds) {
    stop_speech();
    const std::string path = "speech/" + file;
    const auto bytes = read_(path);
    if (!bytes) {
        SH_LOG_WARN(AUDIO, "%s is missing", path.c_str());
        return;
    }
    auto sound = sh::audio::load_sound({reinterpret_cast<const std::uint8_t*>(bytes->data()), bytes->size()});
    if (!sound) {
        SH_LOG_WARN(AUDIO, "%s: %s", path.c_str(), sound.error().c_str());
        return;
    }
    const double length = static_cast<double>(sound.value()->frames()) / sound.value()->rate;
    if (from_seconds >= length) return;
    sh::audio::StreamParams params;
    params.group = Group::Speech;
    params.start_seconds = from_seconds;
    speech_ = mixer_.play_stream(sh::audio::sound_stream(std::move(sound.value())), params);
    mixer_.set_stream_gains(speech_, static_cast<float>(at.left) / 127.f, static_cast<float>(at.right) / 127.f);
}

void SoundPlayer::stop_speech() {
    if (speech_) mixer_.stop_stream(speech_, 0.01f);
    speech_ = {};
}
void SoundPlayer::pause_speech(bool paused) {
    if (speech_) mixer_.pause_stream(speech_, paused);
}
bool SoundPlayer::speech_playing() const { return speech_ && mixer_.stream_playing(speech_); }

void SoundPlayer::set_reverb(s32 type, s32 depth) {
    const s32 mode = type > 0 && type < sh::audio::kReverbModes && depth > 0 ? type : 0;
    mixer_.set_reverb(mode, static_cast<float>(depth) / 127.f);
}

}  // namespace blasto::view
