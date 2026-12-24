// game/math against the library functions inside the player's BLASTO.EXE.
#include "framework/sh_test.h"
#include "game/math/fixed.h"
#include "oracle.h"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <random>

namespace {

oracle::Machine& machine() {
    static std::unique_ptr<oracle::Machine> m;
    if (!m) {
        oracle::Config config;
        config.draw = false;
        const std::filesystem::path root = BL_PROJECT_DIR;
        for (const auto& path : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
            if (std::filesystem::exists(path)) config.disc = path.string();
        }
        if (const char* env = std::getenv("BLASTO_DISC")) config.disc = env;
        if (config.disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
        m = std::make_unique<oracle::Machine>(config);
        m->start_level(0);
        m->run_ticks(1);
    }
    return *m;
}

using blasto::Matrix;
using blasto::s16;
using blasto::s32;
using blasto::u32;
using blasto::Vec3i;
using blasto::Vec3s;

std::mt19937 generator(1234);
s32 random(s32 low, s32 high) { return std::uniform_int_distribution<s32>(low, high)(generator); }
s16 random_short() { return static_cast<s16>(random(-0x8000, 0x7FFF)); }

s32 call(const char* name, std::initializer_list<u32> args) {
    return static_cast<s32>(machine().call(machine().address_of(name), args));
}
void store(u32 address, const Vec3s& v) {
    machine().w16(address, static_cast<oracle::u16>(v.x));
    machine().w16(address + 2, static_cast<oracle::u16>(v.y));
    machine().w16(address + 4, static_cast<oracle::u16>(v.z));
}
void store(u32 address, const Vec3i& v) {
    machine().w32(address, static_cast<u32>(v.x));
    machine().w32(address + 4, static_cast<u32>(v.y));
    machine().w32(address + 8, static_cast<u32>(v.z));
}
void store(u32 address, const Matrix& m) {
    for (u32 i = 0; i < 9; ++i) machine().w16(address + i * 2, static_cast<oracle::u16>(m.m[i / 3][i % 3]));
    store(address + 20, m.t);
}
Vec3i load_vector(u32 address) {
    return {machine().rs32(address), machine().rs32(address + 4), machine().rs32(address + 8)};
}
bool same_rotation(u32 address, const Matrix& m) {
    for (u32 i = 0; i < 9; ++i) {
        if (machine().rs16(address + i * 2) != m.m[i / 3][i % 3]) return false;
    }
    return true;
}
Matrix random_matrix() {
    Matrix m = blasto::rot_matrix_yxz({random_short(), random_short(), random_short()});
    m.t = {random(-40000, 40000), random(-40000, 40000), random(-40000, 40000)};
    return m;
}

constexpr int kRuns = 3000;

}  // namespace

SH_TEST(sines_equal_the_original) {
    for (s32 angle = -5000; angle < 9000; angle += 3) {
        SH_CHECK(call("rsin", {static_cast<u32>(angle)}) == blasto::rsin(angle));
        SH_CHECK(call("rcos", {static_cast<u32>(angle)}) == blasto::rcos(angle));
    }
}

SH_TEST(ratan2_equals_the_original) {
    for (int i = 0; i < kRuns * 3; ++i) {
        const s32 range = i % 3 == 0 ? 0x7FFFFFFF : i % 3 == 1 ? 3000 : 40;
        const s32 y = random(-range, range), x = random(-range, range);
        SH_CHECK(call("ratan2", {static_cast<u32>(y), static_cast<u32>(x)}) == blasto::ratan2(y, x));
    }
    SH_CHECK(blasto::ratan2(0, 0) == 0);
}

SH_TEST(roots_equal_the_original) {
    for (int i = 0; i < kRuns * 2; ++i) {
        const s32 value = i < 1000 ? i : random(0, 0x7FFFFFFF) >> random(0, 25);
        SH_CHECK(call("SquareRoot0", {static_cast<u32>(value)}) == blasto::square_root(value));
        SH_CHECK(call("csqrt", {static_cast<u32>(value)}) == blasto::csqrt(value));
    }
}

SH_TEST(vector_normal_equals_the_original) {
    const u32 in = machine().scratch_alloc(16), out = machine().scratch_alloc(16);
    for (int i = 0; i < kRuns; ++i) {
        // 0x4000: the sum of the squares stays below 2^31, as in all calls of the game.
        const s32 range = i % 2 == 0 ? 0x4000 : 300;
        const Vec3i v{random(-range, range), random(-range, range), random(-range, range)};
        store(in, v);
        call("VectorNormal", {in, out});
        SH_CHECK(load_vector(out) == blasto::vector_normal(v));
        SH_CHECK(call("func_80086F00", {in}) == blasto::vector_length(v));
    }
}

SH_TEST(rotations_equal_the_original) {
    const u32 in = machine().scratch_alloc(8), out = machine().scratch_alloc(32);
    for (int i = 0; i < kRuns; ++i) {
        const Vec3s r{random_short(), random_short(), random_short()};
        store(in, r);
        call("RotMatrix", {in, out});
        SH_CHECK(same_rotation(out, blasto::rot_matrix(r)));
        call("RotMatrixYXZ", {in, out});
        SH_CHECK(same_rotation(out, blasto::rot_matrix_yxz(r)));
        call("RotMatrixZYX", {in, out});
        SH_CHECK(same_rotation(out, blasto::rot_matrix_zyx(r)));
    }
}

SH_TEST(matrix_operations_equal_the_original) {
    const u32 a = machine().scratch_alloc(32), b = machine().scratch_alloc(32), c = machine().scratch_alloc(32);
    const u32 flag = machine().scratch_alloc(4);
    for (int i = 0; i < kRuns; ++i) {
        const Matrix ma = random_matrix(), mb = random_matrix();
        store(a, ma);
        store(b, mb);
        call("MulMatrix0", {a, b, c});
        SH_CHECK(same_rotation(c, blasto::mul_matrix(ma, mb)));

        const Vec3s v{random_short(), random_short(), random_short()};
        store(b, v);
        call("ApplyMatrix", {a, b, c});
        SH_CHECK(load_vector(c) == blasto::apply_rotation(ma, v));
        call("SetRotMatrix", {a});
        call("SetTransMatrix", {a});
        call("RotTrans", {b, c, flag});
        SH_CHECK(load_vector(c) == blasto::transform(ma, v));

        const Vec3i scale{random(0, 0x4000), random(0, 0x4000), random(-0x4000, 0x4000)};
        store(b, scale);
        Matrix scaled = ma;
        blasto::scale_matrix(scaled, scale);
        store(a, ma);
        call("ScaleMatrix", {a, b});
        SH_CHECK(same_rotation(a, scaled));
        scaled = ma;
        blasto::scale_matrix_l(scaled, scale);
        store(a, ma);
        call("ScaleMatrixL", {a, b});
        SH_CHECK(same_rotation(a, scaled));
    }
}
