// The original executables run by the oracle.
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <numeric>

#include "framework/sh_test.h"
#include "oracle.h"

using namespace oracle;

namespace {

Config config() {
    Config c;
    c.draw = false;
    if (const char* env = std::getenv("BLASTO_DISC")) {
        c.disc = env;
        return c;
    }
    const std::filesystem::path root = BL_PROJECT_DIR;
    for (const auto& p : {root / ".tmp/Blasto.cue", root / "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (std::filesystem::exists(p)) c.disc = p.string();
    }
    if (c.disc.empty()) SH_SKIP("no disc image (BLASTO_DISC)");
    return c;
}

// SPORT1 at the first tick, shared by the cases that only call functions.
Machine& started() {
    static std::unique_ptr<Machine> m;
    if (!m) {
        m = std::make_unique<Machine>(config());
        m->start_level(0);
        m->run_ticks(1);
    }
    return *m;
}

s32 call(const char* name, std::initializer_list<u32> args) {
    Machine& m = started();
    return static_cast<s32>(m.call(m.address_of(name), args));
}

}  // namespace

SH_TEST(library_functions_give_known_values) {
    SH_CHECK(call("rsin", {0}) == 0 && call("rsin", {1024}) == 4096 && call("rsin", {512}) == 2896);
    SH_CHECK(call("rcos", {0}) == 4096 && call("rcos", {2048}) == -4096);
    SH_CHECK(call("ratan2", {4096, 4096}) == 512 && call("ratan2", {static_cast<u32>(-1), 0}) == -1024);
    SH_CHECK(call("csqrt", {4096}) == 4096 && call("csqrt", {4 * 4096}) == 2 * 4096);  // 20.12
    for (u32 a = 0; a < 4096; a += 7) {
        SH_CHECK(std::abs(call("rsin", {a}) - 4096 * std::sin(a * 3.14159265358979 / 2048)) < 2);
    }
}

SH_TEST(rand_is_the_original_generator) {
    call("srand", {1});
    u32 seed = 1;
    for (int i = 0; i < 100; i++) {
        seed = seed * 0x41C64E6D + 0x3039;
        SH_CHECK(call("rand", {}) == static_cast<s32>(seed >> 16 & 0x7FFF));
    }
}

SH_TEST(calls_restore_registers_and_reach_handlers) {
    Machine& m = started();
    const u32 sp = m.cpu.r[29], pc = m.cpu.pc;
    u32 seen = 0;
    const int id = m.on_call(m.address_of("rcos"), [&](Machine& mm) {
        seen = mm.arg(0);
        mm.set_result(77);
        return true;
    });
    SH_CHECK(call("rcos", {5}) == 77 && seen == 5);
    m.remove_hook(id);
    SH_CHECK(call("rcos", {0}) == 4096);
    SH_CHECK(m.cpu.r[29] == sp && m.cpu.pc == pc);
}

SH_TEST(faults_are_reported_with_a_backtrace) {
    Machine& m = started();
    std::string what;
    try {
        m.call(m.address_of("func_8009BEA4"), {m.address_of("rsin")});
    } catch (const Trap& t) {
        what = t.what();
    }
    SH_CHECK(what.find("fatal error") != std::string::npos);
}

SH_TEST(input_scripts_hold_until_the_next_line) {
    const InputScript s = InputScript::parse("# comment\n3 1000\n5 0040 1 2 3 4 # jump\n7 0\n");
    SH_CHECK(s.at(2).buttons == 0 && s.at(3).buttons == 0x1000 && s.at(4).buttons == 0x1000 && s.at(4).lx == 128);
    SH_CHECK(s.at(5).buttons == 0x40 && s.at(6).lx == 1 && s.at(6).ry == 4 && s.at(9).buttons == 0);
}

// The same input gives the same machine, whether it runs at once, tick by tick or from a snapshot, drawn or not.
SH_TEST(runs_are_deterministic) {
    // SPORT2 is controllable from tick 180: run, jump, look at the map, leave it.
    const char* input = "190 1000\n220 1040\n224 1000\n240 0100\n242 0\n270 0040\n273 0\n";
    auto start = [&](bool draw) {
        Config c = config();
        c.draw = draw;
        auto m = std::make_unique<Machine>(c);
        m->start_level(1);
        m->set_input_script(InputScript::parse(input));
        return m;
    };
    auto a = start(false), b = start(false), c = start(true);
    a->run_ticks(300);
    for (int i = 0; i < 150; i++) b->run_ticks(1);
    const auto snapshot = b->save();
    Machine d(config());
    d.restore(snapshot);
    d.set_input_script(InputScript::parse(input));
    for (int i = 0; i < 150; i++) b->run_ticks(1);
    d.run_ticks(150);
    c->run_ticks(300);
    const auto expected = a->save();
    SH_CHECK(b->save() == expected);
    SH_CHECK(d.save() == expected);
    SH_CHECK(c->trace_line() == b->trace_line());
    SH_CHECK(std::accumulate(c->gpu.vram.begin(), c->gpu.vram.end(), 0ull) != 0);
}

SH_TEST(player_obeys_the_pad) {
    Machine m(config());
    m.start_level(1);
    m.run_ticks(200);
    auto pos = [&](u32 o) { return m.rs32(m.player() + 0x1F4 + o); };
    const s32 x = pos(0), y = pos(4), z = pos(8);
    m.set_input({0x1000});
    m.run_ticks(20);
    SH_CHECK(std::hypot(pos(0) - x, pos(8) - z) > 500);
    m.set_input({});
    m.run_ticks(20);
    m.set_input({0x0040});
    m.run_ticks(8);
    SH_CHECK(pos(4) < y - 100);  // y points down
}

SH_TEST(every_level_starts) {
    const auto& names = Machine::level_names();
    int started = 0;
    for (size_t i = 0; i < names.size(); i++) {
        if (names[i].empty() || names[i].starts_with("TEST")) continue;  // the disc lacks the files of TEST1 and TEST2
        Machine m(config());
        m.start_level(static_cast<int>(i), names[i] == "BABES" ? "BABES" : "BLASTO");
        SH_CHECK(m.run_ticks(60) == Stop::kTick);
        SH_CHECK(m.rs32(m.game() + 0x184) == static_cast<s32>(i));
        started++;
    }
    SH_CHECK(started == 32);
}

SH_TEST(front_end_hands_over_to_the_game) {
    Machine m(config());
    m.boot("SCUS_944.12");
    m.run_ticks(600);  // the cards before the title
    SH_CHECK(m.exe() == "FRONTEND");
    m.set_input({0x0040});
    m.run_ticks(3);
    m.set_input({});
    m.run_ticks(100);
    SH_CHECK(m.exe() == "BLASTO" && m.game() && m.rs32(m.game() + 0x184) == 0);
}
