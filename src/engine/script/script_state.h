// A sandboxed Lua state for the game's scripts and the mods' ones.
//
//   script::State lua({.name = "level", .log = log});
//   lua.add_functions("world", kWorldFunctions);             luaL_Reg table; upvalue 1 is the pointer given
//   lua.run_layers(mods::lua_layers(...));                   the base file, then every mod's extension
//   if (lua.has("on_enter")) lua.call("on_enter", {id, 3});
//
// Sandbox: the base, table, string, math and utf8 libraries without load, dofile, require, collectgarbage and
// math.random (the game brings a random number generator of its own state); no files, no system, no coroutines, no
// bytecode. A call has an instruction budget and the state a memory limit; both end in a script error, never in a hang
// or a crash. The order of pairs() is the same in every run.
//
// Errors are logged with a traceback; a call that fails again with the same message is only counted, so a function that
// breaks every tick does not flood the log.
#pragma once

#include "formats/common/status.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct lua_State;
struct lua_Debug;
struct luaL_Reg;

namespace sh::mods {
struct LuaLayers;
}

namespace sh::script {

// A value to and from Lua. Tables and functions stay in Lua: use the raw state for them.
using Value = std::variant<std::monostate, bool, std::int64_t, double, std::string>;
void push(lua_State* L, const Value& value);
Value read(lua_State* L, int index);  // monostate for anything else

struct Options {
    std::string name = "script";                       // in log lines
    std::function<void(int level, const std::string& text)> log;  // level: 0 info, 1 warning, 2 error; unset: the log
    std::uint32_t instruction_budget = 5'000'000;      // of one call from C++
    std::size_t memory_limit = 64u << 20;
};

class State {
public:
    explicit State(Options options = {});
    ~State();
    State(const State&) = delete;
    State& operator=(const State&) = delete;

    bool valid() const { return L_ != nullptr; }
    lua_State* raw() { return L_; }
    const std::string& name() const { return options_.name; }
    // The state a C function was called from.
    static State* from(lua_State* L);

    // Puts C functions into the global table `table` (made when missing; "" = the globals). `context` is upvalue 1 of
    // each: static_cast<T*>(lua_touserdata(L, lua_upvalueindex(1))).
    void add_functions(std::string_view table, const luaL_Reg* functions, void* context = nullptr);
    void set_global(std::string_view name, const Value& value);
    Value global(std::string_view name);

    // Runs a text as the chunk `chunk_name` ("scripts/a01/door.lua") in the globals.
    Result<void> run(std::string_view code, const std::string& chunk_name);
    Result<void> run_file(const std::filesystem::path& file, const std::string& chunk_name = {});
    // A file in layers: the base in the globals, then every mod's copy in an environment of its own that reads through
    // to the globals. There `mod` names the mod and extend("f", function(base, ...) ... end) wraps the function f that
    // was there before (base may be nil). A failing extension is left out; a failing base is the result's error.
    // False: no layer has the file.
    Result<bool> run_layers(const mods::LuaLayers& layers, const std::string& chunk_name);

    // The function `name` as the scripts see it: the last extension that defines it, else the global.
    bool has(std::string_view name);
    bool call(std::string_view name, std::initializer_list<Value> arguments = {}, Value* result = nullptr);
    // With values this header has no type for: `push_arguments` pushes and returns their count, `take_results` finds
    // `results` values on the top of the stack.
    bool call_with(std::string_view name, const std::function<int(lua_State*)>& push_arguments, int results = 0,
                   const std::function<void(lua_State*)>& take_results = {});
    // The function on the stack under `arguments` arguments, with the budget and the error handling of call(); on success
    // `results` values are left. For functions kept in tables. Works from inside a C function of this state: the outer
    // call's budget goes on counting.
    bool call_stack(int arguments, int results, std::string_view what);

    // The console's `lua` line: an expression or statements; print() and the results come back as text.
    bool snippet(std::string_view code, std::string& output);

    // The mod whose file run_layers() is running now; "" for the game's own.
    const std::string& running_mod() const { return running_mod_; }

    std::size_t memory() const { return memory_; }
    std::uint64_t errors() const { return errors_; }
    const std::string& last_error() const { return last_error_; }
    void log(int level, const std::string& text) const;

private:
    struct Extension {
        std::string mod;
        int environment = 0;  // registry reference
    };
    static void* allocate(void* self, void* pointer, std::size_t old_size, std::size_t new_size);
    static void on_count(lua_State* L, lua_Debug* debug);
    void open_sandbox();
    bool push_function(std::string_view name);
    Result<void> load(std::string_view code, const std::string& chunk_name);
    int protected_call(int arguments, int results);
    void report(std::string_view what, const std::string& message);

    Options options_;
    lua_State* L_ = nullptr;
    std::size_t memory_ = 0;
    std::uint32_t instructions_ = 0;
    int depth_ = 0;
    std::vector<Extension> extensions_;
    std::string running_mod_;
    std::string printed_;
    bool capture_print_ = false;
    std::uint64_t errors_ = 0;
    std::string last_error_;
    std::map<std::string, std::uint64_t, std::less<>> repeats_;

    friend int print_function(lua_State* L);
    friend int extend_function(lua_State* L);
};

}  // namespace sh::script
