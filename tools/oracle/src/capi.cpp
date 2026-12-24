#include "capi.h"

#include <format>

#include <cstring>
#include <map>

#include "fields.h"
#include "oracle.h"

struct oracle_machine {
    oracle::Machine machine;
    std::map<int, std::vector<uint8_t>> marks;
    std::string text;
};

namespace {

thread_local std::string g_error;

template <typename F>
auto guard(F f, decltype(f()) failed) -> decltype(f()) {
    try {
        return f();
    } catch (const std::exception& e) {
        g_error = e.what();
        return failed;
    }
}

}  // namespace

extern "C" {

oracle_machine* oracle_create(const char* disc, int draw, int analog_pad, int verbose) {
    return guard(
        [&]() -> oracle_machine* {
            oracle::Config c;
            c.disc = disc;
            c.draw = draw;
            c.analog_pad = analog_pad;
            if (verbose) c.log = [](const std::string& s) { std::fprintf(stderr, "[oracle] %s\n", s.c_str()); };
            return new oracle_machine{oracle::Machine(c), {}, {}};
        },
        nullptr);
}

void oracle_destroy(oracle_machine* m) { delete m; }

const char* oracle_error(void) { return g_error.c_str(); }

int oracle_boot(oracle_machine* m, const char* exe) {
    return guard(
        [&] {
            m->machine.boot(exe);
            return 0;
        },
        -1);
}

int oracle_start_level(oracle_machine* m, int level, const char* exe) {
    return guard(
        [&] {
            m->machine.start_level(level, exe);
            return 0;
        },
        -1);
}

int oracle_level_id(const char* name) { return oracle::Machine::level_id(name); }

const char* oracle_level_name(int id) {
    const auto& n = oracle::Machine::level_names();
    return id >= 0 && static_cast<size_t>(id) < n.size() && !n[static_cast<size_t>(id)].empty()
               ? n[static_cast<size_t>(id)].c_str()
               : nullptr;
}

int oracle_run(oracle_machine* m, uint32_t ticks) {
    return guard([&] { return static_cast<int>(m->machine.run_ticks(ticks)); }, -1);
}

uint32_t oracle_ticks(oracle_machine* m) { return m->machine.ticks(); }

const char* oracle_exe(oracle_machine* m) { return m->machine.exe().c_str(); }

uint32_t oracle_game(oracle_machine* m) { return m->machine.game(); }

void oracle_input(oracle_machine* m, uint16_t buttons, int lx, int ly, int rx, int ry) {
    auto u = [](int v) { return static_cast<uint8_t>(v); };
    m->machine.set_input({buttons, u(lx), u(ly), u(rx), u(ry)});
}

int oracle_input_script(oracle_machine* m, const char* text) {
    return guard(
        [&] {
            m->machine.set_input_script(oracle::InputScript::parse(text));
            return 0;
        },
        -1);
}

int oracle_read(oracle_machine* m, uint32_t address, void* out, uint32_t size) {
    return guard(
        [&] {
            m->machine.read_block(address, out, size);
            return 0;
        },
        -1);
}

int oracle_write(oracle_machine* m, uint32_t address, const void* in, uint32_t size) {
    return guard(
        [&] {
            m->machine.write_block(address, in, size);
            return 0;
        },
        -1);
}

uint32_t oracle_alloc(oracle_machine* m, uint32_t size) {
    return guard([&] { return m->machine.scratch_alloc(size); }, 0u);
}

void oracle_alloc_reset(oracle_machine* m) { m->machine.scratch_reset(); }

int oracle_call(oracle_machine* m, uint32_t function, const uint32_t* args, int count, uint32_t* v0, uint32_t* v1) {
    return guard(
        [&] {
            uint32_t r = m->machine.call(function, std::span<const uint32_t>(args, static_cast<size_t>(count)));
            if (v0) *v0 = r;
            if (v1) *v1 = m->machine.last_v1();
            return 0;
        },
        -1);
}

int oracle_hook_add(oracle_machine* m, uint32_t address, oracle_hook hook, void* user) {
    return m->machine.on_call(address, [hook, user](oracle::Machine&) { return hook(user) != 0; });
}

void oracle_hook_remove(oracle_machine* m, int id) { m->machine.remove_hook(id); }

uint32_t oracle_arg(oracle_machine* m, int index) {
    return guard([&] { return m->machine.arg(index); }, 0u);
}

void oracle_result(oracle_machine* m, uint32_t v0) { m->machine.set_result(v0); }

void oracle_stop(oracle_machine* m) { m->machine.request_stop(); }

uint32_t* oracle_registers(oracle_machine* m) { return m->machine.cpu.r; }

uint32_t oracle_gte(oracle_machine* m, int control, int index) {
    auto i = static_cast<uint32_t>(index);
    return control ? m->machine.cpu.gte.read_control(i) : m->machine.cpu.gte.read_data(i);
}

void oracle_gte_set(oracle_machine* m, int control, int index, uint32_t value) {
    auto i = static_cast<uint32_t>(index);
    if (control) {
        m->machine.cpu.gte.write_control(i, value);
    } else {
        m->machine.cpu.gte.write_data(i, value);
    }
}

void oracle_gte_command(oracle_machine* m, uint32_t command) { m->machine.cpu.gte.execute(command); }

int oracle_save(oracle_machine* m, const char* path) {
    return guard(
        [&] {
            m->machine.save_file(path);
            return 0;
        },
        -1);
}

int oracle_load(oracle_machine* m, const char* path) {
    return guard(
        [&] {
            m->machine.load_file(path);
            return 0;
        },
        -1);
}

int oracle_mark(oracle_machine* m, int slot) {
    return guard(
        [&] {
            m->marks[slot] = m->machine.save();
            return 0;
        },
        -1);
}

int oracle_rewind(oracle_machine* m, int slot) {
    return guard(
        [&] {
            auto it = m->marks.find(slot);
            if (it == m->marks.end()) throw std::runtime_error("no snapshot in this slot");
            m->machine.restore(it->second);
            return 0;
        },
        -1);
}

uint32_t oracle_address(oracle_machine* m, const char* name) { return m->machine.address_of(name); }

uint32_t oracle_relocate(oracle_machine* m, uint32_t blasto_address) { return m->machine.relocate(blasto_address); }

const char* oracle_name(oracle_machine* m, uint32_t address) {
    m->text = m->machine.name_of(address);
    return m->text.c_str();
}

const char* oracle_backtrace(oracle_machine* m) {
    m->text = guard([&] { return m->machine.backtrace(m->machine.cpu.pc); }, std::string());
    return m->text.c_str();
}

const char* oracle_fields(oracle_machine* m, const char* structure, uint32_t address) {
    m->text = guard([&] { return "{" + oracle::fields_json(m->machine, structure, address) + "}"; }, std::string());
    return m->text.c_str();
}

const char* oracle_field_list(void) {
    static const std::string text = [] {
        std::string out = "[";
        for (const oracle::Field& f : oracle::all_fields()) {
            out += std::format("{}[\"{}\",\"{}\",{},{},{}]", out.size() > 1 ? "," : "", f.structure, f.name,
                               static_cast<int>(f.type), f.offset, f.count);
        }
        return out + "]";
    }();
    return text.c_str();
}

const char* oracle_trace(oracle_machine* m) {
    m->text = guard([&] { return m->machine.trace_line(); }, std::string());
    return m->text.c_str();
}

void oracle_trace_full(oracle_machine* m, int full) { m->machine.config.full_trace = full != 0; }

int oracle_picture(oracle_machine* m, const char* path, int displayed) {
    return guard(
        [&] {
            m->machine.save_picture(path, displayed != 0);
            return 0;
        },
        -1);
}

const uint16_t* oracle_vram(oracle_machine* m) { return m->machine.gpu.vram.data(); }

}  // extern "C"
