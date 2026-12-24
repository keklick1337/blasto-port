#include "game/math/fixed.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>

namespace blasto {
namespace {

// The library's tables hold exactly the rounded values of these functions.
struct Tables {
    std::array<s16, 4096> sine{};
    std::array<s16, 1025> arc_tangent{};
    std::array<s16, 192> root{};
    std::array<s16, 192> inverse_root{};

    Tables() {
        const auto rounded = [](double value) { return static_cast<s16>(std::lround(value)); };
        for (std::size_t i = 0; i < sine.size(); ++i) {
            sine[i] = rounded(4096.0 * std::sin(static_cast<double>(i) * std::numbers::pi / 2048.0));
        }
        for (std::size_t i = 0; i < arc_tangent.size(); ++i) {
            // The library's table is taken 3/8 of a step further on.
            const double ratio = (static_cast<double>(i) + 0.375) / 1024.0;
            arc_tangent[i] = rounded(std::atan(ratio) * 2048.0 / std::numbers::pi);
        }
        for (std::size_t i = 0; i < root.size(); ++i) {
            const double x = std::sqrt((static_cast<double>(i) + 64.0) / 64.0);
            root[i] = static_cast<s16>(4096.0 * x);
            inverse_root[i] = static_cast<s16>(4096.0 / x);
        }
    }
};
const Tables& tables() {
    static const Tables instance;
    return instance;
}

s16 low(s32 value) { return static_cast<s16>(value); }
s16 saturate(s64 value) { return static_cast<s16>(std::clamp<s64>(value, -0x8000, 0x7FFF)); }

struct Angle {
    s32 sin;
    s32 cos;
    explicit Angle(s16 angle) : sin(rsin(angle)), cos(rcos(angle)) {}
};

// Leading bits equal to the sign (LZCR of the GTE).
int leading_bits(s32 value) { return std::countl_zero(static_cast<u32>(value < 0 ? ~value : value)); }

// The table index of the two square roots: the number shifted to 64..255, and the shift that undoes it.
struct Scaled {
    std::size_t index;
    int shift;
};
Scaled scaled_for_root(s32 value) {
    const int even = leading_bits(value) & ~1;
    const s32 top = even >= 24 ? static_cast<s32>(static_cast<u32>(value) << (even - 24)) : value >> (24 - even);
    return {static_cast<std::size_t>(std::clamp(top - 64, 0, 191)), (31 - even) >> 1};
}

s64 row(const Matrix& m, int r, const Vec3s& v) {
    return s64{m.m[r][0]} * v.x + s64{m.m[r][1]} * v.y + s64{m.m[r][2]} * v.z;
}

}  // namespace

s32 rsin(s32 angle) {
    const u32 turn = static_cast<u32>(angle);
    return angle < 0 ? -tables().sine[(0u - turn) & 0xFFF] : tables().sine[turn & 0xFFF];
}

s32 rcos(s32 angle) {
    const u32 turn = angle < 0 ? 0u - static_cast<u32>(angle) : static_cast<u32>(angle);
    return tables().sine[(turn + 1024) & 0xFFF];
}

s32 ratan2(s32 y, s32 x) {
    const bool behind = x < 0;
    const bool left = y < 0;
    if (behind) x = wrap_sub(0, x);
    if (left) y = wrap_sub(0, y);
    if (x == 0 && y == 0) return 0;
    const auto ratio = [](s32 small, s32 big) {
        const s32 q = (small & 0x7FE00000) != 0 ? small / (big >> 10) : wrap_mul(small, 1024) / big;
        return tables().arc_tangent[static_cast<std::size_t>(std::clamp(q, 0, 1024))];
    };
    s32 angle = y < x ? ratio(y, x) : 1024 - ratio(x, y);
    if (behind) angle = 2048 - angle;
    return left ? -angle : angle;
}

s32 square_root(s32 value) {
    if (leading_bits(value) == 32) return 0;
    const Scaled scaled = scaled_for_root(value);
    return static_cast<s32>(static_cast<u32>(s32{tables().root[scaled.index]} << scaled.shift) >> 12);
}

s32 csqrt(s32 value) {
    if (value == 0) return 0;
    // Hyperbolic CORDIC on the number scaled to 0.25..1 of 2^24.  // [800ACA9C]
    int shift = 8 - leading_bits(value);
    s32 scaled;
    if (shift >= 0) {
        shift >>= 1;
        scaled = value >> (shift * 2);
    } else {
        shift = (shift >> 1) + 1;
        scaled = static_cast<s32>(static_cast<u32>(value) << (-shift * 2));
    }
    s32 x = wrap_add(scaled, 0x5D50AD);
    s32 y = wrap_sub(scaled, 0x5D50AD);
    const auto step = [&](int i) {
        const s32 dx = y >> i;
        const s32 dy = x >> i;
        const bool negative = y < 0;
        x = negative ? wrap_add(x, dx) : wrap_sub(x, dx);
        y = negative ? wrap_add(y, dy) : wrap_sub(y, dy);
    };
    for (int i = 1; i < 7; ++i) {
        step(i);
        if (i == 4) step(i);
    }
    shift -= 6;
    return shift < 0 ? x >> -shift : static_cast<s32>(static_cast<u32>(x) << shift);
}

s32 vector_length(const Vec3i& v) {
    return square_root(wrap_add(wrap_add(wrap_mul(v.x, v.x), wrap_mul(v.y, v.y)), wrap_mul(v.z, v.z)));
}

Vec3i vector_normal(const Vec3i& v) {
    // The GTE takes 16 bits of each component.
    const s32 x = low(v.x), y = low(v.y), z = low(v.z);
    const s32 squared = wrap_add(wrap_add(x * x, y * y), z * z);
    if (squared == 0) return {};
    const Scaled scaled = scaled_for_root(squared);
    const s32 factor = tables().inverse_root[scaled.index];
    return {factor * x >> scaled.shift, factor * y >> scaled.shift, factor * z >> scaled.shift};
}

Matrix rot_matrix(const Vec3s& r) {
    const Angle x(r.x), y(r.y), z(r.z);
    Matrix out;
    out.m[0][2] = low(y.sin);
    out.m[1][2] = low(-(y.cos * x.sin) >> 12);
    out.m[2][2] = low((y.cos * x.cos) >> 12);
    out.m[0][0] = low((z.cos * y.cos) >> 12);
    out.m[0][1] = low(-(z.sin * y.cos) >> 12);
    const s32 zc_ys = (z.cos * -y.sin) >> 12;
    const s32 zs_ys = (z.sin * -y.sin) >> 12;
    out.m[1][0] = low(((z.sin * x.cos) >> 12) - ((zc_ys * x.sin) >> 12));
    out.m[2][0] = low(((z.sin * x.sin) >> 12) + ((zc_ys * x.cos) >> 12));
    out.m[1][1] = low(((z.cos * x.cos) >> 12) + ((zs_ys * x.sin) >> 12));
    out.m[2][1] = low(((z.cos * x.sin) >> 12) - ((zs_ys * x.cos) >> 12));
    return out;
}

Matrix rot_matrix_yxz(const Vec3s& r) {
    const Angle x(r.x), y(r.y), z(r.z);
    Matrix out;
    out.m[1][2] = low(-x.sin);
    out.m[0][2] = low((y.sin * x.cos) >> 12);
    out.m[2][2] = low((y.cos * x.cos) >> 12);
    out.m[1][0] = low((z.sin * x.cos) >> 12);
    out.m[1][1] = low((z.cos * x.cos) >> 12);
    const s32 ys_xs = (y.sin * x.sin) >> 12;
    out.m[0][0] = low(((y.cos * z.cos) >> 12) + ((ys_xs * z.sin) >> 12));
    out.m[0][1] = low(-((y.cos * z.sin) >> 12) + ((ys_xs * z.cos) >> 12));
    const s32 yc_xs = (y.cos * x.sin) >> 12;
    out.m[2][1] = low(((y.sin * z.sin) >> 12) + ((yc_xs * z.cos) >> 12));
    out.m[2][0] = low(-((y.sin * z.cos) >> 12) + ((yc_xs * z.sin) >> 12));
    return out;
}

Matrix rot_matrix_zyx(const Vec3s& r) {
    const Angle x(r.x), y(r.y), z(r.z);
    Matrix out;
    out.m[2][0] = low(-y.sin);
    out.m[2][1] = low((x.sin * y.cos) >> 12);
    out.m[2][2] = low((x.cos * y.cos) >> 12);
    out.m[0][0] = low((y.cos * z.cos) >> 12);
    out.m[1][0] = low((z.sin * y.cos) >> 12);
    const s32 xs_ys = (x.sin * y.sin) >> 12;
    out.m[0][1] = low(((xs_ys * z.cos) >> 12) - ((z.sin * x.cos) >> 12));
    out.m[1][1] = low(((xs_ys * z.sin) >> 12) + ((x.cos * z.cos) >> 12));
    const s32 ys_xc = (y.sin * x.cos) >> 12;
    out.m[0][2] = low(((ys_xc * z.cos) >> 12) + ((x.sin * z.sin) >> 12));
    out.m[1][2] = low(((ys_xc * z.sin) >> 12) - ((x.sin * z.cos) >> 12));
    return out;
}

void scale_matrix(Matrix& m, const Vec3i& scale) {
    for (auto& line : m.m) {
        line[0] = low(fixed_mul(line[0], scale.x));
        line[1] = low(fixed_mul(line[1], scale.y));
        line[2] = low(fixed_mul(line[2], scale.z));
    }
}

void scale_matrix_l(Matrix& m, const Vec3i& scale) {
    const s32 factors[3] = {scale.x, scale.y, scale.z};
    for (int r = 0; r < 3; ++r) {
        for (s16& value : m.m[r]) value = low(fixed_mul(value, factors[r]));
    }
}

Matrix mul_matrix(const Matrix& a, const Matrix& b) {
    Matrix out;
    for (int c = 0; c < 3; ++c) {
        const Vec3s column{b.m[0][c], b.m[1][c], b.m[2][c]};
        for (int r = 0; r < 3; ++r) out.m[r][c] = saturate(row(a, r, column) >> 12);
    }
    return out;
}

Matrix transpose(const Matrix& m) {
    Matrix out;
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) out.m[r][c] = m.m[c][r];
    }
    return out;
}

Vec3i apply_rotation(const Matrix& m, const Vec3s& v) {
    return {static_cast<s32>(row(m, 0, v) >> 12), static_cast<s32>(row(m, 1, v) >> 12),
            static_cast<s32>(row(m, 2, v) >> 12)};
}

Vec3i transform(const Matrix& m, const Vec3s& v) {
    const Vec3i turned = apply_rotation(m, v);
    return {wrap_add(turned.x, m.t.x), wrap_add(turned.y, m.t.y), wrap_add(turned.z, m.t.z)};
}

}  // namespace blasto
