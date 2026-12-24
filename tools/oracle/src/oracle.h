#pragma once

// The oracle's C++ API: a machine that runs the original executables of the player's disc with the PsyQ library
// replaced at function level. See docs/ORACLE.md.

#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "cpu.h"
#include "disc.h"
#include "gpu.h"
#include "spu.h"

namespace oracle {

// One tick of input. Buttons are the PlayStation pad bits, 1 = pressed: 0001 L2, 0002 R2, 0004 L1, 0008 R1, 0010
// triangle, 0020 circle, 0040 cross, 0080 square, 0100 select, 0200 L3, 0400 R3, 0800 start, 1000 up, 2000 right,
// 4000 down, 8000 left. Sticks are 0..255 with 128 in the middle.
struct PadInput {
    u16 buttons = 0;
    u8 lx = 128, ly = 128, rx = 128, ry = 128;
};

// The input file: "frame buttons_hex [lx ly rx ry]" per 30 Hz tick, '#' starts a comment. A line stays in force until
// the next one.
class InputScript {
public:
    static InputScript parse(const std::string& text);
    static InputScript load(const std::string& path);
    PadInput at(u32 tick) const;
    void set(u32 tick, PadInput in) { lines_[tick] = in; }
    bool uses_sticks() const;

private:
    std::map<u32, PadInput> lines_;
};

struct Config {
    std::string disc;  // .cue or .bin
    bool draw = true;  // false: do not rasterize (faster; screenshots stay black)
    bool dithering = false;
    bool analog_pad = false;     // the pad reports as a DualShock (id 73) instead of digital (41)
    bool full_trace = false;     // trace_line() writes every known field of every actor
    bool capture_audio = false;  // collect the SPU's output in Machine::audio
    u64 max_idle = 2'000'000;    // instructions without a VSync before one is forced (busy waits, loading)
    u64 max_tick = 400'000'000;  // instructions without a completed tick before the program is declared hung (Trap)
    std::function<void(const std::string&)> log;
};

// Reasons for run() to return.
enum class Stop { kTick, kBreak, kExit };

class Machine;
// Handler of a called function. Return true to replace it (set the result with set_result), false to let it run.
using CallHandler = std::function<bool(Machine&)>;

class Machine final : public CpuHost {
public:
    explicit Machine(Config config);
    ~Machine() override;
    Machine(const Machine&) = delete;
    Machine& operator=(const Machine&) = delete;

    // ---- Programs -------------------------------------------------------------------------------------------------
    // Loads an executable of the disc ("BLASTO", "BABES", "FRONTEND", "SCUS_944.12") and prepares its entry point.
    void boot(const std::string& exe);
    // Boots BLASTO.EXE (or BABES.EXE) so that it starts at a level; names and numbers are those of level_names().
    void start_level(int level, const std::string& exe = "BLASTO");
    static const std::vector<std::string>& level_names();
    static int level_id(const std::string& name_or_number);  // -1 if unknown

    // Runs until `count` more ticks have completed (a tick is one pass of the game's main loop, one frame of 30 Hz).
    Stop run_ticks(u32 count);
    u32 ticks() const { return kernel_.ticks; }
    const std::string& exe() const { return exe_; }

    // ---- Input ---------------------------------------------------------------------------------------------------
    void set_input(PadInput in) {
        live_input_ = in;
        script_.reset();
    }
    void set_input_script(InputScript script);

    // ---- Memory --------------------------------------------------------------------------------------------------
    u32 r32(u32 a) { return cpu.read(a, 4); }
    u16 r16(u32 a) { return static_cast<u16>(cpu.read(a, 2)); }
    u8 r8(u32 a) { return static_cast<u8>(cpu.read(a, 1)); }
    s32 rs32(u32 a) { return static_cast<s32>(r32(a)); }
    s16 rs16(u32 a) { return static_cast<s16>(r16(a)); }
    void w32(u32 a, u32 v) { cpu.write(a, v, 4); }
    void w16(u32 a, u32 v) { cpu.write(a, v, 2); }
    void w8(u32 a, u32 v) { cpu.write(a, v, 1); }
    std::string string_at(u32 a, size_t max = 256);
    void read_block(u32 a, void* out, size_t n);
    void write_block(u32 a, const void* in, size_t n);
    // Memory for structures a test builds: from the kernel's area, which nothing else uses. Zeroed; freed all at once.
    u32 scratch_alloc(u32 bytes);
    void scratch_reset() { scratch_top_ = kTestArea; }

    // ---- Calls ---------------------------------------------------------------------------------------------------
    // Calls a function of the program with up to 16 arguments and returns v0 (v1 in last_v1()). Registers are restored,
    // memory keeps the function's changes. Throws Trap.
    u32 call(u32 address, std::span<const u32> args = {});
    u32 call(u32 address, std::initializer_list<u32> args) {
        return call(address, std::span<const u32>(args.begin(), args.size()));
    }
    u32 last_v1() const { return last_v1_; }
    // Runs `handler` whenever the instruction at `address` is reached, before it executes.
    int on_call(u32 address, CallHandler handler);
    void remove_hook(int id);
    u32 arg(int i);  // argument i of the function being entered
    void set_result(u32 v) { cpu.r[V0] = v; }
    void request_stop() {
        cpu.stop = true;
        stop_reason_ = Stop::kBreak;
    }

    // ---- Snapshots -----------------------------------------------------------------------------------------------
    std::vector<u8> save() const;
    void restore(const std::vector<u8>& snapshot);
    void save_file(const std::string& path) const;
    void load_file(const std::string& path);

