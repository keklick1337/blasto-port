#include "engine/script/hook_binding.h"

#include "engine/script/script_state.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

#include <cstdio>

namespace sh::script {

namespace {

HookBinding& self(lua_State* L) { return *static_cast<HookBinding*>(lua_touserdata(L, lua_upvalueindex(1))); }

int hooks_on(lua_State* L) {
    const char* event = luaL_checkstring(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    hooks::HandlerOptions options;
    const std::string& mod = State::from(L)->running_mod();
    if (!mod.empty()) options.owner = mod;
    if (lua_istable(L, 3)) {
        if (lua_getfield(L, 3, "priority") == LUA_TNUMBER) options.priority = static_cast<int>(lua_tonumber(L, -1));
        if (lua_getfield(L, 3, "id") == LUA_TSTRING) options.id = lua_tostring(L, -1);
        lua_pop(L, 2);
    }
    lua_pushvalue(L, 2);
    const int function = luaL_ref(L, LUA_REGISTRYINDEX);
    lua_pushinteger(L, static_cast<lua_Integer>(self(L).on(event, function, std::move(options))));
    return 1;
}

int hooks_off(lua_State* L) {
    lua_pushboolean(L, self(L).bus().off(static_cast<hooks::Token>(luaL_checkinteger(L, 1))));
    return 1;
}

}  // namespace

HookBinding::HookBinding(State& state, hooks::Bus& bus) : state_(state), bus_(bus) {
    char name[40];
    std::snprintf(name, sizeof name, "script:%p", static_cast<void*>(this));
    group_ = name;
    const luaL_Reg functions[] = {{"on", hooks_on}, {"off", hooks_off}, {nullptr, nullptr}};
    state.add_functions("hooks", functions, this);
}

HookBinding::~HookBinding() { bus_.off_group(group_); }

hooks::Token HookBinding::on(const std::string& event, int function, hooks::HandlerOptions options) {
    return bus_.on(event, [this, function](hooks::Event& e) { run(function, e); }, std::move(options), group_);
}

void HookBinding::run(int function, hooks::Event& event) {
    lua_State* L = state_.raw();
    if (!lua_checkstack(L, 16)) return;
    lua_createtable(L, 0, static_cast<int>(event.fields().size()));
    for (const auto& field : event.fields()) {
        push(L, field.value);
        lua_setfield(L, -2, field.key.c_str());
    }
    lua_rawgeti(L, LUA_REGISTRYINDEX, function);
    lua_pushvalue(L, -2);
    if (state_.call_stack(1, 1, "hook " + event.name())) {
        if (lua_isboolean(L, -1) && !lua_toboolean(L, -1)) event.cancel();
        lua_pop(L, 1);
        const auto fields = event.fields();  // update() changes the list being read
        for (const auto& field : fields) {
            if (field.read_only) continue;
            lua_getfield(L, -1, field.key.c_str());
            hooks::Value now = read(L, -1);
            lua_pop(L, 1);
            if (now != field.value) event.update(field.key, std::move(now));
        }
    }
    lua_pop(L, 1);
}

}  // namespace sh::script
