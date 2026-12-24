// The sandbox of the script state: what scripts can reach, the limits, the errors, and layered files.
#include "framework/sh_test.h"

#include "engine/mods/mods.h"
#include "engine/script/hook_binding.h"
#include "engine/script/script_state.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using sh::script::Options;
using sh::script::State;
using sh::script::Value;

namespace {

struct Logged {
    std::vector<std::string> lines;
    Options options() {
        Options o;
        o.log = [this](int, const std::string& text) { lines.push_back(text); };
        return o;
    }
};

}  // namespace

SH_TEST(script_calls_and_values) {
    State lua;
    SH_CHECK(static_cast<bool>(lua.run("function f(a, b, c) if c then return a .. b end return nil end", "t.lua")));
    Value out;
    SH_CHECK(lua.has("f") && !lua.has("g"));
    SH_CHECK(lua.call("f", {std::string("x"), std::int64_t{7}, true}, &out));
    SH_CHECK(out == Value(std::string("x7")));
    SH_CHECK(lua.call("f", {1.5, 2.0, false}, &out) && out == Value());
    lua.set_global("answer", std::int64_t{42});
    SH_CHECK(lua.global("answer") == Value(std::int64_t{42}));
    std::string text;
    SH_CHECK(lua.snippet("answer + 1", text) && text == "43");
    SH_CHECK(lua.snippet("print('a', 1) answer = 5", text) && text == "a\t1\n");
    SH_CHECK(!lua.snippet("answer +", text) && !text.empty());
}

SH_TEST(script_sandbox_has_no_way_out) {
    State lua;
    for (const char* name : {"io", "os", "package", "require", "debug", "load", "loadfile", "dofile", "coroutine",
                             "collectgarbage", "math.random", "string.dump"}) {
        std::string text;
        SH_CHECK(lua.snippet(name, text) && text == "nil");
    }
    SH_CHECK(!lua.run("\x1bLua", "bytecode"));
}

SH_TEST(script_limits_end_in_errors) {
    Logged log;
    Options options = log.options();
    options.memory_limit = 4u << 20;
    options.instruction_budget = 200'000;
    State lua(options);
    SH_CHECK(static_cast<bool>(lua.run("function spin() while true do end end\n"
                                       "function eat() local t = {} for i = 1, 1e9 do t[i] = ('x'):rep(1000) .. i end end\n"
                                       "function guarded() pcall(spin) return 1 end\n"
                                       "function fine() return 1 end", "t.lua")));
    SH_CHECK(!lua.call("spin"));
    SH_CHECK(lua.last_error().find("too long") != std::string::npos);
    SH_CHECK(!lua.call("eat"));
    SH_CHECK(lua.memory() <= options.memory_limit);
    SH_CHECK(lua.call("fine"));  // the state goes on working
}

SH_TEST(script_errors_are_logged_once) {
    Logged log;
    State lua(log.options());
    SH_CHECK(static_cast<bool>(lua.run("function bad() error('broken') end", "t.lua")));
    for (int i = 0; i < 50; ++i) SH_CHECK(!lua.call("bad"));
    SH_CHECK(lua.errors() == 50);
    SH_CHECK(log.lines.size() == 1);
    SH_CHECK(log.lines[0].find("t.lua:1: broken") != std::string::npos);
}

SH_TEST(script_functions_of_the_program) {
    State lua;
    int total = 0;
    const luaL_Reg functions[] = {{"add",
                                   [](lua_State* L) {
                                       *static_cast<int*>(lua_touserdata(L, lua_upvalueindex(1))) +=
                                           static_cast<int>(luaL_checkinteger(L, 1));
                                       return 0;
                                   }},
                                  {nullptr, nullptr}};
    lua.add_functions("game", functions, &total);
    SH_CHECK(static_cast<bool>(lua.run("game.add(3) game.add(4)", "t.lua")));
    SH_CHECK(total == 7);
    SH_CHECK(!lua.run("game.add('x')", "t.lua"));
}

SH_TEST(script_table_order_is_the_same_in_every_state) {
    const char* code = "local t = {} for i = 1, 50 do t['key' .. i * 7] = i end\n"
                       "local s = '' for k in pairs(t) do s = s .. k .. ',' end order = s";
    State a, b;
    SH_CHECK(static_cast<bool>(a.run(code, "t")) && static_cast<bool>(b.run(code, "t")));
    SH_CHECK(a.global("order") == b.global("order"));
}

SH_TEST(script_layers_extend_and_stay_apart) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "blasto_script_layers";
    fs::create_directories(dir);
    const auto write = [&dir](const char* name, const char* text) {
        std::ofstream(dir / name) << text;
        return dir / name;
    };
    sh::mods::LuaLayers layers;
    layers.base = write("base.lua", "secret = 1\nfunction greet(name) return 'hello ' .. name end\nfunction plain() return secret end");
    sh::mods::ModInfo one, two, three;
    one.id = "one", two.id = "two", three.id = "three";
    layers.extensions = {{one, write("one.lua", "secret = 2\nextend('greet', function(base, n) return base(n) .. '!' end)")},
                         {three, write("three.lua", "error('no good')")},
                         {two, write("two.lua", "extend('greet', function(base, n) return mod.id .. ': ' .. base(n) end)\n"
                                                "function added() return secret end")}};
    Logged log;
    State lua(log.options());
    const auto ran = lua.run_layers(layers, "scripts/t.lua");
    SH_CHECK(static_cast<bool>(ran) && ran.value());
    Value out;
    SH_CHECK(lua.call("greet", {std::string("you")}, &out) && out == Value(std::string("two: hello you!")));
    SH_CHECK(lua.call("plain", {}, &out) && out == Value(std::int64_t{1}));  // a mod's globals are its own
    SH_CHECK(lua.call("added", {}, &out) && out == Value(std::int64_t{1}));
    SH_CHECK(log.lines.size() == 1 && log.lines[0].find("three") != std::string::npos);
    fs::remove_all(dir);
}

SH_TEST(script_handlers_change_and_cancel_events) {
    sh::hooks::Bus bus;
    State lua;
    {
        sh::script::HookBinding binding(lua, bus);
        SH_CHECK(static_cast<bool>(lua.run("t = hooks.on('hurt', function(e) e.damage = e.damage // 2 e.who = 'x' end, {priority = 2})\n"
                                           "hooks.on('hurt', function(e) if e.damage < 3 then return false end end)", "t.lua")));
        const auto emit = [&bus](std::int64_t damage) {
            sh::hooks::Event e("hurt", true);
            e.set("damage", damage).set("who", std::string("blasto"), true);
            bus.emit(e);
            return e;
        };
        const auto big = emit(10), small = emit(4);
        SH_CHECK(big.get_int("damage") == 5 && !big.cancelled() && big.get_string("who") == "blasto");
        SH_CHECK(small.cancelled());
        SH_CHECK(static_cast<bool>(lua.run("hooks.off(t)", "t.lua")));
        SH_CHECK(emit(10).get_int("damage") == 10);
    }
    SH_CHECK(!bus.has("hurt"));
}
