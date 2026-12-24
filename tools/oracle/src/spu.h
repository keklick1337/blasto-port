#pragma once

#include <vector>

#include "types.h"

namespace oracle {

// The sound chip seen through its registers: enough for libspu and libsnd to run unchanged and for voices to end when
// their sample or their release ends. Mixing to PCM is optional (no reverb, linear interpolation).
class Spu {
public:
    Spu() : ram(0x80000) {}

    u16 read(u32 offset);  // offset from 1F801C00
    void write(u32 offset, u16 value);
    void dma(const u8* data, u32 bytes);  // to sound RAM at the transfer address
    void dma_read(u8* data, u32 bytes);
    void advance(u32 samples);

    struct Voice {
        u32 addr = 0;  // current ADPCM block, bytes
        u32 repeat = 0;
        u32 frac = 0;  // 4096 per sample
        s32 pos = 28;  // sample within the block
        s16 block[28]{};
        s16 hist[2]{};
        s16 last = 0, pad0 = 0;  // no padding in what snapshots hold
        s32 env = 0;
        u32 env_wait = 0;
        u8 phase = 0;  // 0 off, 1 attack, 2 decay, 3 sustain, 4 release
        u8 ended = 0;
        u8 repeat_set = 0, pad1 = 0;
    } voice[24];

    u16 regs[0x200]{};
    u32 transfer = 0;
    u32 endx = 0;
    std::vector<u8> ram;

    std::vector<s16>* capture = nullptr;  // stereo PCM when set

private:
    void key_on(int v);
    void decode(Voice& v);
    void envelope(int i);
};

}  // namespace oracle
