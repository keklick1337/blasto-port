// blasto-oracle: command line of the oracle. See docs/ORACLE.md.

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>

#include "oracle.h"

using namespace oracle;

namespace {

const char* const kUsage = R"(usage:
  blasto-oracle levels
  blasto-oracle run [--level N|NAME] [options]     run a level (or another executable)
  blasto-oracle call FUNC [ARG...] [--ram FILE] [--dump ADDR LEN]   call a function on a snapshot
  blasto-oracle info FILE                          describe a snapshot

common options:
  --disc FILE           disc image (.cue or .bin); default $BLASTO_DISC, then the usual places
  --verbose             print what the library functions report
run options:
  --exe NAME            BLASTO (default), BABES, FRONTEND, SCUS_944.12
  --level N|NAME        start level, see "levels"
  --from FILE           continue from a snapshot instead of starting a program
  --frames N            ticks to run (30 per second), default 300
  --input FILE          input script: "frame buttons_hex [lx ly rx ry]" per line
  --analog              the pad reports as an analog pad (implied by an input script that moves a stick)
  --trace FILE          one JSON object per tick ("-": standard output)
  --full                ... with every known field of every actor
  --shot every:K DIR    save every K-th frame as DIR/NNNNN.png; also at:A,B,C DIR
  --display             save what is displayed instead of what was drawn last
  --dither              honour the dither bit
  --no-draw             do not rasterize
  --wav FILE            write the sound chip's output
  --snapshot N FILE     save the machine after tick N (0: after the last tick)
  --dump-ram N FILE     save the 2 MB of RAM after tick N (0: after the last tick)
  --break FUNC          print registers and backtrace whenever FUNC is entered (repeatable)
  --poke ADDR=VALUE     write a word before the first tick (repeatable)
)";

std::string find_disc() {
    if (const char* env = std::getenv("BLASTO_DISC")) return env;
    for (const char* p : {".tmp/Blasto.cue", "../blasto-decomp/disks/Blasto/Blasto.cue"}) {
        if (std::filesystem::exists(p)) return p;
    }
    throw std::runtime_error("no disc image: use --disc or set BLASTO_DISC");
}

u32 number(const std::string& s) { return static_cast<u32>(std::stoll(s, nullptr, 0)); }

void write_wav(const std::string& path, const std::vector<s16>& pcm) {
    std::ofstream f(path, std::ios::binary);
    auto put = [&](u32 v, int n) { f.write(reinterpret_cast<const char*>(&v), n); };
    u32 bytes = static_cast<u32>(pcm.size() * 2);
    f << "RIFF";
    put(36 + bytes, 4);
    f << "WAVEfmt ";
    put(16, 4);
    put(1 | 2 << 16, 4);
    put(44100, 4);
    put(44100 * 4, 4);
    put(4 | 16 << 16, 4);
    f << "data";
    put(bytes, 4);
    f.write(reinterpret_cast<const char*>(pcm.data()), bytes);
}

struct Shots {
    u32 every = 0;
    std::vector<u32> at;
    std::string dir;
    bool wants(u32 tick) const {
        return (every && tick % every == 0) || std::find(at.begin(), at.end(), tick) != at.end();
    }
};

