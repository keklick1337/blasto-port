#pragma once

#include "formats/blasto/data_view.h"
#include "formats/common/status.h"

#include <cstdint>
#include <string>
#include <vector>

// MMD: the music of a level, a set of MIDI-like sequences (PsyQ SEP) that start each other by markers. MDI is the same
// with a single sequence (PsyQ SEQ). See docs/FORMATS.md, "Music".
namespace blasto::fmt {

// A MIDI event. `status` holds the channel in its low four bits; running status is resolved.
struct MusicEvent {
    enum class Kind : std::uint8_t {
        NoteOff,    // a = note (the files write "note on, velocity 0")
        NoteOn,     // a = note, b = velocity 1..127
        Control,    // a = controller, b = value; without the ones that make the kinds below
        Program,    // a = program of the VAB
        PitchBend,  // value = 0..16383, 8192 = none
        Tempo,      // value = microseconds for a quarter note
        LoopStart,  // value = repeats, 127 = for ever
        LoopEnd,
        Marker,  // a = a byte for the marker interpreter
    };
    std::uint32_t tick = 0;  // from the start of the sequence
    Kind kind = Kind::Control;
    std::uint8_t channel = 0;
    std::uint8_t a = 0;
    std::uint8_t b = 0;
    std::uint32_t value = 0;
};

struct MusicSequence {
    std::uint16_t ticks_per_quarter = 0;
    std::uint32_t tempo = 0;  // microseconds for a quarter note, before the first Tempo event
    std::uint8_t beats = 4;   // time signature
    std::uint8_t beat_unit_log2 = 2;
    std::vector<MusicEvent> events;
    std::uint32_t length = 0;  // tick of the end mark
};

struct Music {
    std::string id;    // four characters; what the bank's sequence entries refer to
    std::string bank;  // id of the sound bank it plays with
    std::vector<MusicSequence> sequences;
    std::int64_t trailing_bytes = 0;  // padding after the last sequence
};

sh::Result<Music> parse_music(Bytes file);

// The speed the console's sequencer plays at. It works in whole beats per minute (`initial`: the header's tempo rounds
// to the nearest, a Tempo event rounds down) and advances a multiple of 1/10 tick 120 times a second.
double sequencer_ticks_per_second(std::uint16_t ticks_per_quarter, std::uint32_t tempo, bool initial);

}  // namespace blasto::fmt
