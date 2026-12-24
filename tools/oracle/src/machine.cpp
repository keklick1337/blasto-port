#include <algorithm>
#include <cstring>
#include <format>
#include <fstream>
#include <set>
#include <sstream>

#include "hle.h"
#include "oracle.h"

namespace oracle {
namespace {

struct Sym {
    u32 address;
    const char* name;
};
struct SymTable {
    const char* exe;
    std::vector<Sym> symbols;
};

const std::vector<SymTable>& symbol_tables() {
    static const std::vector<SymTable> tables = {
#define EXE(n) {#n, {
#define SYM(a, n) {a, #n},
#define END() \
    }         \
    }         \
    ,
#include "symtab.inc"
#undef EXE
#undef SYM
#undef END
    };
    return tables;
}

// Addresses of BLASTO.EXE. BABES.EXE lacks some debug code of main(): what follows main moves down.
constexpr u32 kGamePointer = 0x800CDC9C;
constexpr u32 kSetup = 0x80038ADC;  // func_80038ADC, start-up before the level loop
constexpr u32 kNestedAfter = 6;     // vertical blanks; a pass of the main loop takes two
constexpr u32 kFatal = 0x8009BEA4, kFrontendFatal = 0x8003DC40;
constexpr u32 kOpenMovie = 0x80044088, kPlayMovie = 0x80044370;  // FRONTEND.EXE
constexpr u32 kLoopStart = 0x8003A5F0;  // func_8003A5F0, called first in every pass of the main loop
constexpr u32 kFrontendLoop = 0x8003C4C8;
constexpr u32 kMainEnd = 0x80039E48;

constexpr const char* kExeNames[] = {"BLASTO", "BABES", "FRONTEND", "SCUS_944.12", "BOOTUP", "INIT2"};
constexpr const char* kSymNames[] = {"blasto", "babes", "frontend", "scus", "bootup", "init2"};

u32 word(const std::vector<u8>& b, size_t at) {
    u32 v = 0;
    if (at + 4 <= b.size()) std::memcpy(&v, &b[at], 4);
    return v;
}

}  // namespace

// ---- Input ----------------------------------------------------------------------------------------------------------

InputScript InputScript::parse(const std::string& text) {
    InputScript s;
    std::istringstream in(text);
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        number++;
        if (size_t c = line.find('#'); c != std::string::npos) line.resize(c);
        std::istringstream f(line);
        u32 frame = 0, buttons = 0;
        if (!(f >> frame)) continue;
        if (!(f >> std::hex >> buttons))
            throw std::runtime_error(std::format("input line {}: buttons missing", number));
        PadInput p;
        p.buttons = static_cast<u16>(buttons);
        int v = 0;
        for (u8* a : {&p.lx, &p.ly, &p.rx, &p.ry}) {
            if (f >> std::dec >> v) *a = static_cast<u8>(v);
        }
        s.lines_[frame] = p;
    }
    return s;
}

InputScript InputScript::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open " + path);
    std::ostringstream text;
    text << in.rdbuf();
    return parse(text.str());
}

PadInput InputScript::at(u32 tick) const {
    auto it = lines_.upper_bound(tick);
    return it == lines_.begin() ? PadInput{} : std::prev(it)->second;
}

bool InputScript::uses_sticks() const {
    return std::any_of(lines_.begin(), lines_.end(), [](const auto& l) {
        return l.second.lx != 128 || l.second.ly != 128 || l.second.rx != 128 || l.second.ry != 128;
    });
}

void Machine::set_input_script(InputScript script) { script_ = std::make_unique<InputScript>(std::move(script)); }

PadInput Machine::current_input() const {
    return script_ ? script_->at(kernel_.ticks ? kernel_.ticks - 1 : 0) : live_input_;
}

// ---- Construction and programs --------------------------------------------------------------------------------------

