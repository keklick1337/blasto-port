#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// Sound banks: VH (a PsyQ VAB header with the game's own table of sounds inside) and VHB (the ADPCM samples).
// See docs/FORMATS.md, "Sound banks".
namespace blasto::fmt {

struct BankTone {
    std::uint8_t priority = 0;
    std::uint8_t mode = 0;          // 4: reverb
    std::uint8_t volume = 0;        // 0..127
    std::uint8_t pan = 64;          // 0 left, 64 centre, 127 right
    std::uint8_t centre_note = 60;  // plays the sample at 44100 Hz
    std::uint8_t fine_tune = 0;     // 0..127: raises the pitch by that many 1/128 of a semitone
    std::uint8_t note_low = 0;
    std::uint8_t note_high = 127;
    std::uint8_t vibrato_width = 0;
    std::uint8_t vibrato_time = 0;
    std::uint8_t portamento_width = 0;
    std::uint8_t portamento_time = 0;
    std::uint8_t bend_low = 0;  // semitones
    std::uint8_t bend_high = 0;
    std::uint16_t adsr1 = 0;  // the sound chip's envelope registers
    std::uint16_t adsr2 = 0;
    std::uint16_t sample = 0;  // 1-based, 0: none
};

struct BankProgram {
    std::uint8_t volume = 0;
    std::uint8_t pan = 64;
    std::uint8_t mode = 0;
    std::uint8_t priority = 0;
    std::vector<BankTone> tones;  // all that cover a note sound together
};

// How a sound of the game's table plays.
enum class SoundKind : std::uint8_t {
    OneShot = 0,   // starts and is forgotten
    Tracked = 1,   // one at a time; its volume, pan and pitch can change and it can be stopped
    Sequence = 2,  // music
    Tracked3 = 3,
    AliasById = 7,      // the sound `program` of the bank named by `target`, with its own settings
    AliasByIdKeep = 8,  // the same with this entry's settings
    AliasBySlot = 9,    // as 7 and 8, the bank by its slot number
    AliasBySlotKeep = 10,
    RandomGroup = 11,  // the first idle one of the next `program` entries
    Unused = 13,
};

struct BankSound {
    SoundKind kind = SoundKind::Unused;
    std::uint16_t flags = 0;       // as stored
    std::uint8_t alias_index = 0;  // kinds 7..10: entry in the target bank
    std::int8_t sequence = 0;      // kind 2: first sequence of the music, -1: a single one
    std::uint8_t program = 0;      // kinds 0, 1, 3
    std::uint8_t tone = 0;
    std::uint8_t note = 60;
    std::uint8_t fine = 0;      // of the note, 0..127
    std::uint8_t volume = 0;    // default, 0..127
    std::int16_t pan = 0;       // default, degrees: 0 ahead, 90 right, 180 behind, 270 left
    std::uint8_t category = 0;  // volume setting it follows: 0 effects, 1 music, 2 speech
    std::uint32_t target = 0;   // kind 2: id of the music; kinds 7, 8: id of the bank; kinds 9, 10: its slot
};

struct SoundBank {
    std::string id;          // four characters
    std::int32_t slot = -1;  // the game's bank slot; -1: any free one of 8..15
    std::uint8_t volume = 127;
    std::uint8_t pan = 64;
    std::vector<BankProgram> programs;               // indexed by program number
    std::vector<BankSound> sounds;                   // what scripts and code name by number
    std::vector<std::vector<std::uint8_t>> samples;  // SPU-ADPCM; samples[0] is empty
};

// `body` is the VHB file. The sizes of the samples must add up to it.
sh::Result<SoundBank> parse_sound_bank(Bytes header, Bytes body);

// A 32-bit id as the four characters it stands for ("amfx").
std::string bank_id_text(std::uint32_t id);

}  // namespace blasto::fmt
