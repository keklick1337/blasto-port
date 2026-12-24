#include "view/sound/voice_math.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace blasto::view {
namespace {

void lean(Stereo& v, s32 pan) {  // 0..127, 64 in the middle
    if (pan < 64) {
        v.right = v.right * pan / 63;
    } else {
        v.left = v.left * (127 - pan) / 63;
    }
}

void same(Stereo& v) { v.left = v.right = std::max(v.left, v.right); }

s32 pitch_at(s32 semitone, s32 sixteenth) {
    // 4096 * 2^(i / 192), cut off, as the library's table has it.
    static const std::array<s32, 192> kTable = [] {
        std::array<s32, 192> table{};
        for (int i = 0; i < 192; ++i) {
            table[static_cast<std::size_t>(i)] = static_cast<s32>(4096.0 * std::exp2(i / 192.0) + 1e-9);
        }
        return table;
    }();
    const s32 octave = semitone / 12 - 5;
    const s32 index = std::clamp(semitone % 12 * 16 + sixteenth, 0, 191);
    const s32 pitch = kTable[static_cast<std::size_t>(index)];
    return (octave > 0 ? pitch << std::min(octave, 15) : pitch >> std::min(-octave, 15)) & 0xFFFF;
}

}  // namespace

Stereo place(s32 volume, s32 degrees, s32 category_volume, bool mono) {
    const s32 v = volume * category_volume / 127;
    if (v == 0) return {};
    s32 behind = 0;
    s32 front = degrees;
    if (degrees > 90 && degrees < 270) {
        behind = 90 - std::abs(degrees - 180);
        front = 180 - degrees;
        if (front < 0) front += 360;
    }
    if (front > 90) front -= 360;
    const s32 pan = (front + 91) * 127 / 180;
    Stereo out;
    if (mono) {
        out.left = out.right = behind != 0 ? v * 95 / 100 : v;
        return out;
    }
    if (pan == 64) {
        out = {v, v};
    } else if (pan < 64) {
        out = {v, v * pan / 64};
    } else {
        out = {v * (127 - pan) / 64, v};
    }
    out.left -= out.left / 4 * behind / 90;
    out.right -= out.right / 4 * behind / 90;
    if (out.left == 0) out.left = 1;
    if (out.right == 0) out.right = 1;
    return out;
}

Stereo shot_volume(const Stereo& at, const SoundBank& bank, const BankProgram& program, const BankTone& tone,
                   bool mono) {
    s32 volume = at.left;
    s32 pan = 64;
    if (at.right < at.left) {
        pan = (at.right << 6) / at.left;
    } else if (at.left < at.right) {
        volume = at.right;
        pan = 127 - (at.left << 6) / at.right;
    }
    if (volume == 0) return {};
    s32 v = volume * (bank.volume * kFullVoice) / 16129;
    v = v * program.volume * tone.volume / 16129;
    Stereo out{v, v};
    lean(out, tone.pan);
    lean(out, program.pan);
    lean(out, pan);
    if (mono) same(out);
    return out;
}

Stereo tracked_volume(const Stereo& at, const SoundBank& bank, const BankProgram& program, const BankTone& tone) {
    s32 level = at.right;
    s32 pan = 64;
    if (at.right < at.left) {
        level = at.left;
        pan = (at.right << 6) / at.left;
    } else if (at.right != 0) {
        pan = 127 - at.left * 63 / at.right;
    }
    s32 v = bank.volume * 43;
    v = v * program.volume / 127;
    v = v * tone.volume / 127;
    v = v * level / 127;
    Stereo out{v, v};
    for (const s32 lean_to :
         {static_cast<s32>(bank.pan), static_cast<s32>(program.pan), static_cast<s32>(tone.pan), pan}) {
        if (lean_to <= 64) {
            out.right = out.right * lean_to / 64;
        } else {
            out.left = out.left * (127 - lean_to) / 64;
        }
    }
    return out;
}

Stereo note_volume(const NoteVolume& note, const Stereo& music, const SoundBank& bank, const BankProgram& program,
                   const BankTone& tone, bool mono) {
    s32 v = note.velocity * note.channel / 127;
    v = v * (bank.volume * kFullVoice) / 16129;
    v = v * note.program * tone.volume / 16129;
    Stereo out{v * music.left / 127, v * music.right / 127};
    lean(out, tone.pan);
    lean(out, program.pan);
    lean(out, note.channel_pan);
    if (mono) same(out);
    out.left = out.left * out.left / kFullVoice;
    out.right = out.right * out.right / kFullVoice;
    return out;
}

s32 note_pitch(s32 note, s32 fine, const BankTone& tone) {
    s32 sixteenth = (fine + tone.fine_tune) / 8;
    s32 semitone = note + 60 - tone.centre_note;
    if (sixteenth >= 16) {
        sixteenth -= 16;
        ++semitone;
    }
    // Below its table the library finds zeros: the note stands still and is not heard.
    return semitone < 0 ? 0 : pitch_at(semitone, sixteenth);
}

s32 bent_pitch(s32 note, s32 bend, const BankTone& tone) {
    bend -= 64;
    if (bend > 0) {
        const s32 by = bend * tone.bend_high;
        return note_pitch(note + by / 63, by % 63 * 2, tone);
    }
    if (bend < 0) {
        const s32 by = bend * tone.bend_low;
        return note_pitch(note + by / 64 - 1, by % 64 * 2 + 127, tone);
    }
    return note_pitch(note, 0, tone);
}

}  // namespace blasto::view
