// The geometry coprocessor against values worked out by hand from its documentation.
#include "framework/sh_test.h"
#include "gte.h"

using namespace oracle;

namespace {

constexpr u32 kSf = 1u << 19, kLm = 1u << 10;
constexpr u32 kRtps = 0x01, kNclip = 0x06, kOp = 0x0C, kMvmva = 0x12, kSqr = 0x28, kAvsz3 = 0x2D, kAvsz4 = 0x2E;

u32 pair(int low, int high) { return static_cast<u32>(low & 0xFFFF) | static_cast<u32>(high) << 16; }

Gte with_unit_matrix() {
    Gte g;
    g.write_control(0, pair(4096, 0));
    g.write_control(1, 0);
    g.write_control(2, pair(4096, 0));
    g.write_control(3, 0);
    g.write_control(4, 4096);
    return g;
}

s32 data(const Gte& g, u32 reg) { return static_cast<s32>(g.read_data(reg)); }

}  // namespace

SH_TEST(gte_projects_a_point) {
    Gte g = with_unit_matrix();
    g.write_control(5, 100);          // TRX
    g.write_control(7, 2000);         // TRZ
    g.write_control(24, 256u << 16);  // OFX, 16.16
    g.write_control(25, 120u << 16);  // OFY
    g.write_control(26, 1000);        // H
    g.write_data(0, pair(300, -200));
    g.write_data(1, 0);
    g.execute(kSf | kRtps);
    SH_CHECK(data(g, 25) == 400 && data(g, 26) == -200 && data(g, 27) == 2000);
    SH_CHECK(g.read_data(19) == 2000);                 // SZ3
    SH_CHECK(g.read_data(14) == pair(256 + 200, 20));  // half size: H / z = 1 / 2
    SH_CHECK(g.read_control(31) == 0);
}

SH_TEST(gte_flags_a_division_overflow) {
    Gte g = with_unit_matrix();
    g.write_control(26, 1000);
    g.write_control(7, 400);  // z * 2 <= H
    g.write_data(0, pair(10, 10));
    g.execute(kSf | kRtps);
    SH_CHECK(g.read_control(31) & 1u << 17);
    SH_CHECK(g.read_control(31) & 1u << 31);
    SH_CHECK(g.read_data(14) == pair(19, 19));  // 10 * 0x1FFFF / 0x10000, cut
}

SH_TEST(gte_tells_the_winding) {
    Gte g;
    g.write_data(12, pair(0, 0));
    g.write_data(13, pair(10, 0));
    g.write_data(14, pair(0, 20));
    g.execute(kNclip);
    SH_CHECK(data(g, 24) == 200);
    g.write_data(13, pair(0, 20));
    g.write_data(14, pair(10, 0));
    g.execute(kNclip);
    SH_CHECK(data(g, 24) == -200);
}

SH_TEST(gte_averages_depths) {
    Gte g;
    g.write_control(29, 4096 / 3);
    g.write_control(30, 4096 / 4);
    for (u32 i = 0; i < 4; i++) g.write_data(16 + i, 1000 * (i + 1));
    g.execute(kAvsz3);
    SH_CHECK(data(g, 24) == 1365 * 9000 && g.read_data(7) == 1365 * 9000 / 4096);
    g.execute(kAvsz4);
    SH_CHECK(g.read_data(7) == 2500);
}

SH_TEST(gte_saturates) {
    Gte g;
    g.write_data(9, 300);
    g.write_data(10, static_cast<u32>(-300));
    g.write_data(11, 5);
    g.execute(kSqr);
    SH_CHECK(data(g, 25) == 90000 && data(g, 9) == 32767 && data(g, 10) == 32767 && data(g, 11) == 25);
    SH_CHECK((g.read_control(31) & (3u << 23)) == 3u << 23);
    SH_CHECK(!(g.read_control(31) & 1u << 22));

    g = with_unit_matrix();
    g.write_data(0, pair(-5, 6));
    g.write_data(1, 7);
    g.execute(kSf | kMvmva | 3u << 13);  // rotation matrix, V0, no translation
    SH_CHECK(data(g, 9) == -5 && data(g, 10) == 6 && data(g, 11) == 7);
    g.execute(kSf | kLm | kMvmva | 3u << 13);
    SH_CHECK(data(g, 9) == 0 && data(g, 25) == -5);
}

SH_TEST(gte_multiplies_vectors) {
    Gte g;
    g.write_control(0, 1);  // D1, D2, D3 are the diagonal of the rotation matrix
    g.write_control(2, 2);
    g.write_control(4, 3);
    g.write_data(9, 4);
    g.write_data(10, 5);
    g.write_data(11, 6);
    g.execute(kOp);
    SH_CHECK(data(g, 25) == 2 * 6 - 3 * 5 && data(g, 26) == 3 * 4 - 1 * 6 && data(g, 27) == 1 * 5 - 2 * 4);
}

SH_TEST(gte_counts_leading_bits) {
    Gte g;
    for (auto [value, count] :
         {std::pair<u32, u32>{0, 32}, {1, 31}, {0xFFFFFFFF, 32}, {0x80000000, 1}, {0x00FF0000, 8}}) {
        g.write_data(30, value);
        SH_CHECK(g.read_data(31) == count);
    }
}
