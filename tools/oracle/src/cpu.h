#pragma once

#include <memory>
#include <vector>

#include "gte.h"
#include "types.h"

namespace oracle {

enum Reg {
    ZERO,
    AT,
    V0,
    V1,
    A0,
    A1,
    A2,
    A3,
    T0,
    T1,
    T2,
    T3,
    T4,
    T5,
    T6,
    T7,
    S0,
    S1,
    S2,
    S3,
    S4,
    S5,
    S6,
    S7,
    T8,
    T9,
    K0,
    K1,
    GP,
    SP,
    FP,
    RA
};

// What the CPU needs from the machine around it.
class CpuHost {
public:
    virtual ~CpuHost() = default;
    virtual u32 io_read(u32 phys, int size) = 0;
    virtual void io_write(u32 phys, u32 value, int size) = 0;
    // The code at `pc` has a hook. Returns true if the hook replaced the function (the CPU returns to ra), false to run
    // the original instruction. May set Cpu::stop.
    virtual bool hook(u32 pc) = 0;
    virtual void syscall(u32 pc) = 0;
    // Called at taken jumps once icount reaches next_event.
    virtual void event() = 0;
    virtual std::string describe_fault(const std::string& what, u32 pc) = 0;
};

// R3000A interpreter over predecoded instructions. Branch delay slots are exact; the load delay is honoured where the
// next instruction reads the loaded register.
class Cpu {
public:
    explicit Cpu(CpuHost& host);

    // Runs from `pc` until the magic return address is reached or `stop` is set.
    void run();

    u32 r[32]{};
    u32 hi = 0, lo = 0;
    u32 pc = 0;
    u32 fault_pc = 0;  // instruction being executed, for reports
    u32 cop0[32]{};
    u64 icount = 0;
    u64 next_event = ~0ull;
    bool stop = false;
    Gte gte;

    std::unique_ptr<u8[]> ram;
    std::unique_ptr<u8[]> scratch;

    // Jumping here ends run(): the return address of calls made by the host.
    static constexpr u32 kReturn = 0x8000E000;

    void set_hook(u32 addr, bool on);
    void flush_code();  // forget all predecoded instructions

    u32 read(u32 addr, int size);
    void write(u32 addr, u32 value, int size);

private:
    struct Decoded {
        u8 op, rs, rt, rd;
        s32 imm;
    };

    template <typename T>
    T load(u32 addr);
    template <typename T>
    void store(u32 addr, T value);
    [[noreturn]] void fault(const char* what, u32 addr);
    Decoded decode(u32 pc, bool with_hazard = true);
    const Decoded& fetch(u32 pc);
    void exec_simple(const Decoded& d);
    void exec_delay(u32 pc);
    static bool reads(const Decoded& d, u32 reg);
    static int writes(const Decoded& d);
    bool is_branch(const Decoded& d) const;

    CpuHost& host_;
    std::vector<Decoded> code_;
    std::vector<u8> hooked_;
};

}  // namespace oracle
