#include "hle.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <utility>

namespace oracle {
namespace {

constexpr u32 kSwCard = 0xF4000001, kHwCard = 0xF0000011, kTimeout = 0x0100;

int bcd(int v) { return (v >> 4) * 10 + (v & 15); }
u32 to_bcd(u32 v) { return v / 10 << 4 | v % 10; }

}  // namespace

// ---- BIOS -----------------------------------------------------------------------------------------------------------

void Machine::deliver_event(u32 cls, u32 spec) {
    for (Event& e : kernel_.events) {
        if (!e.used || !e.enabled || e.cls != cls || e.spec != spec) continue;
        if (e.mode == 0x1000 && e.func) {
            irq(e.func, {});
        } else {
            e.ready = 1;
        }
    }
}

bool Hle::bios(Machine& m, u32 table) {
    auto& k = m.kernel_;
    u32 fn = m.cpu.r[T1] & 0xFF;
    u32 a0 = m.arg(0), a1 = m.arg(1), a2 = m.arg(2), a3 = m.arg(3);
    auto event = [&](u32 id) -> Machine::Event* {
        u32 i = id & 0xFFFF;
        return id >> 16 == 0xF100 && i < std::size(k.events) && k.events[i].used ? &k.events[i] : nullptr;
    };
    m.set_result(0);
    if (table == 0xB0) {
        switch (fn) {
            case 0x07:
                m.deliver_event(a0, a1);
                return true;
            case 0x08:
                for (u32 i = 0; i < std::size(k.events); i++) {
                    if (k.events[i].used) continue;
                    k.events[i] = {1, 0, 0, a0, a1, a2, a3};
                    m.set_result(0xF1000000 | i);
                    return true;
                }
                m.set_result(~0u);
                return true;
            case 0x09:
                if (auto* e = event(a0)) *e = {};
                m.set_result(1);
                return true;
            case 0x0A: {
                auto* e = event(a0);
                if (!e) return true;
                for (int i = 0; !e->ready; i++) {
                    u8 enabled = std::exchange(k.irq_enabled, u8{1});
                    m.process_due(true);
                    k.irq_enabled = enabled;
                    if (!e->ready && i >= 1) m.vblank();
                    if (i > 600) throw Trap(m.describe_fault("WaitEvent never ends, called from", m.cpu.r[RA]));
                }
                e->ready = 0;
                m.set_result(1);
                return true;
            }
            case 0x0B:
                if (auto* e = event(a0); e && e->ready) {
                    e->ready = 0;
                    m.set_result(1);
                }
                return true;
            case 0x0C:
                if (auto* e = event(a0)) e->enabled = 1;
                m.set_result(1);
                return true;
            case 0x0D:
                if (auto* e = event(a0)) e->enabled = 0;
                m.set_result(1);
                return true;
            case 0x32:
                m.log("open " + m.string_at(a0));
                m.set_result(~0u);
                return true;
            case 0x34:
            case 0x35:
            case 0x36:
                m.set_result(~0u);
                return true;
            case 0x3D:
                return true;
            case 0x3F:
                m.log("puts: " + m.string_at(a0));
                return true;
            case 0x4E:
            case 0x4F:
                m.deliver_event(kHwCard, kTimeout);
                m.set_result(1);
                return true;
            case 0x56:
            case 0x57:
                m.set_result(0x80000A00);
                return true;  // the kernel's tables, only patched by the library
            default:
                return true;  // pads, card start and stop, directory: nothing there
        }
    }
    if (table == 0xA0) {
        switch (fn) {
            case 0x06:
            case 0x3A:
                throw Trap(m.describe_fault("exit() called from", m.cpu.r[RA]));
            case 0x43: {  // Exec(struct EXEC*, argc, argv)
                u32 pc = m.r32(a0), gp = m.r32(a0 + 4), text = m.r32(a0 + 8), size = m.r32(a0 + 12);
                u32 stack = m.r32(a0 + 0x20) + m.r32(a0 + 0x24);
                for (size_t i = 0; i < m.exes_.size(); i++) {
                    const auto& e = m.exes_[i];
                    if (e.pc != pc || e.text != text || e.size != size) continue;
                    // SCUS_944.12 and BOOTUP.EXE have the same shape: tell them apart by the first differing word.
                    if (std::memcmp(&m.cpu.ram[text & (kRamSize - 1)], &e.bytes[0x800],
                                    std::min<size_t>(size, 0x4000)) != 0)
                        continue;
                    m.log("Exec " + e.name);
                    m.install(i);
                    k.vsync_cb[4] = 0;
                    k.irq_enabled = 1;
                    m.cpu.r[GP] = gp;
                    if (stack) m.cpu.r[SP] = m.cpu.r[FP] = stack;
                    m.cpu.r[A0] = a1;
                    m.cpu.r[A1] = a2;
                    m.cpu.pc = pc;
                    return true;
                }
                throw Trap(m.describe_fault(std::format("Exec of an unknown program {:08X}", pc), m.cpu.r[RA]));
            }
            case 0xAB:
            case 0xAC:
                m.deliver_event(kSwCard, kTimeout);
                m.set_result(1);
                return true;
            default:
                return true;
        }
    }
    return true;
}

// ---- Pads
// ------------------------------------------------------------------------------------------------------------

void Machine::fill_pads() {
    if (!kernel_.pad_started) return;
    PadInput in = current_input();
    bool analog = config.analog_pad;
    for (int port = 0; port < 2; port++) {
        u32 a = kernel_.pad_buf[port];
        if (!a) continue;
        if (port == 1) {
            w8(a, 0xFF);  // nothing connected
            continue;
        }
        w8(a, 0);
        w8(a + 1, analog ? 0x73 : 0x41);
        w8(a + 2, static_cast<u8>(~in.buttons >> 8));
        w8(a + 3, static_cast<u8>(~in.buttons));
        if (analog && kernel_.pad_len[port] >= 8) {
            w8(a + 4, in.rx);
            w8(a + 5, in.ry);
            w8(a + 6, in.lx);
            w8(a + 7, in.ly);
        }
    }
}

// ---- Streaming ------------------------------------------------------------------------------------------------------

// One vertical blank of a running read with a ready callback (XA speech): double speed is 2.5 sectors.
void Machine::cd_stream() {
    auto& cd = kernel_.cd;
    if (!cd.reading || !cd.ready_cb || cd.read_pending) {
        cd.budget = 0;
        return;
    }
    cd.budget += cd.mode & 0x80 ? 5 : 3;
    while (cd.budget >= 2 && cd.reading && cd.ready_cb) {
        cd.budget -= 2;
        cd.sector_lba = cd.next_lba++;
        if (!disc.read_raw(cd.sector_lba, cd.sector)) {
            cd.reading = 0;
            return;
        }
        u8 file = cd.sector[16], channel = cd.sector[17], submode = cd.sector[18];
        bool audio_sector = (submode & 0x44) == 0x44;
        bool match = !(cd.mode & 8) || (file == cd.file && channel == cd.channel);
        if ((cd.mode & 0x40) && audio_sector) {
            if (match && !cd.xa_playing) {
                cd.xa_playing = 1;
                sound_events.push_back({1, 0, 0, 0, 0, cd.sector_lba, file, channel});
            }
            continue;  // played or skipped by the drive, the program never sees it
        }
        w8(kResultArea, 0x22);
        irq(cd.ready_cb, {1, kResultArea});
    }
}

// ---- Library --------------------------------------------------------------------------------------------------------

void Hle::install(const std::map<std::string, u32>& names, std::unordered_map<u32, Handler>& out) {
    auto on = [&](const char* name, Handler h) {
        if (auto it = names.find(name); it != names.end()) out[it->second & (kRamSize - 1)] = std::move(h);
    };
    auto constant = [&](std::initializer_list<const char*> list, u32 value) {
        for (const char* n : list) {
            on(n, [value](Machine& mm) {
                mm.set_result(value);
                return true;
            });
        }
    };
    for (u32 table : {0xA0u, 0xB0u, 0xC0u}) out[table] = [table](Machine& mm) { return bios(mm, table); };

    // Kernel patches, delays, pads, memory card.
    constant({"_patch_gte",          "_patch_pad",    "_patch_card",       "_patch_card2",
              "_copy_memcard_patch", "_ExitCard",     "_remove_ChgclrPAD", "_SendPAD",
              "_send_pad",           "_spu_Fw1ts",    "InitHeap",          "_96_init",
              "_96_remove",          "_bu_init",      "FlushCache",        "StopCARD",
              "_new_card",           "SetGraphDebug", "SetGraphQueue",     "DrawSyncCallback",
              "CdSetDebug",          "CdFlush"},
             0);
    constant({"InitCARD", "StartCARD"}, 1);
    on("InitPAD", [](Machine& mm) {
        for (int i = 0; i < 2; i++) {
            mm.kernel_.pad_buf[i] = mm.arg(i * 2);
            mm.kernel_.pad_len[i] = mm.arg(i * 2 + 1);
        }
        mm.set_result(1);
        return true;
    });
    on("StartPAD", [](Machine& mm) {
        mm.kernel_.pad_started = 1;
        mm.fill_pads();
        mm.set_result(1);
        return true;
    });
    on("StopPAD", [](Machine& mm) {
        mm.kernel_.pad_started = 0;
        return true;
    });
    on("printf", [](Machine& mm) {
        // Only the common conversions: this is for the log.
        std::string f = mm.string_at(mm.arg(0)), s;
        int n = 1;
        for (size_t i = 0; i < f.size(); i++) {
            if (f[i] != '%') {
                s += f[i];
                continue;
            }
            while (i + 1 < f.size() && std::strchr("0123456789.-l", f[i + 1])) i++;
            if (++i >= f.size()) break;
            switch (f[i]) {
                case 's':
                    s += mm.string_at(mm.arg(n++));
                    break;
                case 'd':
                    s += std::to_string(static_cast<s32>(mm.arg(n++)));
                    break;
                case 'x':
                case 'X':
                case 'p':
                    s += std::format("{:x}", mm.arg(n++));
                    break;
                case 'c':
                    s += static_cast<char>(mm.arg(n++));
                    break;
                default:
                    s += f[i];
                    break;
            }
        }
        while (!s.empty() && s.back() == '\n') s.pop_back();
        mm.log("printf: " + s);
        mm.set_result(0);
        return true;
    });

    // Root counters.
    on("SetRCnt", [](Machine& mm) {
        u32 i = mm.arg(0) & 3;
        auto& c = mm.kernel_.counter[i];
        c.target = static_cast<u16>(mm.arg(1));
        c.mode = static_cast<u16>(mm.arg(2));
        c.running = (c.mode & 0x1000) != 0;
        mm.set_result(1);
        return true;
    });
    on("StartRCnt", [](Machine& mm) {
        mm.kernel_.counter[mm.arg(0) & 3].running = 1;
        mm.set_result(1);
        return true;
    });
    on("StopRCnt", [](Machine& mm) {
        mm.kernel_.counter[mm.arg(0) & 3].running = 0;
        mm.set_result(1);
        return true;
    });
    on("ResetRCnt", [](Machine& mm) {
        mm.set_result(1);
        return true;
    });
    on("GetRCnt", [](Machine& mm) {
        mm.set_result(static_cast<u32>(mm.cpu.icount / 4) & 0xFFFF);
        return true;
    });

    // Interrupts and vertical blank.
    on("ResetCallback", [](Machine& mm) {
        auto& k = mm.kernel_;
        if (!k.callbacks_ready) {
            std::fill(std::begin(k.vsync_cb), std::end(k.vsync_cb), 0u);
            std::fill(std::begin(k.irq_cb), std::end(k.irq_cb), 0u);
            std::fill(std::begin(k.dma_cb), std::end(k.dma_cb), 0u);
            k.callbacks_ready = 1;
        }
        mm.set_result(0);
        return true;
    });
    on("StopCallback", [](Machine& mm) {
        auto& k = mm.kernel_;
        std::fill(std::begin(k.vsync_cb), std::end(k.vsync_cb), 0u);
        std::fill(std::begin(k.irq_cb), std::end(k.irq_cb), 0u);
        std::fill(std::begin(k.dma_cb), std::end(k.dma_cb), 0u);
        k.callbacks_ready = 0;
        return true;
    });
    constant({"RestartCallback", "CheckCallback"}, 0);
    on("CheckCallback", [](Machine& mm) {
        mm.set_result(mm.kernel_.in_irq != 0);
        return true;
    });
    auto swap_callback = [](Machine& mm, u32& slot, u32 value) {
        mm.set_result(slot);
        slot = value;
        return true;
    };
    on("VSyncCallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.vsync_cb[4], mm.arg(0)); });
    on("VSyncCallbacks", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.vsync_cb[mm.arg(0) & 7], mm.arg(1)); });
    on("InterruptCallback",
       [=](Machine& mm) { return swap_callback(mm, mm.kernel_.irq_cb[mm.arg(0) & 15], mm.arg(1)); });
    on("DMACallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.dma_cb[mm.arg(0) & 7], mm.arg(1)); });
    constant({"GetIntrMask", "SetIntrMask"}, 0x7FF);
    on("VSync", [](Machine& mm) {
        auto& k = mm.kernel_;
        s32 mode = static_cast<s32>(mm.arg(0));
        u32 lines = static_cast<u32>(std::min<u64>((mm.cpu.icount - k.last_vsync_icount) / 1100, 0xFFFF));
        if (mode < 0) {
            mm.set_result(k.vblanks);
            return true;
        }
        if (mode == 1) {
            mm.set_result(lines);
            return true;
        }
        mm.nested_tick();
        if (mm.cpu.stop) return true;  // this call is made again when the machine goes on
        u32 target = mode == 0 ? k.vblanks + 1 : std::max(k.last_vsync + static_cast<u32>(mode), k.vblanks + 1);
        if (mm.kernel_.irq_enabled && !k.in_irq) mm.process_due(true);
        while (k.vblanks < target) mm.vblank();
        k.last_vsync = k.vblanks;
        k.last_vsync_icount = mm.cpu.icount;
        mm.schedule();
        mm.set_result(lines);
        return true;
    });

    // Graphics.
    on("ResetGraph", [](Machine& mm) {
        // SetDrawArea and SetDrawEnv clamp to the size in the library's environment; PutDrawEnv has its address.
        auto it = mm.program().by_name.find("PutDrawEnv");
        if (it != mm.program().by_name.end()) {
            for (u32 a = it->second; a < it->second + 0x40; a += 4) {
                u32 hi = mm.r32(a), lo = mm.r32(a + 4);
                if (hi >> 16 != 0x3C12 || lo >> 16 != 0x2652) continue;  // lui s2 / addiu s2: &level
                u32 env = (hi << 16) + static_cast<u32>(static_cast<s16>(lo)) - 2;
                mm.w8(env, 0);
                mm.w8(env + 1, 0);
                mm.w8(env + 2, 0);
                mm.w8(env + 3, 0);
                mm.w16(env + 4, 1024);
                mm.w16(env + 6, 512);
            }
        }
        if ((mm.arg(0) & 7) != 1) mm.gpu.s = {};
        mm.set_result(0);
        return true;
    });
    on("SetDispMask", [](Machine& mm) {
        mm.kernel_.display_on = mm.arg(0) != 0;
        return true;
    });
    constant({"DrawSync"}, 0);
    auto rect = [](Machine& mm, u32 a) { return Rect{mm.rs16(a), mm.rs16(a + 2), mm.rs16(a + 4), mm.rs16(a + 6)}; };
    for (const char* n : {"ClearImage", "ClearImage2"}) {
        on(n, [=](Machine& mm) {
            mm.gpu.fill(rect(mm, mm.arg(0)), (mm.arg(1) & 255) | (mm.arg(2) & 255) << 8 | (mm.arg(3) & 255) << 16);
            mm.set_result(0);
            return true;
        });
    }
    for (const char* n : {"LoadImage", "LoadImage2"}) {
        on(n, [=](Machine& mm) {
            Rect r = rect(mm, mm.arg(0));
            if (r.w > 0 && r.h > 0) {
                std::vector<u16> pixels(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
                mm.read_block(mm.arg(1), pixels.data(), pixels.size() * 2);
                mm.gpu.upload(r, pixels.data());
            }
            mm.set_result(0);
            return true;
        });
    }
    for (const char* n : {"StoreImage", "StoreImage2"}) {
        on(n, [=](Machine& mm) {
            Rect r = rect(mm, mm.arg(0));
            if (r.w > 0 && r.h > 0) {
                std::vector<u16> pixels(static_cast<size_t>(r.w) * static_cast<size_t>(r.h));
                mm.gpu.download(r, pixels.data());
                mm.write_block(mm.arg(1), pixels.data(), pixels.size() * 2);
            }
            mm.set_result(0);
            return true;
        });
    }
    for (const char* n : {"MoveImage", "MoveImage2"}) {
        on(n, [=](Machine& mm) {
            Rect r = rect(mm, mm.arg(0));
            if (r.w > 0 && r.h > 0) mm.gpu.move(r, static_cast<int>(mm.arg(1)), static_cast<int>(mm.arg(2)));
            mm.set_result(0);
            return true;
        });
    }
    on("ClearOTag", [](Machine& mm) {
        u32 ot = mm.arg(0), n = mm.arg(1);
        for (u32 i = 0; i + 1 < n; i++) mm.w32(ot + i * 4, (ot + i * 4 + 4) & 0xFFFFFF);
        if (n) mm.w32(ot + n * 4 - 4, 0xFFFFFF);
        mm.set_result(ot);
        return true;
    });
    on("ClearOTagR", [](Machine& mm) {
        u32 ot = mm.arg(0), n = mm.arg(1);
        for (u32 i = 1; i < n; i++) mm.w32(ot + i * 4, (ot + i * 4 - 4) & 0xFFFFFF);
        if (n) mm.w32(ot, 0xFFFFFF);
        mm.set_result(ot);
        return true;
    });
    auto draw = [](Machine& mm, u32 at, bool chain) {
        u32 words[256];
        for (int guard = 0; guard < 1'000'000; guard++) {
            u32 head = mm.r32(0x80000000 | (at & 0x1FFFFC));
            u32 n = head >> 24;
            if (n) {
                mm.read_block(0x80000000 | ((at + 4) & 0x1FFFFC), words, n * 4);
                mm.gpu.command(words, n);
            }
            if (!chain || (head & 0x800000)) return;
            at = head & 0xFFFFFF;
        }
        throw Trap(mm.describe_fault("endless ordering table drawn from", mm.cpu.r[RA]));
    };
    on("DrawPrim", [=](Machine& mm) {
        draw(mm, mm.arg(0), false);
        return true;
    });
    for (const char* n : {"DrawOTag", "DrawOTag2"}) {
        on(n, [=](Machine& mm) {
            draw(mm, mm.arg(0), true);
            return true;
        });
    }
    auto put_draw_env = [=](Machine& mm, u32 e) {
        Rect clip = rect(mm, e);
        auto clamp = [](int v, int hi) { return static_cast<u32>(std::clamp(v, 0, hi)); };
        u32 w[6];
        w[0] = 0xE3000000 | clamp(clip.x, 1023) | clamp(clip.y, 511) << 10;
        w[1] = 0xE4000000 | clamp(clip.x + clip.w - 1, 1023) | clamp(clip.y + clip.h - 1, 511) << 10;
        w[2] = 0xE5000000 | (mm.r16(e + 8) & 0x7FFu) | (mm.r16(e + 10) & 0x7FFu) << 11;
        w[3] =
            0xE1000000 | (mm.r16(e + 0x14) & 0x9FFu) | (mm.r8(e + 0x16) ? 0x200u : 0) | (mm.r8(e + 0x17) ? 0x400u : 0);
        Rect tw = rect(mm, e + 0xC);
        w[4] = 0xE2000000 | (static_cast<u32>(-tw.w & 0xFF) >> 3) | (static_cast<u32>(-tw.h & 0xFF) >> 3) << 5 |
               (static_cast<u32>(tw.x & 0xFF) >> 3) << 10 | (static_cast<u32>(tw.y & 0xFF) >> 3) << 15;
        w[5] = 0xE6000000;
        mm.gpu.command(w, 6);
        if (mm.r8(e + 0x18)) mm.gpu.fill(clip, mm.r8(e + 0x19) | mm.r8(e + 0x1A) << 8 | mm.r8(e + 0x1B) << 16);
        mm.kernel_.draw_area = clip;
        mm.set_result(e);
    };
    on("PutDrawEnv", [=](Machine& mm) {
        put_draw_env(mm, mm.arg(0));
        return true;
    });
    on("DrawOTagEnv", [=](Machine& mm) {
        put_draw_env(mm, mm.arg(1));
        draw(mm, mm.arg(0), true);
        return true;
    });
    on("PutDispEnv", [=](Machine& mm) {
        mm.kernel_.display = rect(mm, mm.arg(0));
        mm.kernel_.display_rgb24 = mm.r8(mm.arg(0) + 0x11);
        mm.set_result(mm.arg(0));
        return true;
    });

    // Disc.
    on("CdInit", [](Machine& mm) {
        mm.kernel_.cd = {};
        mm.set_result(1);
        return true;
    });
    on("CdReset", [](Machine& mm) {
        mm.kernel_.cd.reading = 0;
        mm.set_result(1);
        return true;
    });
    on("CdStatus", [](Machine& mm) {
        mm.set_result(mm.kernel_.cd.reading ? 0x22 : 0x02);
        return true;
    });
    on("CdMode", [](Machine& mm) {
        mm.set_result(mm.kernel_.cd.mode);
        return true;
    });
    on("CdLastCom", [](Machine& mm) {
        mm.set_result(mm.kernel_.cd.last_command);
        return true;
    });
    on("CdSyncCallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.cd.sync_cb, mm.arg(0)); });
    on("CdReadyCallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.cd.ready_cb, mm.arg(0)); });
    on("CdReadCallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.cd.read_cb, mm.arg(0)); });
    on("CdDataCallback", [=](Machine& mm) { return swap_callback(mm, mm.kernel_.cd.data_cb, mm.arg(0)); });
    constant({"CdMix"}, 1);
    constant({"CdDataSync"}, 0);
    auto control = [](Machine& mm, u32 com, u32 param, u32 result) {
        auto& cd = mm.kernel_.cd;
        com &= 0xFF;
        cd.last_command = static_cast<u8>(com);
        u8 status[8] = {static_cast<u8>(cd.reading ? 0x22 : 0x02)};
        auto set_position = [&] {
            if (param)
                cd.lba = static_cast<u32>((bcd(mm.r8(param)) * 60 + bcd(mm.r8(param + 1))) * 75 +
                                          bcd(mm.r8(param + 2)) - 150);
        };
        auto stop = [&] {
            if (cd.xa_playing) mm.sound_events.push_back({2, 0, 0, 0, 0, cd.next_lba, 0, 0});
            cd.reading = cd.sector_ready = cd.xa_playing = 0;
            cd.budget = 0;
        };
        switch (com) {
            case 0x02:
                set_position();
                break;
            case 0x06:  // ReadN
            case 0x1B:  // ReadS
                set_position();
                stop();
                cd.reading = 1;
                cd.next_lba = cd.lba;
                break;
            case 0x08:
            case 0x09:
            case 0x0A:
                stop();
                break;
            case 0x0D:
                if (param) {
                    cd.file = mm.r8(param);
                    cd.channel = mm.r8(param + 1);
                }
                break;
            case 0x0E:
                if (param) cd.mode = mm.r8(param);
                break;
            case 0x10:  // GetlocL: header and subheader of the sector read last
                std::memcpy(status, cd.sector + 12, 8);
                break;
            case 0x11: {  // GetlocP
                u32 a = cd.next_lba + 150;
                u8 m = static_cast<u8>(to_bcd(a / 4500)), s = static_cast<u8>(to_bcd(a / 75 % 60)),
                   f = static_cast<u8>(to_bcd(a % 75));
                u8 p[8] = {1, 1, m, s, f, m, s, f};
                std::memcpy(status, p, 8);
                break;
            }
            case 0x15:
            case 0x16:
                set_position();
                break;
            default:
                break;
        }
        if (result) mm.write_block(result, status, com == 0x10 || com == 0x11 ? 8 : 1);
        if (cd.sync_cb) {
            cd.sync_pending = 1;
            cd.sync_result = 2;
            cd.sync_due = mm.cpu.icount + 300;
            mm.cpu.next_event = std::min(mm.cpu.next_event, cd.sync_due);
        }
        mm.set_result(1);
        return true;
    };
    for (const char* n : {"CdControl", "CdControlB"}) {
        on(n, [=](Machine& mm) { return control(mm, mm.arg(0), mm.arg(1), mm.arg(2)); });
    }
    on("CdControlF", [=](Machine& mm) { return control(mm, mm.arg(0), mm.arg(1), 0); });
    on("CdSync", [](Machine& mm) {
        auto& k = mm.kernel_;
        if (mm.arg(0) == 0 && k.cd.sync_pending && !k.in_irq && k.irq_enabled) mm.process_due(true);
        if (mm.arg(1)) mm.w8(mm.arg(1), k.cd.reading ? 0x22 : 0x02);
        mm.set_result(k.cd.sync_pending ? 0 : 2);
        return true;
    });
    on("CdReady", [](Machine& mm) {
        auto& cd = mm.kernel_.cd;
        u32 result = 0;
        if (cd.reading && !cd.sector_ready) {
            cd.sector_lba = cd.next_lba++;
            if (mm.disc.read_raw(cd.sector_lba, cd.sector)) {
                cd.sector_ready = 1;
                result = 1;
            } else {
                cd.reading = 0;
                result = 5;
            }
        } else if (cd.reading) {
            result = 1;
        }
        if (mm.arg(1)) mm.w8(mm.arg(1), cd.reading ? 0x22 : 0x02);
        mm.set_result(result);
        return true;
    });
    for (const char* n : {"CdGetSector", "CdGetSector2"}) {
        on(n, [](Machine& mm) {
            auto& cd = mm.kernel_.cd;
            u32 from = (cd.mode & 0x30) == 0x20 ? 12 : (cd.mode & 0x30) == 0x10 ? 16 : 24;
            u32 bytes = std::min(mm.arg(1) * 4, Disc::kRawSector - from);
            mm.write_block(mm.arg(0), cd.sector + from, bytes);
            cd.sector_ready = 0;
            mm.set_result(1);
            return true;
        });
    }
    on("CdRead", [](Machine& mm) {
        auto& cd = mm.kernel_.cd;
        cd.read_sectors = mm.arg(0);
        cd.read_dst = mm.arg(1);
        cd.mode = static_cast<u8>(mm.arg(2));
        cd.read_lba = cd.lba;
        cd.lba += cd.read_sectors;
        cd.read_pending = 1;
        cd.reading = 1;
        cd.read_due = mm.cpu.icount + 1000;
        mm.cpu.next_event = std::min(mm.cpu.next_event, cd.read_due);
        mm.set_result(1);
        return true;
    });
    on("CdReadSync", [](Machine& mm) {
        auto& k = mm.kernel_;
        if (mm.arg(0) == 0 && k.cd.read_pending) mm.process_due(true);
        mm.set_result(k.cd.read_pending ? k.cd.read_sectors : 0);
        return true;
    });
    on("CdReadBreak", [](Machine& mm) {
        mm.kernel_.cd.read_pending = mm.kernel_.cd.reading = 0;
        return true;
    });
    constant({"CdReadMode"}, 0);
    on("CdSearchFile", [](Machine& mm) {
        u32 fp = mm.arg(0);
        std::string name = mm.string_at(mm.arg(1));
        auto f = mm.disc.find(name);
        mm.log("CdSearchFile " + name + (f ? "" : " (not found)"));
        if (!f) {
            mm.set_result(0);
            return true;
        }
        u32 a = f->lba + 150;
        mm.w8(fp, to_bcd(a / 4500));
        mm.w8(fp + 1, to_bcd(a / 75 % 60));
        mm.w8(fp + 2, to_bcd(a % 75));
        mm.w8(fp + 3, 0);
        mm.w32(fp + 4, f->size);
        std::string base = name.substr(name.find_last_of('\\') + 1);
        for (u32 i = 0; i < 16; i++) mm.w8(fp + 8 + i, i < base.size() && i < 15 ? static_cast<u8>(base[i]) : 0);
        mm.set_result(fp);
        return true;
    });
}

}  // namespace oracle