Machine::Machine(Config c) : cpu(*this), disc(c.disc), config(std::move(c)) {
    gpu.enabled = config.draw;
    gpu.dithering = config.dithering;
    gpu.on_warning = [this](const std::string& s) { log("gpu: " + s); };
    if (config.capture_audio) spu.capture = &audio;
    for (size_t i = 0; i < std::size(kExeNames); i++) {
        Executable e;
        e.name = kExeNames[i];
        std::string file = e.name.find('.') == std::string::npos ? e.name + ".EXE" : e.name;
        if (!disc.find(file)) throw std::runtime_error("not on the disc: " + file);
        e.bytes = disc.read_file(file);
        e.pc = word(e.bytes, 0x10);
        e.gp = word(e.bytes, 0x14);
        e.text = word(e.bytes, 0x18);
        e.size = word(e.bytes, 0x1C);
        e.stack = word(e.bytes, 0x30);
        std::set<u32> starts;
        for (const SymTable& t : symbol_tables()) {
            if (t.exe != std::string(kSymNames[i])) continue;
            for (const Sym& s : t.symbols) {
                e.symbols[s.address] = s.name;
                e.by_name[s.name] = s.address;
                starts.insert(s.address);
            }
        }
        // Functions begin at call targets and after the return of the previous one.
        for (u32 at = 0; at < e.size; at += 4) {
            u32 w = word(e.bytes, 0x800 + at);
            if (w >> 26 == 3) {
                u32 t = 0x80000000 | (w & 0x3FFFFFF) << 2;
                if (t >= e.text && t < e.text + e.size) starts.insert(t);
            } else if (w == 0x03E00008) {
                u32 next = at + 8;
                while (next < e.size && word(e.bytes, 0x800 + next) == 0) next += 4;
                if (word(e.bytes, 0x800 + next) >> 16 == 0x27BD) starts.insert(e.text + next);
            }
        }
        e.functions.assign(starts.begin(), starts.end());
        exes_.push_back(std::move(e));
    }
}

Machine::~Machine() = default;

const std::vector<std::string>& Machine::level_names() {
    // The table at D_800BFB50; the unnamed numbers do not exist.
    static const std::vector<std::string> names = {
        "SPORT1",   "SPORT2",   "SPORT3",   "BABES",   "",         "",         "",       "DESERT1",  "DESRTANT",
        "DESRTSWM", "",         "",         "CITY1",   "",         "CITY3",    "SPIRE1", "",         "FORT1",
        "",         "",         "",         "FORT5",   "",         "FORT7",    "FORT8",  "DES2ANT1", "DES2ANT2",
        "DES2SWM1", "DES2SWM2", "DES2SWM3", "TEST1",   "TEST2",    "SWP2DES1", "",       "FRT7TO1",  "",
        "",         "SPR2FRT",  "JET2CIT",  "CIT2JET", "CIT2SEWR", "SEW2SPIR", "",       "",         "FRT2RCV",
        "FRT2LCV",  "FRT2THN",  "SP3TOSWP", "DES2CIT", "SWPTOEND"};
    return names;
}

int Machine::level_id(const std::string& s) {
    const auto& names = level_names();
    for (size_t i = 0; i < names.size(); i++) {
        if (!names[i].empty() && names[i] == s) return static_cast<int>(i);
    }
    if (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos) return std::stoi(s);
    return -1;
}

