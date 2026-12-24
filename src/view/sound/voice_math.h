// The arithmetic of the console's sound library: how a volume, a direction and a note become the numbers of the chip.
#pragma once

#include "game/sound/sound_data.h"

namespace blasto::view {

// Left and right: 0..127 as the library takes them, or 0..kFullVoice as the chip does.
struct Stereo {
    s32 left = 0, right = 0;
    bool operator==(const Stereo&) const = default;
};
constexpr s32 kFullVoice = 16383;

// A volume 0..127 seen from `degrees` (0 ahead, 90 right, 180 behind), times the player's volume for its kind.
// Behind, sounds are up to a quarter weaker.  // [80075BAC]
Stereo place(s32 volume, s32 degrees, s32 category_volume, bool mono);

// A sound that starts and is forgotten.  // [SsVoKeyOn]
Stereo shot_volume(const Stereo& at, const SoundBank& bank, const BankProgram& program, const BankTone& tone,
                   bool mono);
// A sound that can be changed while it plays: a third as loud.  // [800758C0]
Stereo tracked_volume(const Stereo& at, const SoundBank& bank, const BankProgram& program, const BankTone& tone);
// A note of the music.
struct NoteVolume {
    s32 velocity = 0, channel = 127, channel_pan = 64, program = 127;
};
Stereo note_volume(const NoteVolume& note, const Stereo& music, const SoundBank& bank, const BankProgram& program,
                   const BankTone& tone, bool mono);

// The chip's pitch: 4096 = 44100 Hz.  // [note2pitch2]
s32 note_pitch(s32 note, s32 fine, const BankTone& tone);
// The same with the pitch wheel at `bend`, 0..127, 64 = the middle.  // [_SsVmPBVoice]
s32 bent_pitch(s32 note, s32 bend, const BankTone& tone);

}  // namespace blasto::view
