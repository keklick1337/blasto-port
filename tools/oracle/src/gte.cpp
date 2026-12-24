#include "gte.h"

#include <algorithm>
#include <bit>

namespace oracle {
namespace {

// The reciprocal table of the hardware's unsigned Newton-Raphson division.
struct UnrTable {
    u8 t[257];
    constexpr UnrTable() : t{} {
        for (int i = 0; i < 257; i++) {
            int v = (0x40000 / (i + 0x100) + 1) / 2 - 0x101;
            t[i] = static_cast<u8>(v < 0 ? 0 : v);
        }
    }
};
constexpr UnrTable kUnr;

u32 divide(u32 h, u32 sz, u32& flag) {
    if (h >= sz * 2) {
        flag |= 1u << 17;
        return 0x1FFFF;
    }
    int z = std::countl_zero(static_cast<u16>(sz));
    u64 n = static_cast<u64>(h) << z;
    u32 d = sz << z;
    u32 u = kUnr.t[(d - 0x7FC0) >> 7] + 0x101u;
    d = (0x2000080 - d * u) >> 8;
    d = (0x0000080 + d * u) >> 8;
    return static_cast<u32>(std::min<u64>(0x1FFFF, (n * d + 0x8000) >> 16));
}

}  // namespace

u32 Gte::read_data(u32 reg) const {
    switch (reg) {
        case 0:
        case 2:
        case 4:
            return static_cast<u16>(s.v[reg / 2][0]) | static_cast<u32>(static_cast<u16>(s.v[reg / 2][1])) << 16;
        case 1:
        case 3:
        case 5:
            return static_cast<u32>(static_cast<s32>(s.v[reg / 2][2]));
        case 6:
            return s.rgbc[0] | s.rgbc[1] << 8 | s.rgbc[2] << 16 | static_cast<u32>(s.rgbc[3]) << 24;
        case 7:
            return s.otz;
        case 8:
        case 9:
        case 10:
        case 11:
            return static_cast<u32>(static_cast<s32>(s.ir[reg - 8]));
        case 12:
        case 13:
        case 14:
        case 15: {
            u32 i = std::min(reg - 12, 2u);
            return static_cast<u16>(s.sxy[i][0]) | static_cast<u32>(static_cast<u16>(s.sxy[i][1])) << 16;
        }
        case 16:
        case 17:
        case 18:
        case 19:
            return s.sz[reg - 16];
        case 20:
        case 21:
        case 22: {
            const u8* c = s.rgb[reg - 20];
            return c[0] | c[1] << 8 | c[2] << 16 | static_cast<u32>(c[3]) << 24;
        }
        case 23:
            return s.res1;
        case 24:
        case 25:
        case 26:
        case 27:
            return static_cast<u32>(s.mac[reg - 24]);
        case 28:
        case 29: {
            auto c = [&](int i) { return static_cast<u32>(std::clamp(s.ir[i] / 0x80, 0, 0x1F)); };
            return c(1) | c(2) << 5 | c(3) << 10;
        }
        case 30:
            return s.lzcs;
        case 31:
            return static_cast<u32>(std::countl_zero(s.lzcs & 0x80000000 ? ~s.lzcs : s.lzcs));
    }
    return 0;
}

void Gte::write_data(u32 reg, u32 value) {
    switch (reg) {
        case 0:
        case 2:
        case 4:
            s.v[reg / 2][0] = static_cast<s16>(value);
            s.v[reg / 2][1] = static_cast<s16>(value >> 16);
            break;
        case 1:
        case 3:
        case 5:
            s.v[reg / 2][2] = static_cast<s16>(value);
            break;
        case 6:
            for (int i = 0; i < 4; i++) s.rgbc[i] = static_cast<u8>(value >> (i * 8));
            break;
        case 7:
            s.otz = static_cast<u16>(value);
            break;
        case 8:
        case 9:
        case 10:
        case 11:
            s.ir[reg - 8] = static_cast<s16>(value);
            break;
        case 12:
        case 13:
        case 14:
            s.sxy[reg - 12][0] = static_cast<s16>(value);
            s.sxy[reg - 12][1] = static_cast<s16>(value >> 16);
            break;
        case 15:
            for (int i = 0; i < 2; i++) {
                s.sxy[0][i] = s.sxy[1][i];
                s.sxy[1][i] = s.sxy[2][i];
            }
            s.sxy[2][0] = static_cast<s16>(value);
            s.sxy[2][1] = static_cast<s16>(value >> 16);
            break;
        case 16:
        case 17:
        case 18:
        case 19:
            s.sz[reg - 16] = static_cast<u16>(value);
            break;
        case 20:
        case 21:
        case 22:
            for (int i = 0; i < 4; i++) s.rgb[reg - 20][i] = static_cast<u8>(value >> (i * 8));
            break;
        case 23:
            s.res1 = value;
            break;
        case 24:
        case 25:
        case 26:
        case 27:
            s.mac[reg - 24] = static_cast<s32>(value);
            break;
        case 28:
            s.ir[1] = static_cast<s16>((value & 0x1F) * 0x80);
            s.ir[2] = static_cast<s16>((value >> 5 & 0x1F) * 0x80);
            s.ir[3] = static_cast<s16>((value >> 10 & 0x1F) * 0x80);
            break;
        case 30:
            s.lzcs = value;
            break;
        default:
            break;  // 29 and 31 are read only
    }
}

namespace {

u32 read_matrix(const s16 m[3][3], u32 i) {
    if (i == 4) return static_cast<u32>(static_cast<s32>(m[2][2]));
    const s16* p = &m[0][0] + i * 2;
    return static_cast<u16>(p[0]) | static_cast<u32>(static_cast<u16>(p[1])) << 16;
}

void write_matrix(s16 m[3][3], u32 i, u32 value) {
    if (i == 4) {
        m[2][2] = static_cast<s16>(value);
        return;
    }
    s16* p = &m[0][0] + i * 2;
    p[0] = static_cast<s16>(value);
    p[1] = static_cast<s16>(value >> 16);
}

}  // namespace

u32 Gte::read_control(u32 reg) const {
    if (reg < 5) return read_matrix(s.rot, reg);
    if (reg < 8) return static_cast<u32>(s.tr[reg - 5]);
    if (reg < 13) return read_matrix(s.light, reg - 8);
    if (reg < 16) return static_cast<u32>(s.bk[reg - 13]);
    if (reg < 21) return read_matrix(s.color, reg - 16);
    if (reg < 24) return static_cast<u32>(s.fc[reg - 21]);
    switch (reg) {
        case 24:
            return static_cast<u32>(s.ofx);
        case 25:
            return static_cast<u32>(s.ofy);
        case 26:
            return static_cast<u32>(static_cast<s32>(static_cast<s16>(s.h)));  // reads sign extended
        case 27:
            return static_cast<u32>(static_cast<s32>(s.dqa));
        case 28:
            return static_cast<u32>(s.dqb);
        case 29:
            return static_cast<u32>(static_cast<s32>(s.zsf3));
        case 30:
            return static_cast<u32>(static_cast<s32>(s.zsf4));
        default:
            return s.flag;
    }
}

void Gte::write_control(u32 reg, u32 value) {
    if (reg < 5) {
        write_matrix(s.rot, reg, value);
    } else if (reg < 8) {
        s.tr[reg - 5] = static_cast<s32>(value);
    } else if (reg < 13) {
        write_matrix(s.light, reg - 8, value);
    } else if (reg < 16) {
        s.bk[reg - 13] = static_cast<s32>(value);
    } else if (reg < 21) {
        write_matrix(s.color, reg - 16, value);
    } else if (reg < 24) {
        s.fc[reg - 21] = static_cast<s32>(value);
    } else {
        switch (reg) {
            case 24:
                s.ofx = static_cast<s32>(value);
                break;
            case 25:
                s.ofy = static_cast<s32>(value);
                break;
            case 26:
                s.h = static_cast<u16>(value);
                break;
            case 27:
                s.dqa = static_cast<s16>(value);
                break;
            case 28:
                s.dqb = static_cast<s32>(value);
                break;
            case 29:
                s.zsf3 = static_cast<s16>(value);
                break;
            case 30:
                s.zsf4 = static_cast<s16>(value);
                break;
            default:
                s.flag = value & 0x7FFFF000;
                if (value & 0x7F87E000) s.flag |= 0x80000000;
                break;
        }
    }
}

// MAC1..3 are accumulated in 44 bits; every partial sum sets the overflow flags and wraps.
s64 Gte::mac_check(int i, s64 value) {
    if (value > 0x7FFFFFFFFFFLL) s.flag |= 1u << (31 - i);
    if (value < -0x80000000000LL) s.flag |= 1u << (28 - i);
    return value << 20 >> 20;
}

void Gte::set_mac(int i, s64 value, int shift) { s.mac[i] = static_cast<s32>(mac_check(i, value) >> shift); }

s16 Gte::lim_b(int i, s32 value, bool lm) {
    s32 low = lm ? 0 : -0x8000;
    if (value < low || value > 0x7FFF) {
        s.flag |= 1u << (25 - i);
        return static_cast<s16>(std::clamp(value, low, 0x7FFF));
    }
    return static_cast<s16>(value);
}

void Gte::set_mac_ir(int i, s64 value, int shift, bool lm) {
    set_mac(i, value, shift);
    s.ir[i] = lim_b(i, s.mac[i], lm);
}

void Gte::set_mac0(s64 value) {
    if (value > 0x7FFFFFFFLL) s.flag |= 1u << 16;
    if (value < -0x80000000LL) s.flag |= 1u << 15;
    s.mac[0] = static_cast<s32>(value);
}

void Gte::push_sz(s32 value) {
    if (value < 0 || value > 0xFFFF) {
        s.flag |= 1u << 18;
        value = std::clamp(value, 0, 0xFFFF);
    }
    s.sz[0] = s.sz[1];
    s.sz[1] = s.sz[2];
    s.sz[2] = s.sz[3];
    s.sz[3] = static_cast<u16>(value);
}

void Gte::push_rgb() {
    std::copy_n(s.rgb[1], 4, s.rgb[0]);
    std::copy_n(s.rgb[2], 4, s.rgb[1]);
    for (int i = 0; i < 3; i++) {
        s32 c = s.mac[i + 1] >> 4;
        if (c < 0 || c > 0xFF) {
            s.flag |= 1u << (21 - i);
            c = std::clamp(c, 0, 0xFF);
        }
        s.rgb[2][i] = static_cast<u8>(c);
    }
    s.rgb[2][3] = s.rgbc[3];
}

void Gte::transform(const s16 m[3][3], const s16* v, const s32* t, int shift, bool lm) {
    for (int i = 0; i < 3; i++) {
        s64 r = mac_check(i + 1, static_cast<s64>(t ? t[i] : 0) * 0x1000 + m[i][0] * v[0]);
        r = mac_check(i + 1, r + m[i][1] * v[1]);
        set_mac_ir(i + 1, r + m[i][2] * v[2], shift, lm);
    }
}

void Gte::rtp(int vertex, int shift, bool lm, bool last) {
    const s16* v = s.v[vertex];
    s64 z = 0;
    for (int i = 0; i < 3; i++) {
        s64 r = mac_check(i + 1, static_cast<s64>(s.tr[i]) * 0x1000 + s.rot[i][0] * v[0]);
        r = mac_check(i + 1, r + s.rot[i][1] * v[1]);
        r = mac_check(i + 1, r + s.rot[i][2] * v[2]);
        s.mac[i + 1] = static_cast<s32>(r >> shift);
        z = r;
    }
    s.ir[1] = lim_b(1, s.mac[1], lm);
    s.ir[2] = lim_b(2, s.mac[2], lm);
    // The flag of IR3 looks at the value shifted by 12 whatever the shift of the command; the value itself does not.
    s32 z12 = static_cast<s32>(z >> 12);
    if (z12 < -0x8000 || z12 > 0x7FFF) s.flag |= 1u << 22;
    s.ir[3] = static_cast<s16>(std::clamp(s.mac[3], lm ? 0 : -0x8000, 0x7FFF));
    push_sz(z12);

    s64 q = divide(s.h, s.sz[3], s.flag);
    std::copy_n(s.sxy[1], 2, s.sxy[0]);
    std::copy_n(s.sxy[2], 2, s.sxy[1]);
    const s32 offset[2] = {s.ofx, s.ofy};
    for (int i = 0; i < 2; i++) {
        s64 r = q * s.ir[i + 1] + offset[i];
        set_mac0(r);
        s64 c = r >> 16;
        if (c < -0x400 || c > 0x3FF) {
            s.flag |= 1u << (14 - i);
            c = std::clamp<s64>(c, -0x400, 0x3FF);
        }
        s.sxy[2][i] = static_cast<s16>(c);
    }
    if (last) {
        s64 r = q * s.dqa + s.dqb;
        set_mac0(r);
        s64 p = r >> 12;
        if (p < 0 || p > 0x1000) {
            s.flag |= 1u << 12;
            p = std::clamp<s64>(p, 0, 0x1000);
        }
        s.ir[0] = static_cast<s16>(p);
    }
}

void Gte::light_transform(int vertex, int shift, bool lm) { transform(s.light, s.v[vertex], nullptr, shift, lm); }

void Gte::color_transform(int shift, bool lm) {
    const s16 v[3] = {s.ir[1], s.ir[2], s.ir[3]};
    transform(s.color, v, s.bk, shift, lm);
}

void Gte::modulate(int shift, bool lm) {
    for (int i = 0; i < 3; i++) set_mac_ir(i + 1, static_cast<s64>(s.rgbc[i]) * s.ir[i + 1] << 4, shift, lm);
}

// MAC = in + (FC - in) * IR0, with the difference saturated without the lm bit.
void Gte::depth_cue(s64 r, s64 g, s64 b, int shift, bool lm) {
    const s64 in[3] = {r, g, b};
    for (int i = 0; i < 3; i++) set_mac_ir(i + 1, (static_cast<s64>(s.fc[i]) << 12) - in[i], shift, false);
    for (int i = 0; i < 3; i++) set_mac_ir(i + 1, static_cast<s64>(s.ir[i + 1]) * s.ir[0] + in[i], shift, lm);
}

// mode 0: NCS, 1: NCCS, 2: NCDS.
void Gte::normal_color(int vertex, int mode, int shift, bool lm) {
    light_transform(vertex, shift, lm);
    color_transform(shift, lm);
    if (mode == 1) {
        modulate(shift, lm);
    } else if (mode == 2) {
        s64 c[3];
        for (int i = 0; i < 3; i++) c[i] = static_cast<s64>(s.rgbc[i]) * s.ir[i + 1] << 4;
        depth_cue(c[0], c[1], c[2], shift, lm);
    }
    push_rgb();
}

void Gte::execute(u32 command) {
    int shift = command & 1 << 19 ? 12 : 0;
    bool lm = command & 1 << 10;
    s.flag = 0;
    switch (command & 0x3F) {
        case 0x01:
            rtp(0, shift, lm, true);
            break;
        case 0x06: {  // NCLIP
            const auto& p = s.sxy;
            set_mac0(static_cast<s64>(p[0][0]) * (p[1][1] - p[2][1]) + static_cast<s64>(p[1][0]) * (p[2][1] - p[0][1]) +
                     static_cast<s64>(p[2][0]) * (p[0][1] - p[1][1]));
            break;
        }
        case 0x0C: {  // OP: cross product of the rotation matrix's diagonal and IR
            s64 d1 = s.rot[0][0], d2 = s.rot[1][1], d3 = s.rot[2][2];
            s64 a = s.ir[1], b = s.ir[2], c = s.ir[3];
            set_mac_ir(1, c * d2 - b * d3, shift, lm);
            set_mac_ir(2, a * d3 - c * d1, shift, lm);
            set_mac_ir(3, b * d1 - a * d2, shift, lm);
            break;
        }
        case 0x10:
            depth_cue(static_cast<s64>(s.rgbc[0]) << 16, static_cast<s64>(s.rgbc[1]) << 16,
                      static_cast<s64>(s.rgbc[2]) << 16, shift, lm);
            push_rgb();
            break;
        case 0x11:
            depth_cue(static_cast<s64>(s.ir[1]) << 12, static_cast<s64>(s.ir[2]) << 12, static_cast<s64>(s.ir[3]) << 12,
                      shift, lm);
            push_rgb();
            break;
        case 0x12: {  // MVMVA
            const s16 garbage[3][3] = {{static_cast<s16>(-(s.rgbc[0] << 4)), static_cast<s16>(s.rgbc[0] << 4), s.ir[0]},
                                       {s.rot[0][2], s.rot[0][2], s.rot[0][2]},
                                       {s.rot[1][1], s.rot[1][1], s.rot[1][1]}};
            u32 mx = command >> 17 & 3, vx = command >> 15 & 3, tx = command >> 13 & 3;
            const s16(*m)[3] = mx == 0 ? s.rot : mx == 1 ? s.light : mx == 2 ? s.color : garbage;
            s16 v[3];
            for (int i = 0; i < 3; i++) v[i] = vx == 3 ? s.ir[i + 1] : s.v[vx][i];
            if (tx == 2) {  // hardware bug: the far colour vector and the first column only reach the flags
                for (int i = 0; i < 3; i++) {
                    s64 r = mac_check(i + 1, (static_cast<s64>(s.fc[i]) << 12) + m[i][0] * v[0]);
                    lim_b(i + 1, static_cast<s32>(r >> shift), false);
                    r = mac_check(i + 1, static_cast<s64>(m[i][1]) * v[1]);
                    set_mac_ir(i + 1, r + m[i][2] * v[2], shift, lm);
                }
            } else {
                transform(m, v, tx == 0 ? s.tr : tx == 1 ? s.bk : nullptr, shift, lm);
            }
            break;
        }
        case 0x13:
            normal_color(0, 2, shift, lm);
            break;
        case 0x14: {  // CDP
            color_transform(shift, lm);
            s64 c[3];
            for (int i = 0; i < 3; i++) c[i] = static_cast<s64>(s.rgbc[i]) * s.ir[i + 1] << 4;
            depth_cue(c[0], c[1], c[2], shift, lm);
            push_rgb();
            break;
        }
        case 0x16:
            for (int i = 0; i < 3; i++) normal_color(i, 2, shift, lm);
            break;
        case 0x1B:
            normal_color(0, 1, shift, lm);
            break;
        case 0x1C:
            color_transform(shift, lm);
            modulate(shift, lm);
            push_rgb();
            break;
        case 0x1E:
            normal_color(0, 0, shift, lm);
            break;
        case 0x20:
            for (int i = 0; i < 3; i++) normal_color(i, 0, shift, lm);
            break;
        case 0x28:
            for (int i = 1; i < 4; i++) set_mac_ir(i, static_cast<s64>(s.ir[i]) * s.ir[i], shift, lm);
            break;
        case 0x29: {  // DCPL
            s64 c[3];
            for (int i = 0; i < 3; i++) c[i] = static_cast<s64>(s.rgbc[i]) * s.ir[i + 1] << 4;
            depth_cue(c[0], c[1], c[2], shift, lm);
            push_rgb();
            break;
        }
        case 0x2A:
            for (int n = 0; n < 3; n++) {
                depth_cue(static_cast<s64>(s.rgb[0][0]) << 16, static_cast<s64>(s.rgb[0][1]) << 16,
                          static_cast<s64>(s.rgb[0][2]) << 16, shift, lm);
                push_rgb();
            }
            break;
        case 0x2D:
        case 0x2E: {  // AVSZ3, AVSZ4
            bool four = (command & 0x3F) == 0x2E;
            s64 r = four ? static_cast<s64>(s.zsf4) * (s.sz[0] + s.sz[1] + s.sz[2] + s.sz[3])
                         : static_cast<s64>(s.zsf3) * (s.sz[1] + s.sz[2] + s.sz[3]);
            set_mac0(r);
            s64 z = r >> 12;
            if (z < 0 || z > 0xFFFF) {
                s.flag |= 1u << 18;
                z = std::clamp<s64>(z, 0, 0xFFFF);
            }
            s.otz = static_cast<u16>(z);
            break;
        }
        case 0x30:
            for (int i = 0; i < 3; i++) rtp(i, shift, lm, i == 2);
            break;
        case 0x3D:
            for (int i = 1; i < 4; i++) set_mac_ir(i, static_cast<s64>(s.ir[0]) * s.ir[i], shift, lm);
            push_rgb();
            break;
        case 0x3E:
            for (int i = 1; i < 4; i++) {
                s64 base = static_cast<s64>(s.mac[i]) << shift;
                set_mac_ir(i, static_cast<s64>(s.ir[0]) * s.ir[i] + base, shift, lm);
            }
            push_rgb();
            break;
        case 0x3F:
            for (int i = 0; i < 3; i++) normal_color(i, 1, shift, lm);
            break;
        default:
            break;
    }
    if (s.flag & 0x7F87E000) s.flag |= 0x80000000;
}

}  // namespace oracle