void Machine::boot(const std::string& exe) {
    size_t index = 0;
    while (index < exes_.size() && exes_[index].name != exe) index++;
    if (index == exes_.size()) throw std::runtime_error("unknown executable " + exe);
    std::memset(cpu.ram.get(), 0, kRamSize);
    std::memset(cpu.scratch.get(), 0, kScratchSize);
    std::fill(gpu.vram.begin(), gpu.vram.end(), u16{0});
    gpu.s = {};
    spu = Spu();
    if (config.capture_audio) spu.capture = &audio;
    cpu.gte.s = {};
    std::fill(std::begin(cpu.r), std::end(cpu.r), 0u);
    std::fill(std::begin(cpu.cop0), std::end(cpu.cop0), 0u);
    cpu.icount = 0;
    std::memset(static_cast<void*>(&kernel_), 0, sizeof(kernel_));  // padding too: snapshots are compared as bytes
    kernel_.irq_enabled = 1;
    start_level_ = -1;
    script_.reset();
    const Executable& e = exes_[index];
    std::memcpy(&cpu.ram[e.text & (kRamSize - 1)], &e.bytes[0x800], std::min<size_t>(e.size, e.bytes.size() - 0x800));
    // The thread block the exception handler looks at (func_8003B7E8): 0x108 -> pointer to the current thread.
    w32(0x80000108, 0x80000200);
    w32(0x80000200, 0x80000300);
    install(index);
    cpu.pc = e.pc;
    cpu.r[GP] = e.gp;
    cpu.r[SP] = cpu.r[FP] = e.stack;
    // The boot parameters as SCUS_944.12 and FRONTEND.EXE leave them for a new game.
    static const u32 kParams[] = {0x18, 110, 0x1C, 110, 0x20, 127, 0x24, 10, 0x28, 1};
    for (size_t i = 0; i < std::size(kParams); i += 2) w32(0x80010000 + kParams[i], kParams[i + 1]);
    for (u32 i = 0; i < 12; i++) w8(0x80010030 + i, i);
    if (exe != "SCUS_944.12") w32(0x800100A8, 1);  // the front end has run before: no intro
}

void Machine::start_level(int level, const std::string& exe) {
    boot(exe);
    start_level_ = level;
}

void Machine::install(size_t index) {
    kernel_.exe_index = static_cast<u32>(index);
    exe_ = exes_[index].name;
    cpu.flush_code();
    for (const auto& [a, h] : library_) cpu.set_hook(a, false);
    library_.clear();
    Hle::install(exes_[index].by_name, library_);
    if (exe_ == "BLASTO" || exe_ == "BABES") {
        tick_address_ = relocate(kLoopStart);
        library_[kSetup & (kRamSize - 1)] = [](Machine& m) {
            if (m.start_level_ >= 0) m.w32(m.game() + 0x260, static_cast<u32>(m.start_level_));
            return false;
        };
    } else if (exe_ == "FRONTEND") {
        tick_address_ = kFrontendLoop;
        // The video decoder is not emulated: a movie is not opened and "has been played" at once.
        library_[kOpenMovie & (kRamSize - 1)] = [](Machine& m) {
            if (u32 name = m.arg(1)) m.log("movie skipped: " + m.string_at(name));
            return true;
        };
        library_[kPlayMovie & (kRamSize - 1)] = [](Machine& m) {
            m.set_result(1);
            return true;
        };
    } else {
        tick_address_ = 0;
    }
    if (exe_ != "SCUS_944.12") {
        // The game's fatal error routine formats a message nobody sees and then crashes on purpose.
        u32 fatal = exe_ == "FRONTEND" ? kFrontendFatal : relocate(kFatal);
        library_[fatal & (kRamSize - 1)] = [](Machine& m) -> bool {
            throw Trap(m.describe_fault("fatal error \"" + m.string_at(m.arg(0)) + "\", reported from", m.cpu.r[RA]));
        };
    }
    if (tick_address_) {
        library_[tick_address_ & (kRamSize - 1)] = [](Machine& m) {
            m.tick_begin();
            return false;
        };
    }
    for (const auto& [a, h] : library_) cpu.set_hook(a, true);
    for (const auto& [a, h] : hooks_) cpu.set_hook(a, true);
}

u32 Machine::relocate(u32 a) const {
    if (exe_ != "BABES" || a < kMainEnd) return a;
    // The small variables are packed differently; the borders come from comparing the code of both programs.
    if (a < 0x800CCBF4) return a - 0xE8;
    if (a < 0x800CCC70 || a >= 0x800CDA76) return a - 0xF0;
    return a - 0xF4;
}

// ---- Running --------------------------------------------------------------------------------------------------------

