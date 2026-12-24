#include "spu.h"

#include <algorithm>
#include <cstring>

namespace oracle {

u16 Spu::read(u32 offset) {
    u32 i = offset >> 1 & 0x1FF;
    if (i < 24 * 8 && (i & 7) == 6) return static_cast<u16>(voice[i / 8].env);
    switch (i) {
        case 0x19C / 2:
            return static_cast<u16>(endx);
        case 0x19E / 2:
            return static_cast<u16>(endx >> 16);
        case 0x1AE / 2:
            return regs[0x1AA / 2] & 0x3F;  // status: the transfer is never busy
        default:
            return regs[i];
    }
}

void Spu::write(u32 offset, u16 value) {
    u32 i = offset >> 1 & 0x1FF;
    regs[i] = value;
    if (i < 24 * 8) {
        Voice& v = voice[i / 8];
        if ((i & 7) == 6) v.env = static_cast<s16>(value);
        if ((i & 7) == 7) {
            v.repeat = value * 8u;
            v.repeat_set = 1;
        }
        return;
    }
    switch (i) {
        case 0x188 / 2:
        case 0x18A / 2: {
            int base = i == 0x188 / 2 ? 0 : 16;
            for (int b = 0; b < 16 && base + b < 24; b++) {
                if (value >> b & 1) key_on(base + b);
            }
            break;
        }
        case 0x18C / 2:
        case 0x18E / 2: {
            int base = i == 0x18C / 2 ? 0 : 16;
            for (int b = 0; b < 16 && base + b < 24; b++) {
                if ((value >> b & 1) && voice[base + b].phase) {
                    voice[base + b].phase = 4;
                    voice[base + b].env_wait = 0;
                }
            }
            break;
        }
        case 0x1A6 / 2:
            transfer = value * 8u;
            break;
        case 0x1A8 / 2: {
            std::memcpy(&ram[transfer & 0x7FFFE], &value, 2);
            transfer = (transfer + 2) & 0x7FFFF;
            break;
        }
        default:
            break;
    }
}

void Spu::dma(const u8* data, u32 bytes) {
    for (u32 i = 0; i < bytes; i++) ram[(transfer + i) & 0x7FFFF] = data[i];
    transfer = (transfer + bytes) & 0x7FFFF;
}

void Spu::dma_read(u8* data, u32 bytes) {
    for (u32 i = 0; i < bytes; i++) data[i] = ram[(transfer + i) & 0x7FFFF];
    transfer = (transfer + bytes) & 0x7FFFF;
}

void Spu::key_on(int n) {
    Voice& v = voice[n];
    v.addr = regs[n * 8 + 3] * 8u;
    v.repeat = v.addr;
    v.repeat_set = 0;
    v.frac = 0;
    v.pos = 28;
    v.hist[0] = v.hist[1] = v.last = 0;
    v.env = 0;
    v.env_wait = 0;
    v.phase = 1;
    v.ended = 0;
    endx &= ~(1u << n);
}

void Spu::decode(Voice& v) {
    static constexpr int kPos[5] = {0, 60, 115, 98, 122}, kNeg[5] = {0, 0, -52, -55, -60};
    const u8* b = &ram[v.addr & 0x7FFF0];
    int shift = b[0] & 15, filter = std::min(b[0] >> 4, 4);
    if (shift > 12) shift = 9;
    for (int i = 0; i < 28; i++) {
        int n = b[2 + i / 2] >> ((i & 1) * 4) & 15;
        int s = static_cast<s16>(n << 12) >> shift;
        s += (v.hist[0] * kPos[filter] + v.hist[1] * kNeg[filter] + 32) >> 6;
        s = std::clamp(s, -0x8000, 0x7FFF);
        v.hist[1] = v.hist[0];
        v.hist[0] = v.block[i] = static_cast<s16>(s);
    }
    v.pos = 0;
    int n = static_cast<int>(&v - voice);
    if ((b[1] & 4) && !v.repeat_set) v.repeat = v.addr;
    v.addr = (v.addr + 16) & 0x7FFFF;
    if (b[1] & 1) {
        endx |= 1u << n;
        v.addr = v.repeat;
        if (!(b[1] & 2)) v.ended = 1;
    }
}

void Spu::envelope(int i) {
    Voice& v = voice[i];
    u32 lo = regs[i * 8 + 4], hi = regs[i * 8 + 5];
    u32 rate = 0;
    bool exponential = false, down = false;
    switch (v.phase) {
        case 1:
            rate = lo >> 8 & 0x7F;
            exponential = lo & 0x8000;
            break;
        case 2:
            rate = (lo >> 4 & 15) * 4;
            exponential = down = true;
            break;
        case 3:
            rate = hi >> 6 & 0x7F;
            exponential = hi & 0x8000;
            down = hi & 0x4000;
            break;
        case 4:
            rate = (hi & 31) * 4;
            exponential = hi & 0x20;
            down = true;
            break;
        default:
            return;
    }
    if (v.env_wait > 0) {
        v.env_wait--;
        return;
    }
    int shift = static_cast<int>(rate >> 2), step = static_cast<int>(rate & 3);
    u32 cycles = 1u << std::max(0, shift - 11);
    s32 delta = (down ? -8 + step : 7 - step) << std::max(0, 11 - shift);
    if (exponential && !down && v.env > 0x6000) cycles *= 4;
    if (exponential && down) delta = delta * v.env >> 15;
    if (rate == 0x7F) return;  // never steps
    v.env_wait = cycles - 1;
    v.env = std::clamp(v.env + delta, 0, 0x7FFF);
    if (v.phase == 1 && v.env == 0x7FFF) {
        v.phase = 2;
        v.env_wait = 0;
    } else if (v.phase == 2 && v.env <= static_cast<s32>(((lo & 15) + 1) * 0x800)) {
        v.phase = 3;
        v.env_wait = 0;
    } else if (v.phase == 4 && v.env == 0) {
        v.phase = 0;
    }
}

void Spu::advance(u32 samples) {
    for (u32 k = 0; k < samples; k++) {
        s32 left = 0, right = 0;
        for (int i = 0; i < 24; i++) {
            Voice& v = voice[i];
            if (!v.phase) continue;
            if (v.pos >= 28) {
                if (v.ended) {  // the end flag without repeat silences the voice at once
                    v.phase = 0;
                    v.env = 0;
                    continue;
                }
                s32 keep = v.pos - 28;
                decode(v);
                v.pos = keep;
            }
            if (capture) {
                s32 s = v.block[v.pos];
                s32 m = v.last + ((s - v.last) * static_cast<s32>(v.frac) >> 12);
                m = m * v.env >> 15;
                auto volume = [&](u16 r) { return r & 0x8000 ? 0 : static_cast<s32>(static_cast<s16>(r << 1)); };
                left += m * volume(regs[i * 8]) >> 15;
                right += m * volume(regs[i * 8 + 1]) >> 15;
            }
            envelope(i);
            v.frac += std::min<u32>(regs[i * 8 + 2], 0x4000);
            while (v.frac >= 0x1000) {
                v.frac -= 0x1000;
                v.last = v.block[std::min(v.pos, 27)];
                v.pos++;
            }
        }
        if (capture) {
            auto master = [&](s32 s, u16 r) {
                return static_cast<s16>(std::clamp(s * static_cast<s16>(r << 1) >> 15, -0x8000, 0x7FFF));
            };
            capture->push_back(master(left, regs[0x180 / 2]));
            capture->push_back(master(right, regs[0x182 / 2]));
        }
    }
}

}  // namespace oracle
