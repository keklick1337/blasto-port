// Where voices are heard: the mixer, or a list in a test.
#pragma once

#include "view/sound/voice_math.h"

namespace blasto::view {

struct VoiceStart {
    const SoundBank* bank = nullptr;
    const BankTone* tone = nullptr;
    Stereo volume;  // 0..kFullVoice
    s32 pitch = 0;  // 4096 = 44100 Hz
    s32 note = 0;
    bool music = false;
};

class VoiceOutput {
public:
    virtual ~VoiceOutput() = default;
    virtual u64 start(const VoiceStart& voice) = 0;  // 0 = not heard; the other functions take that too
    virtual void set_volume(u64 voice, const Stereo& volume) = 0;
    virtual void set_pitch(u64 voice, s32 pitch) = 0;
    virtual void release(u64 voice) = 0;
};

}  // namespace blasto::view