// A pass of the main loop begins: `ticks` passes are complete.
void Machine::tick_begin() {
    if (kernel_.ticks >= target_tick_) {
        cpu.stop = true;
        stop_reason_ = Stop::kTick;
        return;
    }
    kernel_.ticks++;
    tick_icount_ = cpu.icount;
    kernel_.tick_vblank = kernel_.vblanks;
    kernel_.nested = 0;
    fill_pads();
}

// The map screen, the save screen and a few waits have loops of their own inside a pass of the main loop. There every
// second vertical blank counts as a tick, or the input script would stand still.
void Machine::nested_tick() {
    if (!kernel_.ticks || kernel_.vblanks - kernel_.tick_vblank < (kernel_.nested ? 2 : kNestedAfter)) return;
    if (kernel_.ticks >= target_tick_) {
        cpu.stop = true;
        stop_reason_ = Stop::kTick;
        return;
    }
    kernel_.ticks++;
    tick_icount_ = cpu.icount;
    kernel_.tick_vblank = kernel_.vblanks;
    kernel_.nested = 1;
    fill_pads();
}

Stop Machine::run_ticks(u32 count) {
    target_tick_ = kernel_.ticks + count;
    if (count == 0) return Stop::kTick;
    cpu.stop = false;
    stop_reason_ = Stop::kExit;
    tick_icount_ = cpu.icount;
    schedule();
    cpu.run();
    if (cpu.stop) skip_hook_ = cpu.pc;
    cpu.stop = false;
    return stop_reason_;
}

bool Machine::hook(u32 pc) {
    u32 phys = pc & (kRamSize - 1);
    // After a stop the same instruction is reached again: its user hooks have run already.
    bool resumed = skip_hook_ == pc;
    skip_hook_ = ~0u;
    if (!resumed) {
        if (auto it = hooks_.find(phys); it != hooks_.end()) {
            auto handlers = it->second;  // a handler may add or remove hooks
            for (auto& h : handlers) {
                if (h.handler(*this)) return true;
                if (cpu.stop) return false;
            }
        }
    }
    if (auto it = library_.find(phys); it != library_.end()) return it->second(*this);
    return false;
}

int Machine::on_call(u32 address, CallHandler handler) {
    u32 phys = address & (kRamSize - 1);
    hooks_[phys].push_back({next_hook_, std::move(handler)});
    cpu.set_hook(phys, true);
    return next_hook_++;
}

void Machine::remove_hook(int id) {
    for (auto it = hooks_.begin(); it != hooks_.end(); ++it) {
        auto& v = it->second;
        std::erase_if(v, [&](const UserHook& h) { return h.id == id; });
        if (v.empty()) {
            u32 a = it->first;
            hooks_.erase(it);
            if (!library_.contains(a)) cpu.set_hook(a, false);
            return;
        }
    }
}

u32 Machine::arg(int i) { return i < 4 ? cpu.r[A0 + i] : r32(cpu.r[SP] + static_cast<u32>(i) * 4); }

u32 Machine::call(u32 address, std::span<const u32> args) {
    u32 regs[32];
    std::copy(std::begin(cpu.r), std::end(cpu.r), regs);
    u32 hi = cpu.hi, lo = cpu.lo, pc = cpu.pc;
    u32 skip = skip_hook_;
    skip_hook_ = ~0u;
    cpu.r[SP] = (cpu.r[SP] - 0x100) & ~7u;
    for (size_t i = 0; i < args.size(); i++) {
        if (i < 4) {
            cpu.r[A0 + i] = args[i];
        } else {
            w32(cpu.r[SP] + static_cast<u32>(i) * 4, args[i]);
        }
    }
    cpu.r[RA] = Cpu::kReturn;
    cpu.pc = address;
    if (!cpu.r[GP]) cpu.r[GP] = 0x800CCA98;
    cpu.stop = false;
    auto put_back = [&] {
        std::copy(std::begin(regs), std::end(regs), cpu.r);
        cpu.hi = hi;
        cpu.lo = lo;
        cpu.pc = pc;
        cpu.stop = false;
        skip_hook_ = skip;
    };
    schedule();
    try {
        cpu.run();
    } catch (...) {
        kernel_.in_irq = 0;
        put_back();
        throw;
    }
    bool stopped = cpu.stop;
    u32 result = cpu.r[V0];
    last_v1_ = cpu.r[V1];
    put_back();
    if (stopped) throw Trap("the call was stopped by a hook or by the main loop");
    return result;
}

