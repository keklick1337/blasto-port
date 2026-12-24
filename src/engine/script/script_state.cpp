#include "engine/script/script_state.h"

#include "engine/log/sh_log.h"
#include "engine/mods/mods.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <utility>

namespace sh::script {

namespace {

constexpr int kCountStep = 1000;

State*& owner_slot(lua_State* L) { return *static_cast<State**>(lua_getextraspace(L)); }

int traceback(lua_State* L) {
    const char* message = lua_tostring(L, 1);
    luaL_traceback(L, L, message ? message : "error object is not a string", 1);
    return 1;
}

std::string pop_text(lua_State* L) {
    std::size_t size = 0;
    const char* s = luaL_tolstring(L, -1, &size);
    std::string out(s, size);
    lua_pop(L, 2);
    return out;
}

std::string text_of(const std::filesystem::path& file, bool& ok) {
    std::ifstream in(file, std::ios::binary);
    ok = static_cast<bool>(in);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

}  // namespace

int print_function(lua_State* L) {
    State* s = State::from(L);
    std::string line;
    const int n = lua_gettop(L);
    for (int i = 1; i <= n; ++i) {
        std::size_t size = 0;
        const char* t = luaL_tolstring(L, i, &size);
        if (i > 1) line += '\t';
        line.append(t, size);
        lua_pop(L, 1);
    }
    if (s->capture_print_) s->printed_ += line + "\n";
    else s->log(0, line);
    return 0;
}

// extend(name, wrapper): defines `name` in the mod's environment as wrapper(base, ...), base being the function the
// layers below have. Upvalue 1: the environment.
int extend_function(lua_State* L) {
    const char* name = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    State* s = State::from(L);
    if (!s->push_function(name)) lua_pushnil(L);
    lua_insert(L, 2);  // name, base, wrapper
    lua_pushcclosure(L, [](lua_State* l) {
        const int n = lua_gettop(l);
        lua_pushvalue(l, lua_upvalueindex(2));
        lua_pushvalue(l, lua_upvalueindex(1));
        lua_rotate(l, 1, 2);
        lua_call(l, n + 1, LUA_MULTRET);
        return lua_gettop(l);
    }, 2);
    lua_setfield(L, lua_upvalueindex(1), name);
    return 0;
}

void push(lua_State* L, const Value& value) {
    struct Visitor {
        lua_State* L;
        void operator()(std::monostate) const { lua_pushnil(L); }
        void operator()(bool v) const { lua_pushboolean(L, v); }
        void operator()(std::int64_t v) const { lua_pushinteger(L, v); }
        void operator()(double v) const { lua_pushnumber(L, v); }
        void operator()(const std::string& v) const { lua_pushlstring(L, v.data(), v.size()); }
    };
    std::visit(Visitor{L}, value);
}

Value read(lua_State* L, int index) {
    switch (lua_type(L, index)) {
        case LUA_TBOOLEAN: return lua_toboolean(L, index) != 0;
        case LUA_TNUMBER:
            if (lua_isinteger(L, index)) return static_cast<std::int64_t>(lua_tointeger(L, index));
            return lua_tonumber(L, index);
        case LUA_TSTRING: {
            std::size_t size = 0;
            const char* s = lua_tolstring(L, index, &size);
            return std::string(s, size);
        }
        default: return std::monostate{};
    }
}

void* State::allocate(void* self, void* pointer, std::size_t old_size, std::size_t new_size) {
    State& s = *static_cast<State*>(self);
    if (!pointer) old_size = 0;  // then it is the kind of the object, not a size
    if (new_size == 0) {
        std::free(pointer);
        s.memory_ -= old_size;
        return nullptr;
    }
    if (new_size > old_size && s.memory_ + (new_size - old_size) > s.options_.memory_limit) return nullptr;
    void* p = std::realloc(pointer, new_size);
    if (p) s.memory_ += new_size - old_size;
    return p;
}

State::State(Options options) : options_(std::move(options)) {
    L_ = lua_newstate(&State::allocate, this);
    if (!L_) {
        log(2, "no memory for a script state");
        return;
    }
    owner_slot(L_) = this;
    open_sandbox();
}

State::~State() {
    if (L_) lua_close(L_);
}

State* State::from(lua_State* L) { return owner_slot(L); }

void State::log(int level, const std::string& text) const {
    if (options_.log) return options_.log(level, text);
    const int to = level >= 2 ? SH_LOGLV_ERROR : level == 1 ? SH_LOGLV_WARN : SH_LOGLV_INFO;
    ShLog_Write(SH_LOGCAT_SCRIPT, to, "[SCRIPT] %s: %s", options_.name.c_str(), text.c_str());
}

void State::open_sandbox() {
    luaL_requiref(L_, LUA_GNAME, luaopen_base, 1);
    luaL_requiref(L_, LUA_TABLIBNAME, luaopen_table, 1);
    luaL_requiref(L_, LUA_STRLIBNAME, luaopen_string, 1);
    luaL_requiref(L_, LUA_MATHLIBNAME, luaopen_math, 1);
    luaL_requiref(L_, LUA_UTF8LIBNAME, luaopen_utf8, 1);
    lua_settop(L_, 0);
    for (const char* name : {"load", "loadfile", "dofile", "collectgarbage", "warn"}) {
        lua_pushnil(L_);
        lua_setglobal(L_, name);
    }
    lua_getglobal(L_, "math");
    for (const char* name : {"random", "randomseed"}) {
        lua_pushnil(L_);
        lua_setfield(L_, -2, name);
    }
    lua_pop(L_, 1);
    lua_getglobal(L_, "string");
    lua_pushnil(L_);
    lua_setfield(L_, -2, "dump");
    lua_pop(L_, 1);
    lua_pushcfunction(L_, print_function);
    lua_setglobal(L_, "print");
}

void State::on_count(lua_State* L, lua_Debug*) {
    State& s = *from(L);
    s.instructions_ += kCountStep;
    if (s.instructions_ > s.options_.instruction_budget) luaL_error(L, "the script runs too long (endless loop?)");
}

int State::protected_call(int arguments, int results) {
    const int handler = lua_gettop(L_) - arguments;
    lua_pushcfunction(L_, traceback);
    lua_insert(L_, handler);
    if (depth_++ == 0) {
        instructions_ = 0;
        lua_sethook(L_, &State::on_count, LUA_MASKCOUNT, kCountStep);
    }
    const int status = lua_pcall(L_, arguments, results, handler);
    if (--depth_ == 0) lua_sethook(L_, nullptr, 0, 0);
    lua_remove(L_, handler);
    return status;
}

void State::report(std::string_view what, const std::string& message) {
    ++errors_;
    last_error_ = message;
    std::string key = std::string(what) + "\n" + message.substr(0, message.find('\n'));
    const std::uint64_t count = ++repeats_[std::move(key)];
    if (count == 1) log(2, std::string(what) + ": " + message);
    else if (count == 100) log(2, std::string(what) + ": the same error 100 times; not logged again");
}

void State::add_functions(std::string_view table, const luaL_Reg* functions, void* context) {
    if (!L_) return;
    if (table.empty()) {
        lua_pushglobaltable(L_);
    } else {
        const std::string name(table);
        if (lua_getglobal(L_, name.c_str()) != LUA_TTABLE) {
            lua_pop(L_, 1);
            lua_newtable(L_);
            lua_pushvalue(L_, -1);
            lua_setglobal(L_, name.c_str());
        }
    }
    lua_pushlightuserdata(L_, context);
    luaL_setfuncs(L_, functions, 1);
    lua_pop(L_, 1);
}

void State::set_global(std::string_view name, const Value& value) {
    if (!L_) return;
    push(L_, value);
    lua_setglobal(L_, std::string(name).c_str());
}

Value State::global(std::string_view name) {
    if (!L_) return {};
    lua_getglobal(L_, std::string(name).c_str());
    Value v = read(L_, -1);
    lua_pop(L_, 1);
    return v;
}

Result<void> State::load(std::string_view code, const std::string& chunk_name) {
    if (!L_) return Result<void>::fail("no script state");
    // "t": source text only, bytecode can break the machine.
    if (luaL_loadbufferx(L_, code.data(), code.size(), ("@" + chunk_name).c_str(), "t") != LUA_OK)
        return Result<void>::fail(pop_text(L_));
    return Result<void>::ok();
}

Result<void> State::run(std::string_view code, const std::string& chunk_name) {
    if (auto r = load(code, chunk_name); !r) return r;
    if (protected_call(0, 0) != LUA_OK) return Result<void>::fail(pop_text(L_));
    return Result<void>::ok();
}

Result<void> State::run_file(const std::filesystem::path& file, const std::string& chunk_name) {
    bool ok = false;
    const std::string code = text_of(file, ok);
    if (!ok) return Result<void>::fail("cannot read " + file.string());
    return run(code, chunk_name.empty() ? file.filename().string() : chunk_name);
}

Result<bool> State::run_layers(const mods::LuaLayers& layers, const std::string& chunk_name) {
    using R = Result<bool>;
    if (layers.empty()) return R::ok(false);
    if (!layers.base.empty())
        if (const auto r = run_file(layers.base, chunk_name); !r) return R::fail(r.error());
    for (const mods::LuaLayer& layer : layers.extensions) {
        const std::string where = layer.mod.id + ": " + chunk_name;
        bool ok = false;
        const std::string code = text_of(layer.file, ok);
        if (!ok) {
            report(where, "cannot read " + layer.file.string());
            continue;
        }
        if (const auto r = load(code, layer.mod.id + "/" + chunk_name); !r) {
            report(where, r.error());
            continue;
        }
        // The mod's globals: its own table, reading through to the game's.
        lua_newtable(L_);
        lua_newtable(L_);
        lua_pushglobaltable(L_);
        lua_setfield(L_, -2, "__index");
        lua_setmetatable(L_, -2);
        lua_createtable(L_, 0, 3);
        lua_pushstring(L_, layer.mod.id.c_str());
        lua_setfield(L_, -2, "id");
        lua_pushstring(L_, layer.mod.name.c_str());
        lua_setfield(L_, -2, "name");
        lua_pushstring(L_, layer.mod.version.c_str());
        lua_setfield(L_, -2, "version");
        lua_setfield(L_, -2, "mod");
        lua_pushvalue(L_, -1);
        lua_pushcclosure(L_, extend_function, 1);
        lua_setfield(L_, -2, "extend");
        lua_pushvalue(L_, -1);
        const int environment = luaL_ref(L_, LUA_REGISTRYINDEX);
        lua_setupvalue(L_, -2, 1);  // _ENV
        running_mod_ = layer.mod.id;
        const int status = protected_call(0, 0);
        running_mod_.clear();
        if (status != LUA_OK) {
            report(where, pop_text(L_));
            luaL_unref(L_, LUA_REGISTRYINDEX, environment);
            continue;
        }
        extensions_.push_back({layer.mod.id, environment});
    }
    return R::ok(true);
}

bool State::push_function(std::string_view name_view) {
    const std::string name(name_view);
    for (auto it = extensions_.rbegin(); it != extensions_.rend(); ++it) {
        lua_rawgeti(L_, LUA_REGISTRYINDEX, it->environment);
        lua_pushstring(L_, name.c_str());
        const bool found = lua_rawget(L_, -2) == LUA_TFUNCTION;
        lua_remove(L_, -2);
        if (found) return true;
        lua_pop(L_, 1);
    }
    if (lua_getglobal(L_, name.c_str()) == LUA_TFUNCTION) return true;
    lua_pop(L_, 1);
    return false;
}

bool State::has(std::string_view name) {
    if (!L_ || !push_function(name)) return false;
    lua_pop(L_, 1);
    return true;
}

bool State::call_stack(int arguments, int results, std::string_view what) {
    if (protected_call(arguments, results) == LUA_OK) return true;
    report(what, pop_text(L_));
    return false;
}

bool State::call_with(std::string_view name, const std::function<int(lua_State*)>& push_arguments, int results,
                      const std::function<void(lua_State*)>& take_results) {
    if (!L_ || !lua_checkstack(L_, 32) || !push_function(name)) return false;
    const int count = push_arguments ? push_arguments(L_) : 0;
    if (!call_stack(count, results, name)) return false;
    if (take_results) take_results(L_);
    lua_pop(L_, results);
    return true;
}

bool State::call(std::string_view name, std::initializer_list<Value> arguments, Value* result) {
    return call_with(
        name,
        [&](lua_State* L) {
            for (const Value& v : arguments) push(L, v);
            return static_cast<int>(arguments.size());
        },
        result ? 1 : 0, [&](lua_State* L) { if (result) *result = read(L, -1); });
}

bool State::snippet(std::string_view code, std::string& output) {
    output.clear();
    if (!load("return " + std::string(code), "console")) {
        if (const auto r = load(code, "console"); !r) {
            output = r.error();
            return false;
        }
    }
    printed_.clear();
    capture_print_ = true;
    const int base = lua_gettop(L_) - 1;
    const bool ok = protected_call(0, LUA_MULTRET) == LUA_OK;
    capture_print_ = false;
    output = std::move(printed_);
    printed_.clear();
    if (!ok) {
        output += pop_text(L_);
        return false;
    }
    std::string values;
    for (int i = base + 1; i <= lua_gettop(L_); ++i) {
        std::size_t size = 0;
        const char* t = luaL_tolstring(L_, i, &size);
        if (!values.empty()) values += '\t';
        values.append(t, size);
        lua_pop(L_, 1);
    }
    lua_settop(L_, base);
    output += values;
    return true;
}

}  // namespace sh::script
