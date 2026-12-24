#pragma once

#include "types.h"

namespace oracle {

// The geometry coprocessor (COP2): registers and commands with the results and flags of the hardware.
class Gte {
public:
    u32 read_data(u32 reg) const;
    void write_data(u32 reg, u32 value);
    u32 read_control(u32 reg) const;
    void write_control(u32 reg, u32 value);
    void execute(u32 command);

    struct State {
        s16 v[3][4];  // V0..V2: x, y, z, padding
        u8 rgbc[4];
        u16 otz;
        s16 ir[4];
        s16 sxy[3][2];
        u16 sz[4];
        u8 rgb[3][4];
        u32 res1;
        s32 mac[4];
        u32 lzcs;
        s16 rot[3][3];
        s32 tr[3];
        s16 light[3][3];
        s32 bk[3];
        s16 color[3][3];
        s32 fc[3];
        s32 ofx, ofy;
        u16 h;
        s16 dqa;
        s32 dqb;
        s16 zsf3, zsf4;
        u32 flag;
    } s{};

private:
    s64 mac_check(int i, s64 value);
    void set_mac(int i, s64 value, int shift);
    s16 lim_b(int i, s32 value, bool lm);
    void set_mac_ir(int i, s64 value, int shift, bool lm);
    void set_mac0(s64 value);
    void push_sz(s32 value);
    void push_rgb();
    void transform(const s16 m[3][3], const s16* v, const s32* t, int shift, bool lm);
    void rtp(int vertex, int shift, bool lm, bool last);
    void light_transform(int vertex, int shift, bool lm);
    void color_transform(int shift, bool lm);
    void modulate(int shift, bool lm);
    void depth_cue(s64 r, s64 g, s64 b, int shift, bool lm);
    void normal_color(int vertex, int mode, int shift, bool lm);
};

}  // namespace oracle
