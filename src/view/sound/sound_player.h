// The sounds, the music and the speech of the game on the engine's mixer: banks of samples with the console's volumes,
// pitches and envelopes. Knows nothing of the World: the game (sound_view.h) and the menus of the front end use it.
#pragma once

#include "audio/mixer.h"
#include "game/sound/sound_data.h"
#include "view/sound/music_player.h"
#include "view/sound/voice_output.h"

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace blasto::view {

// The voices of one sound that was started: one for each tone of its program that covers the note.
struct SoundVoices {
    struct One {
        u64 id = 0;
        const BankTone* tone = nullptr;
    };
    std::shared_ptr<const SoundBank> bank;
    u8 program = 0;
    std::vector<One> voices;
    explicit operator bool() const { return !voices.empty(); }
};

class SoundPlayer final : private VoiceOutput {
public:
    SoundPlayer(sh::audio::Mixer& mixer, ReadFile read);
    ~SoundPlayer() override;
    SoundPlayer(const SoundPlayer&) = delete;
    SoundPlayer& operator=(const SoundPlayer&) = delete;

    sh::audio::Mixer& mixer() { return mixer_; }
    const ReadFile& read() const { return read_; }

    // Decodes the samples of these banks and forgets those of others; without it a sound is read when it first plays.
    void keep_banks(const std::vector<std::shared_ptr<const SoundBank>>& banks);

    // --- Sounds. `at`: place() of the volume and the direction ---
    // Tracked sounds are a third as loud as the others, as on the console.
    SoundVoices start(std::shared_ptr<const SoundBank> bank, u8 program, s32 note, s32 fine, const Stereo& at,
                      bool tracked, sh::audio::Group group);
    void set_volume(const SoundVoices& sound, const Stereo& at);  // tracked ones
    void set_note(const SoundVoices& sound, s32 note, s32 fine);
    void pause(const SoundVoices& sound, bool paused);
    void release(const SoundVoices& sound);  // the envelope's end
    void cut(const SoundVoices& sound);
    bool playing(const SoundVoices& sound) const;
    // Whether a sample of it goes on without end.
    bool loops(const SoundBank& bank, u8 program, s32 note);

    // --- Music ---
    void play_music(std::shared_ptr<const SoundBank> bank, std::shared_ptr<const MusicTrack> track, s32 section,
                    s32 rounds);
    void stop_music(bool at_once = false);  // else its notes fade as their envelopes say
    void pause_music(bool paused);
    void set_music_volume(const Stereo& at);
    void set_danger(s32 value);
    void set_music_variable(s32 number, s32 value);
    s32 music_variable(s32 number) const;
    void forget_music_variables();
    u32 music_sections() const;  // bit n: section n runs

    // --- Speech. `file` below speech/ ---
    void play_speech(const std::string& file, const Stereo& at, double from_seconds = 0.0);
    void stop_speech();
    void pause_speech(bool paused);
    bool speech_playing() const;

    // As the console's library counts it: type 0..9, depth 0..127.
    void set_reverb(s32 type, s32 depth);

private:
    u64 start(const VoiceStart& voice) override;
    void set_volume(u64 voice, const Stereo& volume) override;
    void set_pitch(u64 voice, s32 pitch) override;
    void release(u64 voice) override;
    u64 start_voice(const VoiceStart& voice, sh::audio::Group group);
    sh::audio::SoundPtr sample(const SoundBank& bank, s32 number);
    void step_music();

    sh::audio::Mixer& mixer_;
    ReadFile read_;
    mutable std::mutex samples_mutex_;
    std::map<std::string, sh::audio::SoundPtr> samples_;  // by path; null: missing or damaged

    // The music runs on the mixer's thread.
    mutable std::mutex music_mutex_;
    MusicPlayer music_;
    std::vector<u64> music_voices_;  // the sounding ones, to pause them
    bool music_paused_ = false;
    int step_ = 0;

    sh::audio::StreamId speech_;
};

}  // namespace blasto::view
