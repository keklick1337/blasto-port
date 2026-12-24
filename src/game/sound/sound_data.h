#pragma once

#include "game/state/types.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The converted sound files: which banks and which music a level has, what is in a bank, the notes of the music and the
// lines of speech. Read by the simulation (volumes, lengths, what answers a play) and by the view (samples, notes).
namespace blasto {

using ReadFile = std::function<std::optional<std::string>(const std::string& path)>;

enum class SoundKind : u8 {
    OneShot = 0,   // starts and is forgotten
    Tracked = 1,   // plays until it is stopped, once at a time; its volume, pan and note can change
    Sequence = 2,  // music
    Tracked3 = 3,
    AliasById = 7,
    AliasByIdKeep = 8,
    AliasBySlot = 9,       // the sound `alias_index` of the bank in slot `alias_slot`, with that one's volume and note
    AliasBySlotKeep = 10,  // the same with its own volume and note
    RandomGroup = 11,      // the first idle one of the next `count` sounds
    Unused = 13,
};

struct BankTone {
    s32 sample = 0;  // number of the WAV, 0 = none
    u8 volume = 0, pan = 64, centre_note = 60, fine_tune = 0, note_low = 0, note_high = 127;
    u8 bend_low = 0, bend_high = 0, mode = 0, priority = 0;
    u16 adsr1 = 0, adsr2 = 0;
};
struct BankProgram {
    u8 volume = 127, pan = 64;
    std::vector<BankTone> tones;  // every one that covers a note sounds
};
struct BankSound {
    SoundKind kind = SoundKind::Unused;
    u8 program = 0, note = 60, fine = 0;
    u8 count = 0;          // RandomGroup
    u8 alias_index = 0;    // aliases
    s32 alias_target = 0;  // aliases: slot, or the id of the bank
    s32 sequence = 0;      // Sequence: the first section, -1 = a single one
    u8 volume = 0;         // 0..127
    s16 pan = 0;           // degrees: 0 ahead, 90 right, 180 behind
    u8 category = 0;       // SoundCategory
};
struct SoundBank {
    u32 id = 0;
    std::string directory;  // of its samples: "sounds/AMFX/"
    s32 slot = -1;          // where the game loads it; -1: the first free one from 8 on
    u8 volume = 127, pan = 64;
    std::vector<BankProgram> programs;
    std::vector<BankSound> sounds;
};

struct MusicEvent {
    enum class Kind : u8 { Off, On, Control, Program, Bend, Tempo, LoopStart, LoopEnd, Marker };
    s32 tick = 0;  // from the start of the section
    Kind kind = Kind::Off;
    u8 channel = 0;
    s32 a = 0, b = 0;
};
struct MusicSection {
    s32 ticks_per_quarter = 480;
    s32 tempo = 500000;  // microseconds per quarter
    s32 length = 0;      // ticks
    std::vector<MusicEvent> events;
};
struct MusicTrack {
    u32 id = 0;
    std::vector<MusicSection> sections;
};

struct SpeechLine {
    std::string file;  // below speech/
    s32 sectors = 0;   // of the disc at 150 a second: the unit of the cut scenes' cues
};
struct SpeechFile {
    u32 id = 0;
    std::vector<SpeechLine> lines;
};

// One row of the level table.  // [D_800C15AC]
struct LevelSounds {
    std::string level;
    std::vector<u32> banks;
    std::string music;       // file name of the notes
    std::string music_bank;  // file name of the instruments
    s32 first_sound = 0;     // sound of the music bank that starts the music
    s32 reverb_type = 0;     // 1 room, 2..4 studios, 5 hall
    s32 reverb_depth = 0;    // 0..127
    s32 surface = 0;         // the default floor for steps
};

constexpr u32 kSpeechDialog = 0x676C646D;  // mdlg
constexpr u32 kSpeechCanned = 0x646E6163;  // cand: the cut scenes

// Empty / null when the file is missing or damaged; `error` tells why.
std::vector<LevelSounds> read_level_sounds(const ReadFile& read, std::string* error = nullptr);
std::shared_ptr<const SoundBank> read_sound_bank(const ReadFile& read, std::string_view file_name,
                                                 std::string* error = nullptr);
std::shared_ptr<const MusicTrack> read_music(const ReadFile& read, std::string_view name, std::string* error = nullptr);
SpeechFile read_speech(const ReadFile& read, u32 id, std::string* error = nullptr);

// "amfx" of 0x78666D61.
std::string id4_text(u32 id);

}  // namespace blasto