int main_checked(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty() || args[0] == "--help" || args[0] == "-h") {
        std::fputs(kUsage, stdout);
        return args.empty() ? 2 : 0;
    }
    std::string mode = args[0];
    if (mode == "levels") {
        const auto& names = Machine::level_names();
        for (size_t i = 0; i < names.size(); i++) {
            if (!names[i].empty()) std::printf("%2zu %s\n", i, names[i].c_str());
        }
        return 0;
    }

    Config config;
    std::string exe = "BLASTO", from, input, trace, wav;
    int level = -1;
    u32 frames = 300;
    bool displayed = false, verbose = false;
    Shots shots;
    std::vector<std::pair<u32, std::string>> snapshots, dumps;
    std::vector<std::string> breaks, rest;
    std::vector<std::pair<u32, u32>> pokes, regions;
    for (size_t i = 1; i < args.size(); i++) {
        const std::string& a = args[i];
        auto next = [&]() -> const std::string& {
            if (++i >= args.size()) throw std::runtime_error(a + " needs an argument");
            return args[i];
        };
        if (a == "--disc")
            config.disc = next();
        else if (a == "--verbose")
            verbose = true;
        else if (a == "--exe")
            exe = next();
        else if (a == "--level") {
            level = Machine::level_id(next());
            if (level < 0) throw std::runtime_error("unknown level " + args[i]);
        } else if (a == "--from" || a == "--ram")
            from = next();
        else if (a == "--frames")
            frames = number(next());
        else if (a == "--input")
            input = next();
        else if (a == "--analog")
            config.analog_pad = true;
        else if (a == "--trace")
            trace = next();
        else if (a == "--full")
            config.full_trace = true;
        else if (a == "--shot") {
            std::string when = next();
            shots.dir = next();
            if (when.starts_with("every:"))
                shots.every = number(when.substr(6));
            else if (when.starts_with("at:")) {
                std::istringstream list(when.substr(3));
                for (std::string n; std::getline(list, n, ',');) shots.at.push_back(number(n));
            } else
                throw std::runtime_error("--shot every:K DIR or at:A,B DIR");
            std::filesystem::create_directories(shots.dir);
        } else if (a == "--display")
            displayed = true;
        else if (a == "--dither")
            config.dithering = true;
        else if (a == "--no-draw")
            config.draw = false;
        else if (a == "--wav") {
            wav = next();
            config.capture_audio = true;
        } else if (a == "--snapshot" || a == "--dump-ram") {
            u32 n = number(next());
            (a == "--snapshot" ? snapshots : dumps).emplace_back(n, next());
        } else if (a == "--break")
            breaks.push_back(next());
        else if (a == "--poke") {
            std::string p = next();
            size_t eq = p.find('=');
            if (eq == std::string::npos) throw std::runtime_error("--poke ADDR=VALUE");
            pokes.emplace_back(number(p.substr(0, eq)), number(p.substr(eq + 1)));
        } else if (a == "--dump") {
            u32 at = number(next());
            regions.emplace_back(at, number(next()));
        } else if (a.starts_with("--"))
            throw std::runtime_error("unknown option " + a);
        else
            rest.push_back(a);
    }
    if (config.disc.empty()) config.disc = find_disc();
    if (verbose) config.log = [](const std::string& s) { std::fprintf(stderr, "[oracle] %s\n", s.c_str()); };
    InputScript script;
    if (!input.empty()) {
        script = InputScript::load(input);
        config.analog_pad |= script.uses_sticks();
    }

    Machine m(config);
    if (mode == "call" || mode == "info") {
        if (mode == "info" && !rest.empty()) from = rest[0];
        if (from.empty())
            m.boot(exe);
        else
            m.load_file(from);
        if (mode == "info") {
            std::printf("%s, tick %u, stopped at %s\n%s\n", m.exe().c_str(), m.ticks(), m.name_of(m.cpu.pc).c_str(),
                        m.trace_line().c_str());
            return 0;
        }
        if (rest.empty()) throw std::runtime_error("call FUNC [ARG...]");
        u32 f = m.address_of(rest[0]);
        if (!f) throw std::runtime_error("unknown function " + rest[0]);
        std::vector<u32> values;
        for (size_t i = 1; i < rest.size(); i++) {
            if (rest[i].starts_with("str:")) {
                std::string s = rest[i].substr(4);
                u32 a = m.scratch_alloc(static_cast<u32>(s.size() + 1));
                m.write_block(a, s.c_str(), s.size() + 1);
                values.push_back(a);
            } else {
                values.push_back(number(rest[i]));
            }
        }
        u32 v = m.call(f, values);
        std::printf("v0 = 0x%08X (%d)  v1 = 0x%08X\n", v, static_cast<s32>(v), m.last_v1());
        for (auto [at, n] : regions) {
            for (u32 o = 0; o < n; o += 16) {
                std::printf("%08X ", at + o);
                for (u32 k = 0; k < 16 && o + k < n; k += 4) std::printf(" %08X", m.r32(at + o + k));
                std::printf("\n");
            }
        }
        return 0;
    }
    if (mode != "run") throw std::runtime_error("unknown command " + mode);

    if (!from.empty())
        m.load_file(from);
    else if (exe == "BLASTO" || exe == "BABES")
        m.start_level(level < 0 ? 0 : level, exe);
    else
        m.boot(exe);
    if (!input.empty()) m.set_input_script(script);
    for (const auto& b : breaks) {
        u32 f = m.address_of(b);
        if (!f) throw std::runtime_error("unknown function " + b);
        m.on_call(f, [f, b](Machine& mm) {
            std::printf("break %s(%08X, %08X, %08X, %08X) tick %u\n%s", b.c_str(), mm.cpu.r[A0], mm.cpu.r[A1],
                        mm.cpu.r[A2], mm.cpu.r[A3], mm.ticks(), mm.backtrace(f).c_str());
            return false;
        });
    }
    for (auto [a, v] : pokes) m.w32(a, v);

    std::ofstream trace_file;
    if (!trace.empty() && trace != "-") {
        trace_file.open(trace);
        if (!trace_file) throw std::runtime_error("cannot write " + trace);
    }
    auto start = std::chrono::steady_clock::now();
    u32 first = m.ticks(), last = first + frames;
    int status = 0;
    while (m.ticks() < last) {
        Stop s = Stop::kExit;
        try {
            s = m.run_ticks(1);
        } catch (const Trap& t) {
            std::fprintf(stderr, "%s", t.what());
            status = 3;
        }
        u32 t = m.ticks();
        if (status == 0 && s == Stop::kExit) {
            std::fprintf(stderr, "the program ended\n");
            status = 4;
        }
        if (!trace.empty()) (trace == "-" ? std::cout : trace_file) << m.trace_line() << '\n';
        if (shots.wants(t) || (status && !shots.dir.empty()))
            m.save_picture(std::format("{}/{:05}.png", shots.dir, t), displayed);
        for (const auto& [n, f] : snapshots) {
            if (n == t) m.save_file(f);
        }
        for (const auto& [n, f] : dumps) {
            if (n == t)
                std::ofstream(f, std::ios::binary).write(reinterpret_cast<const char*>(m.cpu.ram.get()), kRamSize);
        }
        if (status) break;
    }
    for (const auto& [n, f] : snapshots) {
        if (n == 0) m.save_file(f);
    }
    for (const auto& [n, f] : dumps) {
        if (n == 0) std::ofstream(f, std::ios::binary).write(reinterpret_cast<const char*>(m.cpu.ram.get()), kRamSize);
    }
    if (!wav.empty()) write_wav(wav, m.audio);
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::fprintf(stderr, "%s: %u ticks, %.1f million instructions, %.2f s (%.1fx real time)\n", m.exe().c_str(),
                 m.ticks() - first, static_cast<double>(m.cpu.icount) / 1e6, seconds,
                 (m.ticks() - first) / 30.0 / std::max(seconds, 1e-6));
    return status;
}

}  // namespace

int main(int argc, char** argv) {
    try {
        return main_checked(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "blasto-oracle: %s\n", e.what());
        return 1;
    }
}