void Machine::irq(u32 function, std::initializer_list<u32> args) {
    if (!function) return;
    u32 regs[32];
    std::copy(std::begin(cpu.r), std::end(cpu.r), regs);
    u32 hi = cpu.hi, lo = cpu.lo, pc = cpu.pc;
    u32 skip = skip_hook_;
    skip_hook_ = ~0u;
    kernel_.in_irq++;
    if (kernel_.in_irq == 1) cpu.r[SP] = kIrqStack;
    cpu.r[SP] = (cpu.r[SP] - 0x20) & ~7u;
    int i = 0;
    for (u32 a : args) cpu.r[A0 + i++] = a;
    cpu.r[RA] = Cpu::kReturn;
    cpu.pc = function;
    cpu.run();
    if (cpu.stop) throw Trap("stop requested inside a callback");
    kernel_.in_irq--;
    std::copy(std::begin(regs), std::end(regs), cpu.r);
    cpu.hi = hi;
    cpu.lo = lo;
    cpu.pc = pc;
    skip_hook_ = skip;
}

void Machine::schedule() {
    u64 next = kernel_.idle_since + config.max_idle;
    if (kernel_.cd.sync_pending) next = std::min(next, kernel_.cd.sync_due);
    if (kernel_.cd.read_pending) next = std::min(next, kernel_.cd.read_due);
    if (kernel_.dma4_pending) next = std::min(next, kernel_.dma4_due);
    cpu.next_event = next;
}

void Machine::event() {
    if (cpu.icount - tick_icount_ > config.max_tick)
        throw Trap(describe_fault("no tick for a long time, the program waits", cpu.pc));
    if (kernel_.in_irq || !kernel_.irq_enabled) {
        cpu.next_event = cpu.icount + 100;
        return;
    }
    process_due(false);
    if (cpu.icount >= kernel_.idle_since + config.max_idle) vblank();
    schedule();
}

void Machine::process_due(bool force) {
    auto& cd = kernel_.cd;
    if (kernel_.dma4_pending && (force || cpu.icount >= kernel_.dma4_due)) {
        kernel_.dma4_pending = 0;
        irq(kernel_.dma_cb[4], {});
    }
    if (cd.sync_pending && (force || cpu.icount >= cd.sync_due)) {
        cd.sync_pending = 0;
        w8(kResultArea, 2);
        irq(cd.sync_cb, {cd.sync_result, kResultArea});
    }
    if (cd.read_pending && (force || cpu.icount >= cd.read_due)) {
        cd.read_pending = 0;
        u8 raw[Disc::kRawSector];
        bool ok = true;
        for (u32 i = 0; i < cd.read_sectors && ok; i++) {
            ok = disc.read_raw(cd.read_lba + i, raw);
            if (ok) write_block(cd.read_dst + i * 2048, raw + 24, 2048);
        }
        cd.reading = 0;
        if (!ok) log(std::format("cd: read past the end of the disc at {}", cd.read_lba));
        w8(kResultArea, 2);
        irq(cd.read_cb, {ok ? 2u : 5u, kResultArea});
    }
}

void Machine::vblank() {
    kernel_.vblanks++;
    kernel_.idle_since = cpu.icount;
    // Root counter 2 drives the sequencer of libsnd (240 Hz here). The sound chip advances with it.
    const auto& c = kernel_.counter[2];
    u32 rate = c.running && c.target ? std::max(1u, (33868800u / (c.mode & 1 ? 1 : 8) / c.target + 30) / 60) : 0;
    u32 parts = std::max(rate, 1u), done = 0;
    for (u32 i = 0; i < parts; i++) {
        u32 upto = 735 * (i + 1) / parts;
        spu.advance(upto - done);
        done = upto;
        if (rate) irq(kernel_.irq_cb[6], {});
    }
    cd_stream();
    fill_pads();
    for (u32 cb : kernel_.vsync_cb) irq(cb, {});
}