    // ---- Symbols and reports -------------------------------------------------------------------------------------
    // "func_80038E14", "0x80038E14", "80038E14" or a library function's name; 0 if unknown.
    u32 address_of(const std::string& name) const;
    std::string name_of(u32 address) const;  // function+offset
    u32 function_start(u32 address) const;
    std::string backtrace(u32 pc);
    // Address in the running executable of a function or variable of BLASTO.EXE (BABES.EXE is shifted).
    u32 relocate(u32 blasto_address) const;

    // ---- The game's state ---------------------------------------------------------------------------------------
    u32 game();                // *D_800CDC9C, 0 before it exists
    u32 player();              // game + 0x54
    std::string trace_line();  // one JSON object, see docs/ORACLE.md

    // ---- Pictures and sound -------------------------------------------------------------------------------------
    // The picture drawn last: the area the draw environment covers. `displayed`: what the display shows instead.
    std::vector<u8> picture(int& width, int& height, bool displayed = false) const;
    void save_picture(const std::string& path, bool displayed = false) const;
    std::vector<s16> audio;  // stereo, 44100 Hz, with Config::capture_audio

    // Things the sound hardware was asked to do since the last trace line.
    struct SoundEvent {
        u8 kind;  // 0 voice key on, 1 XA stream start, 2 XA stream stop
        u8 voice;
        u16 pitch;
        u16 left, right;
        u32 address;  // sample address in sound RAM, or the disc sector
        u8 file, channel;
    };
    std::vector<SoundEvent> sound_events;

    Cpu cpu;
    Gpu gpu;
    Spu spu;
    Disc disc;
    Config config;

    void log(const std::string& s) const {
        if (config.log) config.log(s);
    }

private:
    friend struct Hle;
    static constexpr u32 kTestArea = 0x80001000;  // scratch_alloc: 80001000..8000D000
    static constexpr u32 kTestAreaEnd = 0x8000D000;
    static constexpr u32 kResultArea = 0x8000E100;  // result bytes handed to disc callbacks
    static constexpr u32 kIrqStack = 0x8000FFE0;

    struct Event {
        u8 used, enabled, ready;
        u32 cls, spec, mode, func;
    };
    // Everything the replaced library and the hardware remember. Plain data: it is saved in snapshots as it is.
    struct Kernel {
        u32 exe_index;
        u32 ticks;
        u32 vblanks, last_vsync, tick_vblank;
        u8 nested;  // the last tick was counted by nested_tick()
        u64 last_vsync_icount;
        u8 callbacks_ready, irq_enabled, in_irq, card_started;
        u32 vsync_cb[8], irq_cb[16], dma_cb[8], draw_sync_cb;
        Event events[48];
        u32 pad_buf[2], pad_len[2];
        u8 pad_started;
        struct {
            u16 target;
            u16 mode;
            u8 running;
        } counter[4];
        // Disc drive.
        struct {
            u32 lba;                          // set by Setloc
            u8 mode, file, channel, reading;  // reading: 0 idle, 1 reading
            u32 next_lba;
            u8 sector_ready, muted;
            u8 sector[2352];
            u32 sector_lba;
            u32 sync_cb, ready_cb, read_cb, data_cb;
            u8 sync_pending, sync_result;
            u64 sync_due;
            u8 read_pending;
            u64 read_due;
            u32 read_dst, read_sectors, read_lba;
            u32 budget;  // sectors the stream may deliver, in halves
            u8 last_command;
            u8 xa_playing;
        } cd;
        u32 dma4_addr, dma4_size;
        u8 dma4_pending;
        u64 dma4_due;
        u64 idle_since;
        Rect draw_area, display;
        u8 display_rgb24, display_on;
        u32 sound_ticks;
    } kernel_{};

    struct Executable {
        std::string name;
        std::vector<u8> bytes;  // header and text
        u32 pc, gp, text, size, stack;
        std::vector<u32> functions;  // starts, sorted
        std::map<u32, std::string> symbols;
        std::map<std::string, u32> by_name;
    };

    u32 io_read(u32 phys, int size) override;
    void io_write(u32 phys, u32 value, int size) override;
    bool hook(u32 pc) override;
    void syscall(u32 pc) override;
    void event() override;
    std::string describe_fault(const std::string& what, u32 pc) override;

    void install(size_t exe_index);
    void schedule();
    void irq(u32 function, std::initializer_list<u32> args);
    void vblank();
    void process_due(bool force);
    void cd_stream();
    void tick_begin();
    void nested_tick();
    void deliver_event(u32 cls, u32 spec);
    void fill_pads();
    PadInput current_input() const;
    const Executable& program() const { return exes_[kernel_.exe_index]; }

    std::vector<Executable> exes_;
    std::string exe_;
    std::unordered_map<u32, std::function<bool(Machine&)>> library_;  // physical address -> replacement
    struct UserHook {
        int id;
        CallHandler handler;
    };
    std::unordered_map<u32, std::vector<UserHook>> hooks_;
    int next_hook_ = 1;
    u32 skip_hook_ = ~0u;
    u32 target_tick_ = 0;
    u64 tick_icount_ = 0;
    Stop stop_reason_ = Stop::kTick;
    u32 tick_address_ = 0;
    int start_level_ = -1;
    PadInput live_input_;
    std::unique_ptr<InputScript> script_;
    u32 scratch_top_ = kTestArea;
    u32 last_v1_ = 0;
};

}  // namespace oracle
