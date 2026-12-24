#include "cpu.h"

#include <cstring>
#include <format>

namespace oracle {
namespace {

enum Op : u8 {
    kUndecoded,
    // Instructions that change the flow or need the main loop.
    J,
    JAL,
    JR,
    JALR,
    BEQ,
    BNE,
    BLEZ,
    BGTZ,
    BLTZ,
    BGEZ,
    BLTZAL,
    BGEZAL,
    SYSCALL,
    BREAK,
    kHook,
    kExit,
    kLoadHazard,
    kIllegal,
    kFirstSimple,
    NOP = kFirstSimple,
    SLL,
    SRL,
    SRA,
    SLLV,
    SRLV,
    SRAV,
    MFHI,
    MTHI,
    MFLO,
    MTLO,
    MULT,
    MULTU,
    DIV,
    DIVU,
    ADD,
    ADDU,
    SUB,
    SUBU,
    AND,
    OR,
    XOR,
    NOR,
    SLT,
    SLTU,
    ADDI,
    ADDIU,
    SLTI,
    SLTIU,
    ANDI,
    ORI,
    XORI,
    LUI,
    LB,
    LH,
    LWL,
    LW,
    LBU,
    LHU,
    LWR,
    SB,
    SH,
    SWL,
    SW,
    SWR,
    MFC0,
    MTC0,
    RFE,
    MFC2,
    CFC2,
    MTC2,
    CTC2,
    COP2,
    LWC2,
    SWC2,
};

}  // namespace

Cpu::Cpu(CpuHost& host)
    : ram(new u8[kRamSize]()),
      scratch(new u8[kScratchSize]()),
      host_(host),
      code_(kRamSize / 4),
      hooked_(kRamSize / 4) {}

void Cpu::set_hook(u32 addr, bool on) {
    u32 i = (addr & (kRamSize - 1)) >> 2;
    hooked_[i] = on;
    code_[i].op = kUndecoded;
}

void Cpu::flush_code() { std::memset(code_.data(), 0, code_.size() * sizeof(Decoded)); }

void Cpu::fault(const char* what, u32 addr) {
    throw Trap(host_.describe_fault(std::format("{} {:08X}", what, addr), fault_pc));
}

template <typename T>
inline T Cpu::load(u32 addr) {
    if (addr & (sizeof(T) - 1)) fault("unaligned read from", addr);
    u32 phys = addr & 0x1FFFFFFF;
    T v;
    if (phys < kRamSize && addr < 0xC0000000) [[likely]] {
        std::memcpy(&v, &ram[phys], sizeof(T));
        return v;
    }
    if ((phys & ~(kScratchSize - 1)) == 0x1F800000) {
        std::memcpy(&v, &scratch[phys & (kScratchSize - 1)], sizeof(T));
        return v;
    }
    if (addr >= 0xC0000000 || (addr >= 0x20000000 && addr < 0x80000000)) fault("read from bad address", addr);
    if (phys < 0x800000) {
        std::memcpy(&v, &ram[phys & (kRamSize - 1)], sizeof(T));
        return v;
    }
    if (phys >= 0x1F801000 && phys < 0x1F803000) return static_cast<T>(host_.io_read(phys, sizeof(T)));
    fault("read from bad address", addr);
}

template <typename T>
inline void Cpu::store(u32 addr, T value) {
    if (addr & (sizeof(T) - 1)) fault("unaligned write to", addr);
    u32 phys = addr & 0x1FFFFFFF;
    if (phys < kRamSize && addr < 0xC0000000) [[likely]] {
        std::memcpy(&ram[phys], &value, sizeof(T));
        return;
    }
    if ((phys & ~(kScratchSize - 1)) == 0x1F800000) {
        std::memcpy(&scratch[phys & (kScratchSize - 1)], &value, sizeof(T));
        return;
    }
    if (addr == 0xFFFE0130) return;  // cache control
    if (addr >= 0xC0000000 || (addr >= 0x20000000 && addr < 0x80000000)) fault("write to bad address", addr);
    if (phys < 0x800000) {
        std::memcpy(&ram[phys & (kRamSize - 1)], &value, sizeof(T));
        return;
    }
    if (phys >= 0x1F801000 && phys < 0x1F803000) {
        host_.io_write(phys, value, sizeof(T));
        return;
    }
    fault("write to bad address", addr);
}

u32 Cpu::read(u32 addr, int size) { return size == 1 ? load<u8>(addr) : size == 2 ? load<u16>(addr) : load<u32>(addr); }

void Cpu::write(u32 addr, u32 value, int size) {
    if (size == 1) {
        store<u8>(addr, static_cast<u8>(value));
    } else if (size == 2) {
        store<u16>(addr, static_cast<u16>(value));
    } else {
        store<u32>(addr, value);
    }
}

bool Cpu::is_branch(const Decoded& d) const { return d.op >= J && d.op <= BGEZAL; }

bool Cpu::reads(const Decoded& d, u32 reg) {
    switch (d.op) {
        case JR:
        case JALR:
        case BLEZ:
        case BGTZ:
        case BLTZ:
        case BGEZ:
        case BLTZAL:
        case BGEZAL:
        case MTHI:
        case MTLO:
        case ADDI:
        case ADDIU:
        case SLTI:
        case SLTIU:
        case ANDI:
        case ORI:
        case XORI:
        case LB:
        case LH:
        case LW:
        case LBU:
        case LHU:
        case LWC2:
        case SWC2:
            return d.rs == reg;
        case LWL:
        case LWR:
            return d.rs == reg;  // the merge with rt sees the loaded value on the hardware
        case SLL:
        case SRL:
        case SRA:
        case MTC0:
        case MTC2:
        case CTC2:
            return d.rt == reg;
        case BEQ:
        case BNE:
        case SLLV:
        case SRLV:
        case SRAV:
        case MULT:
        case MULTU:
        case DIV:
        case DIVU:
        case ADD:
        case ADDU:
        case SUB:
        case SUBU:
        case AND:
        case OR:
        case XOR:
        case NOR:
        case SLT:
        case SLTU:
        case SB:
        case SH:
        case SWL:
        case SW:
        case SWR:
            return d.rs == reg || d.rt == reg;
        default:
            return false;
    }
}

int Cpu::writes(const Decoded& d) {
    switch (d.op) {
        case SLL:
        case SRL:
        case SRA:
        case SLLV:
        case SRLV:
        case SRAV:
        case MFHI:
        case MFLO:
        case ADD:
        case ADDU:
        case SUB:
        case SUBU:
        case AND:
        case OR:
        case XOR:
        case NOR:
        case SLT:
        case SLTU:
            return d.rd;
        case ADDI:
        case ADDIU:
        case SLTI:
        case SLTIU:
        case ANDI:
        case ORI:
        case XORI:
        case LUI:
        case LB:
        case LH:
        case LWL:
        case LW:
        case LBU:
        case LHU:
        case LWR:
        case MFC0:
        case MFC2:
        case CFC2:
            return d.rt;
        default:
            return -1;
    }
}

Cpu::Decoded Cpu::decode(u32 pc, bool with_hazard) {
    u32 w;
    std::memcpy(&w, &ram[pc & (kRamSize - 1) & ~3u], 4);
    Decoded d{};
    d.rs = w >> 21 & 31;
    d.rt = w >> 16 & 31;
    d.rd = w >> 11 & 31;
    s32 simm = static_cast<s16>(w);
    s32 uimm = w & 0xFFFF;
    auto set = [&](Op op, s32 imm = 0) {
        d.op = op;
        d.imm = imm;
    };
    auto branch = [&](Op op) { set(op, simm * 4); };
    switch (w >> 26) {
        case 0x00: {
            s32 sa = w >> 6 & 31;
            switch (w & 63) {
                case 0x00:
                    set(w ? SLL : NOP, sa);
                    break;
                case 0x02:
                    set(SRL, sa);
                    break;
                case 0x03:
                    set(SRA, sa);
                    break;
                case 0x04:
                    set(SLLV);
                    break;
                case 0x06:
                    set(SRLV);
                    break;
                case 0x07:
                    set(SRAV);
                    break;
                case 0x08:
                    set(JR);
                    break;
                case 0x09:
                    set(JALR);
                    break;
                case 0x0C:
                    set(SYSCALL);
                    break;
                case 0x0D:
                    set(BREAK, w >> 6 & 0xFFFFF);
                    break;
                case 0x10:
                    set(MFHI);
                    break;
                case 0x11:
                    set(MTHI);
                    break;
                case 0x12:
                    set(MFLO);
                    break;
                case 0x13:
                    set(MTLO);
                    break;
                case 0x18:
                    set(MULT);
                    break;
                case 0x19:
                    set(MULTU);
                    break;
                case 0x1A:
                    set(DIV);
                    break;
                case 0x1B:
                    set(DIVU);
                    break;
                case 0x20:
                    set(ADD);
                    break;
                case 0x21:
                    set(ADDU);
                    break;
                case 0x22:
                    set(SUB);
                    break;
                case 0x23:
                    set(SUBU);
                    break;
                case 0x24:
                    set(AND);
                    break;
                case 0x25:
                    set(OR);
                    break;
                case 0x26:
                    set(XOR);
                    break;
                case 0x27:
                    set(NOR);
                    break;
                case 0x2A:
                    set(SLT);
                    break;
                case 0x2B:
                    set(SLTU);
                    break;
                default:
                    set(kIllegal);
                    break;
            }
            break;
        }
        case 0x01:
            branch(d.rt & 0x10 && (d.rt & 0x0E) == 0 ? (d.rt & 1 ? BGEZAL : BLTZAL) : (d.rt & 1 ? BGEZ : BLTZ));
            break;
        case 0x02:
            set(J, static_cast<s32>((pc & 0xF0000000) | (w & 0x3FFFFFF) << 2));
            break;
        case 0x03:
            set(JAL, static_cast<s32>((pc & 0xF0000000) | (w & 0x3FFFFFF) << 2));
            break;
        case 0x04:
            branch(BEQ);
            break;
        case 0x05:
            branch(BNE);
            break;
        case 0x06:
            branch(BLEZ);
            break;
        case 0x07:
            branch(BGTZ);
            break;
        case 0x08:
            set(ADDI, simm);
            break;
        case 0x09:
            set(ADDIU, simm);
            break;
        case 0x0A:
            set(SLTI, simm);
            break;
        case 0x0B:
            set(SLTIU, simm);
            break;
        case 0x0C:
            set(ANDI, uimm);
            break;
        case 0x0D:
            set(ORI, uimm);
            break;
        case 0x0E:
            set(XORI, uimm);
            break;
        case 0x0F:
            set(LUI, uimm << 16);
            break;
        case 0x10:
            set(d.rs == 0 ? MFC0 : d.rs == 4 ? MTC0 : d.rs == 0x10 ? RFE : kIllegal);
            break;
        case 0x12:
            if (d.rs & 0x10) {
                set(COP2, static_cast<s32>(w & 0x1FFFFFF));
            } else {
                set(d.rs == 0 ? MFC2 : d.rs == 2 ? CFC2 : d.rs == 4 ? MTC2 : d.rs == 6 ? CTC2 : kIllegal);
            }
            break;
        case 0x20:
            set(LB, simm);
            break;
        case 0x21:
            set(LH, simm);
            break;
        case 0x22:
            set(LWL, simm);
            break;
        case 0x23:
            set(LW, simm);
            break;
        case 0x24:
            set(LBU, simm);
            break;
        case 0x25:
            set(LHU, simm);
            break;
        case 0x26:
            set(LWR, simm);
            break;
        case 0x28:
            set(SB, simm);
            break;
        case 0x29:
            set(SH, simm);
            break;
        case 0x2A:
            set(SWL, simm);
            break;
        case 0x2B:
            set(SW, simm);
            break;
        case 0x2E:
            set(SWR, simm);
            break;
        case 0x32:
            set(LWC2, simm);
            break;
        case 0x3A:
            set(SWC2, simm);
            break;
        default:
            set(kIllegal);
            break;
    }
    if (with_hazard) {
        bool is_load = (d.op >= LB && d.op <= LWR) || d.op == MFC0 || d.op == MFC2 || d.op == CFC2;
        if (is_load && d.rt != 0 && reads(decode(pc + 4, false), d.rt)) d.op = kLoadHazard;
    }
    return d;
}

const Cpu::Decoded& Cpu::fetch(u32 pc) {
    u32 phys = pc & 0x1FFFFFFF;
    if (phys >= kRamSize || (pc & 3)) fault("jump to bad address", pc);
    Decoded& d = code_[phys >> 2];
    if (d.op == kUndecoded) {
        d = decode(pc);
        if (hooked_[phys >> 2]) d.op = kHook;
        if ((pc | 0x80000000) == kReturn) d.op = kExit;
    }
    return d;
}

inline __attribute__((always_inline)) void Cpu::exec_simple(const Decoded& d) {
    u32 rs = r[d.rs], rt = r[d.rt];
    auto rd = [&](u32 v) { r[d.rd] = v; };
    auto wt = [&](u32 v) { r[d.rt] = v; };
    u32 imm = static_cast<u32>(d.imm);
    switch (d.op) {
        case NOP:
            break;
        case SLL:
            rd(rt << imm);
            break;
        case SRL:
            rd(rt >> imm);
            break;
        case SRA:
            rd(static_cast<u32>(static_cast<s32>(rt) >> imm));
            break;
        case SLLV:
            rd(rt << (rs & 31));
            break;
        case SRLV:
            rd(rt >> (rs & 31));
            break;
        case SRAV:
            rd(static_cast<u32>(static_cast<s32>(rt) >> (rs & 31)));
            break;
        case MFHI:
            rd(hi);
            break;
        case MTHI:
            hi = rs;
            break;
        case MFLO:
            rd(lo);
            break;
        case MTLO:
            lo = rs;
            break;
        case MULT: {
            s64 v = static_cast<s64>(static_cast<s32>(rs)) * static_cast<s32>(rt);
            lo = static_cast<u32>(v);
            hi = static_cast<u32>(v >> 32);
            break;
        }
        case MULTU: {
            u64 v = static_cast<u64>(rs) * rt;
            lo = static_cast<u32>(v);
            hi = static_cast<u32>(v >> 32);
            break;
        }
        case DIV:
            if (rt == 0) {
                lo = static_cast<s32>(rs) < 0 ? 1 : 0xFFFFFFFF;
                hi = rs;
            } else if (rs == 0x80000000 && rt == 0xFFFFFFFF) {
                lo = rs;
                hi = 0;
            } else {
                lo = static_cast<u32>(static_cast<s32>(rs) / static_cast<s32>(rt));
                hi = static_cast<u32>(static_cast<s32>(rs) % static_cast<s32>(rt));
            }
            break;
        case DIVU:
            lo = rt ? rs / rt : 0xFFFFFFFF;
            hi = rt ? rs % rt : rs;
            break;
        case ADD: {
            s32 v;
            if (__builtin_add_overflow(static_cast<s32>(rs), static_cast<s32>(rt), &v))
                fault("arithmetic overflow at", fault_pc);
            rd(static_cast<u32>(v));
            break;
        }
        case ADDU:
            rd(rs + rt);
            break;
        case SUB: {
            s32 v;
            if (__builtin_sub_overflow(static_cast<s32>(rs), static_cast<s32>(rt), &v))
                fault("arithmetic overflow at", fault_pc);
            rd(static_cast<u32>(v));
            break;
        }
        case SUBU:
            rd(rs - rt);
            break;
        case AND:
            rd(rs & rt);
            break;
        case OR:
            rd(rs | rt);
            break;
        case XOR:
            rd(rs ^ rt);
            break;
        case NOR:
            rd(~(rs | rt));
            break;
        case SLT:
            rd(static_cast<s32>(rs) < static_cast<s32>(rt));
            break;
        case SLTU:
            rd(rs < rt);
            break;
        case ADDI: {
            s32 v;
            if (__builtin_add_overflow(static_cast<s32>(rs), d.imm, &v)) fault("arithmetic overflow at", fault_pc);
            wt(static_cast<u32>(v));
            break;
        }
        case ADDIU:
            wt(rs + imm);
            break;
        case SLTI:
            wt(static_cast<s32>(rs) < d.imm);
            break;
        case SLTIU:
            wt(rs < imm);
            break;
        case ANDI:
            wt(rs & imm);
            break;
        case ORI:
            wt(rs | imm);
            break;
        case XORI:
            wt(rs ^ imm);
            break;
        case LUI:
            wt(imm);
            break;
        case LB:
            wt(static_cast<u32>(static_cast<s32>(static_cast<s8>(load<u8>(rs + imm)))));
            break;
        case LH:
            wt(static_cast<u32>(static_cast<s32>(static_cast<s16>(load<u16>(rs + imm)))));
            break;
        case LW:
            wt(load<u32>(rs + imm));
            break;
        case LBU:
            wt(load<u8>(rs + imm));
            break;
        case LHU:
            wt(load<u16>(rs + imm));
            break;
        case LWL: {
            u32 a = rs + imm, sh = (a & 3) * 8;
            u32 w = load<u32>(a & ~3u);
            wt((rt & (0x00FFFFFFu >> sh)) | w << (24 - sh));
            break;
        }
        case LWR: {
            u32 a = rs + imm, sh = (a & 3) * 8;
            u32 w = load<u32>(a & ~3u);
            wt((rt & ~(0xFFFFFFFFu >> sh)) | w >> sh);
            break;
        }
        case SB:
            store<u8>(rs + imm, static_cast<u8>(rt));
            break;
        case SH:
            store<u16>(rs + imm, static_cast<u16>(rt));
            break;
        case SW:
            store<u32>(rs + imm, rt);
            break;
        case SWL: {
            u32 a = rs + imm, sh = (a & 3) * 8;
            u32 w = load<u32>(a & ~3u);
            store<u32>(a & ~3u, (w & ~(0xFFFFFFFFu >> (24 - sh))) | rt >> (24 - sh));
            break;
        }
        case SWR: {
            u32 a = rs + imm, sh = (a & 3) * 8;
            u32 w = load<u32>(a & ~3u);
            store<u32>(a & ~3u, (w & ~(0xFFFFFFFFu << sh)) | rt << sh);
            break;
        }
        case MFC0:
            wt(cop0[d.rd]);
            break;
        case MTC0:
            cop0[d.rd] = rt;
            break;
        case RFE:
            break;
        case MFC2:
            wt(gte.read_data(d.rd));
            break;
        case CFC2:
            wt(gte.read_control(d.rd));
            break;
        case MTC2:
            gte.write_data(d.rd, rt);
            break;
        case CTC2:
            gte.write_control(d.rd, rt);
            break;
        case COP2:
            gte.execute(imm);
            break;
        case LWC2:
            gte.write_data(d.rt, load<u32>(rs + imm));
            break;
        case SWC2:
            store<u32>(rs + imm, gte.read_data(d.rt));
            break;
        default:
            fault("illegal instruction at", fault_pc);
    }
    r[0] = 0;
}

void Cpu::exec_delay(u32 pc) {
    fault_pc = pc;
    ++icount;
    const Decoded& d = fetch(pc);
    if (d.op == kLoadHazard || d.op == kHook) {
        Decoded plain = decode(pc, false);
        exec_simple(plain);
        return;
    }
    exec_simple(d);
}

void Cpu::run() {
    u32 at = pc;
    for (;;) {
        fault_pc = at;
        const Decoded* d = &fetch(at);
        Decoded plain;
    dispatch:
        ++icount;
        if (d->op >= kFirstSimple) [[likely]] {
            exec_simple(*d);
            at += 4;
            continue;
        }
        u32 target = 0;
        bool taken = false;
        u32 imm = static_cast<u32>(d->imm);
        s32 rs = static_cast<s32>(r[d->rs]);
        switch (d->op) {
            case J:
                target = imm;
                taken = true;
                break;
            case JAL:
                r[RA] = at + 8;
                target = imm;
                taken = true;
                break;
            case JR:
                target = r[d->rs];
                taken = true;
                break;
            case JALR:
                target = r[d->rs];
                r[d->rd] = at + 8;
                r[0] = 0;
                taken = true;
                break;
            case BEQ:
                taken = r[d->rs] == r[d->rt];
                target = at + 4 + imm;
                break;
            case BNE:
                taken = r[d->rs] != r[d->rt];
                target = at + 4 + imm;
                break;
            case BLEZ:
                taken = rs <= 0;
                target = at + 4 + imm;
                break;
            case BGTZ:
                taken = rs > 0;
                target = at + 4 + imm;
                break;
            case BLTZ:
                taken = rs < 0;
                target = at + 4 + imm;
                break;
            case BGEZ:
                taken = rs >= 0;
                target = at + 4 + imm;
                break;
            case BLTZAL:
                taken = rs < 0;
                r[RA] = at + 8;
                target = at + 4 + imm;
                break;
            case BGEZAL:
                taken = rs >= 0;
                r[RA] = at + 8;
                target = at + 4 + imm;
                break;
            case SYSCALL:
                host_.syscall(at);
                at += 4;
                continue;
            case BREAK:
                fault(imm == 7 ? "division by zero at" : imm == 6 ? "division overflow at" : "break at", at);
            case kExit:
                pc = at;
                return;
            case kHook: {
                pc = at;
                bool replaced = host_.hook(at);
                if (stop) {
                    icount--;  // this instruction is executed when the machine goes on
                    return;
                }
                if (pc != at) {  // the hook redirected the program
                    at = pc;
                    continue;
                }
                if (replaced) {
                    at = r[RA];
                    if (icount >= next_event) {
                        pc = at;
                        host_.event();
                        at = pc;
                    }
                    continue;
                }
                plain = decode(at);
                d = &plain;
                goto dispatch;
            }
            case kLoadHazard: {
                Decoded ld = decode(at, false);
                u32 old = r[ld.rt];
                exec_simple(ld);
                u32 loaded = r[ld.rt];
                r[ld.rt] = old;
                at += 4;
                fault_pc = at;
                Decoded next = decode(at, false);
                if (is_branch(next)) {
                    // Only the condition or the target sees the old value; no compiler output here has calls in this
                    // place, so evaluating the plain branch with a temporary register file is enough.
                    ++icount;
                    s32 a = static_cast<s32>(r[next.rs]);
                    u32 b = r[next.rt];
                    u32 t = at + 4 + static_cast<u32>(next.imm);
                    bool c = true;
                    switch (next.op) {
                        case BEQ:
                            c = static_cast<u32>(a) == b;
                            break;
                        case BNE:
                            c = static_cast<u32>(a) != b;
                            break;
                        case BLEZ:
                            c = a <= 0;
                            break;
                        case BGTZ:
                            c = a > 0;
                            break;
                        case BLTZ:
                            c = a < 0;
                            break;
                        case BGEZ:
                            c = a >= 0;
                            break;
                        case JR:
                            t = static_cast<u32>(a);
                            break;
                        default:
                            fault("unsupported load delay at", at);
                    }
                    r[ld.rt] = loaded;
                    exec_delay(at + 4);
                    at = c ? t : at + 8;
                } else {
                    ++icount;
                    exec_simple(next);
                    if (writes(next) != ld.rt) r[ld.rt] = loaded;
                    at += 4;
                }
                continue;
            }
            default:
                fault("illegal instruction at", at);
        }
        exec_delay(at + 4);
        if (!taken) {
            at += 8;
            continue;
        }
        at = target;
        if (icount >= next_event) [[unlikely]] {
            pc = at;
            host_.event();
            at = pc;
            if (stop) return;
        }
    }
}

}  // namespace oracle