// ---- Hardware registers ---------------------------------------------------------------------------------------------

u32 Machine::io_read(u32 phys, int size) {
    if (phys >= 0x1F801C00 && phys < 0x1F802000) {
        if (size == 4) return spu.read(phys - 0x1F801C00) | static_cast<u32>(spu.read(phys - 0x1F801C00 + 2)) << 16;
        return spu.read(phys - 0x1F801C00);
    }
    if (phys == 0x1F8010C0) return kernel_.dma4_addr;
    if (phys == 0x1F8010C4) return kernel_.dma4_size;
    return 0;
}

void Machine::io_write(u32 phys, u32 value, int size) {
    if (phys >= 0x1F801C00 && phys < 0x1F802000) {
        u32 o = phys - 0x1F801C00;
        if ((o == 0x188 || o == 0x18A) && value) {
            for (u32 b = 0; b < 16; b++) {
                u32 v = (o == 0x188 ? 0 : 16) + b;
                if (!(value >> b & 1) || v >= 24) continue;
                const u16* r = &spu.regs[v * 8];
                sound_events.push_back({0, static_cast<u8>(v), r[2], r[0], r[1], r[3] * 8u, 0, 0});
            }
        }
        spu.write(o, static_cast<u16>(value));
        if (size == 4) spu.write(o + 2, static_cast<u16>(value >> 16));
        return;
    }
    switch (phys) {
        case 0x1F8010C0:
            kernel_.dma4_addr = value & 0xFFFFFF;
            break;
        case 0x1F8010C4:
            kernel_.dma4_size = value;
            break;
        case 0x1F8010C8:
            if (value & 0x01000000) {
                u32 bytes = (kernel_.dma4_size & 0xFFFF) * (kernel_.dma4_size >> 16) * 4;
                bytes = std::min(bytes, kRamSize - (kernel_.dma4_addr & (kRamSize - 1)));
                u8* p = &cpu.ram[kernel_.dma4_addr & (kRamSize - 1)];
                if (value & 1) {
                    spu.dma(p, bytes);
                } else {
                    spu.dma_read(p, bytes);
                }
                kernel_.dma4_pending = 1;
                kernel_.dma4_due = cpu.icount + 200;
                cpu.next_event = std::min(cpu.next_event, kernel_.dma4_due);
            }
            break;
        default:
            break;
    }
}

void Machine::syscall(u32) {
    u8 old = kernel_.irq_enabled;
    if (cpu.r[A0] == 1) {
        kernel_.irq_enabled = 0;
        cpu.r[V0] = old;
    } else if (cpu.r[A0] == 2) {
        kernel_.irq_enabled = 1;
    }
}

// ---- Memory ---------------------------------------------------------------------------------------------------------

std::string Machine::string_at(u32 a, size_t max) {
    std::string s;
    while (s.size() < max) {
        u8 c = r8(a++);
        if (!c) break;
        s += static_cast<char>(c);
    }
    return s;
}

void Machine::read_block(u32 a, void* out, size_t n) {
    u32 phys = a & 0x1FFFFFFF;
    if (phys < kRamSize && phys + n <= kRamSize) {
        std::memcpy(out, &cpu.ram[phys], n);
        return;
    }
    for (size_t i = 0; i < n; i++) static_cast<u8*>(out)[i] = r8(a + static_cast<u32>(i));
}

void Machine::write_block(u32 a, const void* in, size_t n) {
    u32 phys = a & 0x1FFFFFFF;
    if (phys < kRamSize && phys + n <= kRamSize) {
        std::memcpy(&cpu.ram[phys], in, n);
        return;
    }
    for (size_t i = 0; i < n; i++) w8(a + static_cast<u32>(i), static_cast<const u8*>(in)[i]);
}

