// Plays the music: the notes of a set of sections on a bank of instruments, and the markers in them by which the music
// follows the game. Works as the console's sequencer does, 120 steps a second; nothing here knows of the mixer.
#pragma once

#include "view/sound/voice_output.h"

#include <array>
#include <memory>
#include <vector>

namespace blasto::view {

class MusicPlayer {
public:
    static constexpr int kStepsPerSecond = 120;

    explicit MusicPlayer(VoiceOutput& output) : output_(output) {}

    // From the first bar of a section; the variables stay. `rounds` 0: until a marker says otherwise.
    void play(std::shared_ptr<const SoundBank> bank, std::shared_ptr<const MusicTrack> track, s32 section, s32 rounds);
    void stop();
    void set_volume(const Stereo& volume, bool mono);  // 0..127, see place()
    void set_danger(s32 value) { danger_ = value; }    // 0..100  // [D_800CD69C]
    void set_variable(s32 number, s32 value) { variables_[static_cast<std::size_t>(number & 7)] = value; }
    s32 variable(s32 number) const { return variables_[static_cast<std::size_t>(number & 7)]; }
    void step();

    bool playing() const;
    u32 active_sections() const;  // bit n: section n runs
    s32 tick(s32 section) const { return sections_[static_cast<std::size_t>(section)].tick; }

private:
    static constexpr std::size_t kSections = 32;

    enum class Skip : u8 { No, Once, Block };
    struct Section {
        bool playing = false;
        s32 rounds = 0, rounds_done = 0;
        std::size_t next = 0;  // event
        s32 tick = 0;          // of the last event
        s32 wait = 0;          // tenths of a tick until the next one
        s32 speed = 1;         // tenths of a tick for each step
        std::array<u8, 16> program{}, pan{};
        std::array<s32, 16> volume{};
        // The markers' interpreter.
        u32 muted = 0;  // bit n: channel n starts no notes
        Skip skip = Skip::No;
        s32 arguments = 0;  // still to come
        s32 command = 0;    // that they belong to
        s32 slot = 0;       // variable, layer set or macro it works on
    };
    struct Voice {
        u64 id = 0;
        std::size_t section = 0;
        u8 program = 0;
        s32 note = 0;
        const BankTone* tone = nullptr;
        NoteVolume volume;
    };
    // Which channels play while a value is inside a range.
    struct Layers {
        s32 count = 0;
        s32 variable = 0;  // 0 = the danger, else variable - 1
        std::array<s32, 32> channel{}, low{}, high{};
    };
    struct Macro {
        s32 length = 0;
        std::array<u8, 16> commands{};
    };

    static s32 speed_of(s32 ticks_per_quarter, s32 beats_per_minute);
    void rewind(Section& section, const MusicSection& data) const;
    void start_section(s32 number, s32 rounds);
    void start_with_queued(s32 number);
    void stop_section(std::size_t number);
    void advance(std::size_t number);
    void handle(std::size_t number, const MusicEvent& event);
    void note_on(std::size_t number, const MusicEvent& event);
    void update_program_voices(std::size_t number, u8 channel);
    void set_voice_volume(const Voice& voice);
    void marker(std::size_t number, s32 value);
    void argument(Section& section, s32 value);

    VoiceOutput& output_;
    std::shared_ptr<const SoundBank> bank_;
    std::shared_ptr<const MusicTrack> track_;
    std::array<Section, kSections> sections_{};
    std::vector<Voice> voices_;
    Stereo volume_{127, 127};
    bool mono_ = false;

    s32 danger_ = 0;
    std::array<s32, 8> variables_{};
    std::array<Layers, 16> layers_{};
    std::array<Macro, 128> macros_{};
    std::array<s32, 8> queue_{};  // sections that start together with the next one
    std::size_t queued_ = 0;
    bool upper_half_ = false;  // the next section's number is 16 higher
    bool macro_runs_ = false;
};

}  // namespace blasto::view