u32 Machine::scratch_alloc(u32 bytes) {
    u32 a = scratch_top_;
    bytes = (bytes + 7) & ~7u;
    if (a + bytes > kTestAreaEnd) throw std::runtime_error("scratch_alloc: the test area is full");
    scratch_top_ += bytes;
    std::memset(&cpu.ram[a & (kRamSize - 1)], 0, bytes);
    return a;
}

// ---- Snapshots ------------------------------------------------------------------------------------------------------

namespace {

constexpr char kMagic[8] = {'B', 'L', 'O', 'R', 'A', 'C', 'L', '3'};

}  // namespace

std::vector<u8> Machine::save() const {
    std::vector<u8> out;
    auto put = [&](const void* p, size_t n) {
        out.insert(out.end(), static_cast<const u8*>(p), static_cast<const u8*>(p) + n);
    };
    u32 kernel_size = sizeof(kernel_);
    put(kMagic, 8);
    put(&kernel_size, 4);
    put(cpu.ram.get(), kRamSize);
    put(cpu.scratch.get(), kScratchSize);
    put(cpu.r, sizeof(cpu.r));
    put(&cpu.hi, 4);
    put(&cpu.lo, 4);
    put(&cpu.pc, 4);
    put(cpu.cop0, sizeof(cpu.cop0));
    put(&cpu.icount, 8);
    put(&cpu.gte.s, sizeof(cpu.gte.s));
    put(&kernel_, sizeof(kernel_));
    put(&skip_hook_, 4);
    put(&gpu.s, sizeof(gpu.s));
    put(gpu.vram.data(), gpu.vram.size() * 2);
    put(spu.regs, sizeof(spu.regs));
    put(spu.voice, sizeof(spu.voice));
    put(&spu.transfer, 4);
    put(&spu.endx, 4);
    put(spu.ram.data(), spu.ram.size());
    return out;
}

void Machine::restore(const std::vector<u8>& in) {
    size_t at = 0;
    auto get = [&](void* p, size_t n) {
        if (at + n > in.size()) throw std::runtime_error("truncated snapshot");
        std::memcpy(p, &in[at], n);
        at += n;
    };
    char magic[8];
    u32 kernel_size = 0;
    get(magic, 8);
    get(&kernel_size, 4);
    if (std::memcmp(magic, kMagic, 8) || kernel_size != sizeof(kernel_))
        throw std::runtime_error("snapshot of another version of the oracle: make it again");
    get(cpu.ram.get(), kRamSize);
    get(cpu.scratch.get(), kScratchSize);
    get(cpu.r, sizeof(cpu.r));
    get(&cpu.hi, 4);
    get(&cpu.lo, 4);
    get(&cpu.pc, 4);
    get(cpu.cop0, sizeof(cpu.cop0));
    get(&cpu.icount, 8);
    get(&cpu.gte.s, sizeof(cpu.gte.s));
    get(&kernel_, sizeof(kernel_));
    get(&skip_hook_, 4);
    get(&gpu.s, sizeof(gpu.s));
    get(gpu.vram.data(), gpu.vram.size() * 2);
    get(spu.regs, sizeof(spu.regs));
    get(spu.voice, sizeof(spu.voice));
    get(&spu.transfer, 4);
    get(&spu.endx, 4);
    get(spu.ram.data(), spu.ram.size());
    if (exe_ != exes_[kernel_.exe_index].name) install(kernel_.exe_index);
    scratch_top_ = kTestArea;
    sound_events.clear();
}

void Machine::save_file(const std::string& path) const {
    std::vector<u8> b = save();
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
    if (!f) throw std::runtime_error("cannot write " + path);
}

void Machine::load_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + path);
    std::vector<u8> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    restore(b);
}

// ---- Symbols and reports --------------------------------------------------------------------------------------------

u32 Machine::address_of(const std::string& name) const {
    if (exe_.empty()) return 0;
    const auto& names = program().by_name;
    if (auto it = names.find(name); it != names.end()) return it->second;
    std::string digits = name;
    for (const char* prefix : {"func_", "D_", "0x", "0X"}) {
        if (digits.starts_with(prefix)) digits.erase(0, std::strlen(prefix));
    }
    if (digits.size() != 8 || digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return 0;
    return static_cast<u32>(std::stoul(digits, nullptr, 16));
}

u32 Machine::function_start(u32 address) const {
    const auto& f = program().functions;
    auto it = std::upper_bound(f.begin(), f.end(), address);
    return it == f.begin() || address >= program().text + program().size ? 0 : *std::prev(it);
}

std::string Machine::name_of(u32 address) const {
    if (exe_.empty()) return std::format("{:08X}", address);
    u32 start = function_start(address);
    if (!start) return std::format("{:08X}", address);
    auto it = program().symbols.find(start);
    std::string name = it != program().symbols.end() ? it->second : std::format("func_{:08X}", start);
    return address == start ? name : std::format("{}+0x{:X}", name, address - start);
}

std::string Machine::backtrace(u32 pc) {
    std::string out;
    u32 sp = cpu.r[SP], ra = cpu.r[RA];
    for (int depth = 0; depth < 40; depth++) {
        out += std::format("  #{} {:08X} {}\n", depth, pc, name_of(pc));
        u32 start = function_start(pc);
        if (!start) break;
        // The prologue tells the frame's size and where ra was saved; before that point ra is still in its register.
        u32 frame = 0;
        bool saved = false;
        for (u32 a = start; a < pc && a < start + 0x100; a += 4) {
            u32 w = r32(a);
            if (w >> 16 == 0x27BD && (w & 0x8000) && !frame) frame = 0x10000 - (w & 0xFFFF);
            if (w >> 16 == 0xAFBF && !saved) {
                u32 slot = sp + (w & 0xFFFF);
                if ((slot & 0x1FFFFFFF) < kRamSize) ra = r32(slot);
                saved = true;
            }
        }
        if (depth > 0 && !saved) break;
        sp += frame;
        if ((ra & 3) || (ra | 0x80000000) == Cpu::kReturn || !function_start(ra)) break;
        pc = ra - 8;
    }
    return out;
}

std::string Machine::describe_fault(const std::string& what, u32 pc) {
    std::string out = std::format("{} at {} (tick {}, instruction {})\n", what, name_of(pc), kernel_.ticks, cpu.icount);
    static const char* names[] = {"zr", "at", "v0", "v1", "a0", "a1", "a2", "a3", "t0", "t1", "t2",
                                  "t3", "t4", "t5", "t6", "t7", "s0", "s1", "s2", "s3", "s4", "s5",
                                  "s6", "s7", "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra"};
    for (int i = 0; i < 32; i++) out += std::format("  {}={:08X}{}", names[i], cpu.r[i], i % 8 == 7 ? "\n" : "");
    try {
        out += backtrace(pc);
    } catch (const Trap&) {
        out += "  (stack unreadable)\n";
    }
    return out;
}

// ---- The game's state -----------------------------------------------------------------------------------------------

u32 Machine::game() {
    if (exe_ != "BLASTO" && exe_ != "BABES") return 0;
    u32 g = r32(relocate(kGamePointer));
    return (g & 0x1FFFFFFF) < kRamSize ? g : 0;
}

u32 Machine::player() {
    u32 g = game();
    return g ? r32(g + 0x54) : 0;
}

std::vector<u8> Machine::picture(int& width, int& height, bool displayed) const {
    Rect r = displayed ? kernel_.display : kernel_.draw_area;
    bool rgb24 = displayed && kernel_.display_rgb24;
    if (r.w <= 0 || r.h <= 0) r = {0, 0, 512, 240};
    width = r.w;
    height = r.h;
    return gpu.to_rgb(r, rgb24);
}

void Machine::save_picture(const std::string& path, bool displayed) const {
    int w = 0, h = 0;
    std::vector<u8> rgb = picture(w, h, displayed);
    write_png(path, rgb, w, h);
}

}  // namespace oracle
