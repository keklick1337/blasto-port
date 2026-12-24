// The Lua side of the script system. In Lua an object is a plain integer (EntityRef::id), so that a script can keep it
// in any variable, compare it and store it in the state; fields and commands hang on the metatable of numbers.

#include "engine/log/sh_log.h"
#include "engine/script/script_state.h"
#include "game/script/script_events.h"
#include "game/script/script_form.h"
#include "game/script/script_system.h"
#include "game/state/fields.h"

extern "C" {
#include "lauxlib.h"
#include "lua.h"
}

#include <algorithm>
#include <cstdlib>
#include <limits>

namespace blasto {

namespace {

s32 wrap(lua_Integer value) { return static_cast<s32>(static_cast<u32>(static_cast<u64>(value))); }

s32 to_s32(lua_State* L, int index) {
    switch (lua_type(L, index)) {
        case LUA_TBOOLEAN:
            return lua_toboolean(L, index);
        case LUA_TSTRING: {  // sound banks: four characters
            std::size_t size = 0;
            const char* text = lua_tolstring(L, index, &size);
            return static_cast<s32>(id4({text, size}));
        }
        default:
            return wrap(lua_tointeger(L, index));
    }
}

// --- Arithmetic of the original: 32 bits, division towards zero

int f_i32(lua_State* L) {
    lua_pushinteger(L, to_s32(L, 1));
    return 1;
}
int f_idiv(lua_State* L) {
    const s64 a = to_s32(L, 1);
    const s64 b = to_s32(L, 2);
    lua_pushinteger(L, b == 0 ? 0 : wrap(a / b));  // the original stops at a division by zero
    return 1;
}
int f_imod(lua_State* L) {
    const s64 a = to_s32(L, 1);
    const s64 b = to_s32(L, 2);
    lua_pushinteger(L, b == 0 ? 0 : wrap(a % b));
    return 1;
}
int f_shl(lua_State* L) {
    lua_pushinteger(L, static_cast<s32>(static_cast<u32>(to_s32(L, 1)) << (to_s32(L, 2) & 31)));
    return 1;
}
int f_sar(lua_State* L) {
    lua_pushinteger(L, to_s32(L, 1) >> (to_s32(L, 2) & 31));
    return 1;
}
int f_sign(lua_State* L) {
    const s32 value = to_s32(L, 1);
    lua_pushinteger(L, (value > 0) - (value < 0));
    return 1;
}
int f_b2i(lua_State* L) {
    lua_pushinteger(L, lua_toboolean(L, 1));
    return 1;
}

const luaL_Reg kArithmetic[] = {{"i32", f_i32}, {"idiv", f_idiv}, {"imod", f_imod}, {"shl", f_shl},
                                {"sar", f_sar}, {"sign", f_sign}, {"b2i", f_b2i},   {nullptr, nullptr}};

constexpr const char* kModuleFiles[] = {"paths", "dylan", "menu", "dave", "matt", "chardef", "levels", "buzz"};

}  // namespace

struct ScriptSystem::Binding {
    static ScriptSystem& self(lua_State* L) {
        return *static_cast<ScriptSystem*>(lua_touserdata(L, lua_upvalueindex(1)));
    }
    static ScriptInstance& running(lua_State* L, ScriptSystem& system) {
        if (system.running_ == nullptr) luaL_error(L, "`s` is only valid while a script runs");
        return *system.running_;
    }

    // --- Objects: self.pos_x, self:play_sound(...)

    static int object_index(lua_State* L) {
        lua_pushvalue(L, 2);
        const int type = lua_rawget(L, lua_upvalueindex(2));
        if (type == LUA_TFUNCTION) return 1;
        if (type != LUA_TNUMBER)
            return luaL_error(L, "there is no field or command '%s'", luaL_tolstring(L, 2, nullptr));
        ScriptSystem& system = self(L);
        const Member& member = system.members_[static_cast<std::size_t>(lua_tointeger(L, -1))];
        World::Record record = system.world_.record(EntityRef(wrap(lua_tointeger(L, 1))));
        const FieldInfo* field = record ? system.resolve(member, record, slot(system)) : nullptr;
        if (field == nullptr) {
            // The original read whatever was in memory; scripts test for null themselves where it matters.
            lua_pushinteger(L, 0);
        } else if (field->type == FieldType::Name) {
            Name8 name;
            std::memcpy(name.chars.data(), static_cast<const char*>(record.data) + field->offset, 8);
            const std::string_view text = name.view();
            lua_pushlstring(L, text.data(), text.size());
        } else {
            lua_pushinteger(L, read_field(record.data, *field));
        }
        return 1;
    }

    static int object_newindex(lua_State* L) {
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(2)) != LUA_TNUMBER) {
            return luaL_error(L, "there is no field '%s'", luaL_tolstring(L, 2, nullptr));
        }
        if (lua_isnil(L, 3)) return 0;  // a result the command did not give: the variable keeps its value
        ScriptSystem& system = self(L);
        const Member& member = system.members_[static_cast<std::size_t>(lua_tointeger(L, -1))];
        World::Record record = system.world_.record(EntityRef(wrap(lua_tointeger(L, 1))));
        const FieldInfo* field = record ? system.resolve(member, record, slot(system)) : nullptr;
        if (field != nullptr && field->type != FieldType::Name) {
            write_field(record.data, *field, to_s32(L, 3));
            system.note_scene(*field, to_s32(L, 3));
        }
        return 0;
    }

    static int slot(const ScriptSystem& system) {
        return system.running_ != nullptr ? system.player_slot(*system.running_) : 0;
    }

    // --- Commands

    static int command(lua_State* L) {
        ScriptSystem& system = self(L);
        const std::size_t index = static_cast<std::size_t>(lua_tointeger(L, lua_upvalueindex(2)));
        const CommandInfo& info = command_infos()[index];
        if (system.running_ == nullptr) return luaL_error(L, "commands work only while a script runs");
        int next = 1;
        EntityRef subject{};
        if (info.scope == CommandScope::Object) {
            if (!lua_isinteger(L, 1)) return luaL_error(L, "write object:%s(...)", info.name.data());
            subject = EntityRef(wrap(lua_tointeger(L, next++)));
        } else if (info.scope == CommandScope::Script) {
            ++next;
        }

        Call call(system.world_, *system.running_, subject, info);
        const int top = lua_gettop(L);
        for (int i = 0; next <= top && i < kMaxCommandArgs; ++i) {
            const ArgKind kind = info.arg_kind(i);
            Call::Argument& argument = call.args_[static_cast<std::size_t>(i)];
            if (kind == ArgKind::Out || kind == ArgKind::VecOut) {
                if (info.varargs && i >= static_cast<int>(info.args.size())) break;
                call.count_ = i + 1;
                continue;
            }
            if (kind == ArgKind::Vec) {
                argument.vec = {to_s32(L, next), to_s32(L, next + 1), to_s32(L, next + 2)};
                next += 3;
            } else {
                if (lua_type(L, next) == LUA_TSTRING) {
                    std::size_t size = 0;
                    const char* text = lua_tolstring(L, next, &size);
                    argument.text = {text, size};
                    argument.has_text = true;
                    if (kind == ArgKind::Id4) argument.value = to_s32(L, next);
                } else {
                    argument.value = to_s32(L, next);
                }
                ++next;
            }
            call.count_ = i + 1;
        }

        if (system.on_command) system.on_command(call);
        system.too_many_ = nullptr;
        const CommandFunction* function = system.commands_.find(index);
        if (function == nullptr) {
            if (!system.stub_logged_[index]) {
                system.stub_logged_[index] = true;
                SH_LOG_WARN(SCRIPT, "TODO(port): the command %s is not written yet", info.name.data());
            }
        } else if (info.scope != CommandScope::Object || system.world_.exists(subject)) {
            (*function)(call);
            if (system.too_many_ != nullptr) return luaL_error(L, "too many %s are made", system.too_many_);
        }

        luaL_checkstack(L, kMaxCommandArgs + 4, nullptr);
        const int before = lua_gettop(L);
        if (info.flow == CommandFlow::Wait) lua_pushboolean(L, call.waiting_);
        if (info.result == CommandResult::Always || (info.result == CommandResult::MayKeep && call.has_result_)) {
            lua_pushinteger(L, call.result_);
        } else if (info.result == CommandResult::MayKeep) {
            lua_pushnil(L);
        }
        const int outputs = info.varargs ? 9 : static_cast<int>(info.args.size());
        for (int i = 0; i < outputs; ++i) {
            const ArgKind kind = info.arg_kind(i);
            const Call::Argument& argument = call.args_[static_cast<std::size_t>(i)];
            if (kind == ArgKind::Out || kind == ArgKind::InOut) {
                if (argument.has_out) {
                    lua_pushinteger(L, argument.out);
                } else {
                    lua_pushnil(L);
                }
            } else if (kind == ArgKind::VecOut) {
                for (s32 value : {argument.vec.x, argument.vec.y, argument.vec.z}) {
                    if (argument.has_out) {
                        lua_pushinteger(L, value);
                    } else {
                        lua_pushnil(L);
                    }
                }
            }
        }
        return lua_gettop(L) - before;
    }

    // --- The script: s.pc, s[-1], s:call(...)

    static StackValue* value_at(ScriptInstance& script, lua_Integer index) {
        const lua_Integer at = static_cast<lua_Integer>(script.values.size()) + index;
        return index < 0 && at >= 0 ? &script.values[static_cast<std::size_t>(at)] : nullptr;
    }

    static int script_index(lua_State* L) {
        ScriptSystem& system = self(L);
        if (lua_isinteger(L, 2)) {
            const StackValue* value = value_at(running(L, system), lua_tointeger(L, 2));
            lua_pushinteger(L, value != nullptr ? value->value : 0);
            return 1;
        }
        lua_pushvalue(L, 2);
        if (lua_rawget(L, lua_upvalueindex(2)) != LUA_TNIL) return 1;
        const ScriptInstance& script = running(L, system);
        const std::string_view key = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
        if (key == "pc") {
            lua_pushinteger(L, script.pc - system.pc_base_);
        } else if (key == "result") {
            lua_pushinteger(L, script.result);
        } else if (key == "subject") {
            lua_pushinteger(L, system.subject_.id);
        } else if (key == "owner") {
            lua_pushinteger(L, script.owner.id);
        } else {
            return luaL_error(L, "a script has no '%s'", luaL_tolstring(L, 2, nullptr));
        }
        return 1;
    }

    static int script_newindex(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        if (lua_isinteger(L, 2)) {
            StackValue* value = value_at(script, lua_tointeger(L, 2));
            if (value != nullptr && !lua_isnil(L, 3)) system.store(*value, *value, to_s32(L, 3));
            return 0;
        }
        const std::string_view key = lua_type(L, 2) == LUA_TSTRING ? lua_tostring(L, 2) : "";
        if (key == "pc") {
            script.pc = to_s32(L, 3) + system.pc_base_;
        } else if (key == "result") {
            script.result = to_s32(L, 3);
        } else {
            return luaL_error(L, "'%s' of a script cannot be set", luaL_tolstring(L, 2, nullptr));
        }
        return 0;
    }

    static int push(lua_State* L) {
        ScriptInstance& script = running(L, self(L));
        for (int i = 2; i <= lua_gettop(L); ++i) {
            script.values.push_back({to_s32(L, i), StackValue::RefKind::None, 0, 0});
        }
        return 0;
    }
    // s:push_ref(object, "field") or s:push_ref(-2): an argument the called code can write. A further argument is the
    // value to pass when the variable has changed since the original read it.
    static int push_ref(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        if (lua_type(L, 3) != LUA_TSTRING) {
            const lua_Integer index = lua_tointeger(L, 2);
            StackValue value{};
            if (const StackValue* source = value_at(script, index)) {
                value = *source;
                if (value.kind == StackValue::RefKind::None) {
                    value.kind = StackValue::RefKind::Stack;
                    value.object = system.running_number_;
                    value.slot = static_cast<s32>(static_cast<lua_Integer>(script.values.size()) + index);
                }
            }
            if (!lua_isnoneornil(L, 3)) value.value = to_s32(L, 3);
            script.values.push_back(value);
            return 0;
        }
        const bool has_value = !lua_isnoneornil(L, 4);
        const s32 given = has_value ? to_s32(L, 4) : 0;
        lua_pushvalue(L, 3);
        lua_rawget(L, lua_upvalueindex(2));
        StackValue value{};
        const EntityRef object(wrap(lua_tointeger(L, 2)));
        // Of an object that is gone: what is stored there gets lost.
        value.kind = StackValue::RefKind::Field;
        value.slot = -1;
        World::Record record = system.world_.record(object);
        const lua_Integer number = lua_tointeger(L, -1);
        if (record && number > 0) {
            const FieldInfo* field =
                system.resolve(system.members_[static_cast<std::size_t>(number)], record, slot(system));
            if (field != nullptr) {
                value.value = read_field(record.data, *field);
                value.kind = StackValue::RefKind::Field;
                value.object = object.id;
                value.slot = static_cast<s32>(field - fields().data());
            }
        }
        if (has_value) value.value = given;
        script.values.push_back(value);
        return 0;
    }
    static void drop(ScriptInstance& script, s32 count) {
        const std::size_t keep =
            script.values.size() - std::min(script.values.size(), static_cast<std::size_t>(std::max(count, 0)));
        script.values.resize(keep);
    }
    static int pop(lua_State* L) {
        drop(running(L, self(L)), to_s32(L, 2));
        return 0;
    }
    // [80070B44]
    static int reserve(lua_State* L) {
        ScriptInstance& script = running(L, self(L));
        const s32 wanted = to_s32(L, 2);
        const s32 missing =
            script.calls.empty() ? wanted - static_cast<s32>(script.values.size()) : wanted - script.calls.back();
        if (missing < 0) return 0;
        if (!script.calls.empty()) script.calls.back() = wanted;
        script.values.resize(script.values.size() + static_cast<std::size_t>(std::min(missing, 1000)));
        return 0;
    }

    static s32 take(ScriptInstance& script) {
        if (script.calls.empty()) return 0;
        const s32 value = script.calls.back();
        script.calls.pop_back();
        return value;
    }
    static int hold(lua_State* L) {
        running(L, self(L)).calls.push_back(to_s32(L, 2));
        return 0;
    }
    static int take_held(lua_State* L) {
        lua_pushinteger(L, take(running(L, self(L))));
        return 1;
    }

    // return s:call(target, arguments, back): goes on at `back` when the subroutine returns, and drops the arguments.
    static int call(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        if (script.calls.size() > 4096) return luaL_error(L, "subroutines call each other without an end");
        script.calls.push_back(to_s32(L, 4) + system.pc_base_);
        script.calls.push_back(to_s32(L, 3));
        go_to(system, script, to_s32(L, 2));
        lua_pushboolean(L, 1);
        return 1;
    }
    static void go_to(ScriptSystem& system, ScriptInstance& script, s32 target) {
        script.pc = target < kCommonCode ? target + system.pc_base_ : target;
    }
    // return s:ret(value, drop): back to the caller, or the end of the script.  // [800645E0]
    static int ret(lua_State* L) {
        ScriptInstance& script = running(L, self(L));
        if (script.calls.empty()) {
            script.flags |= kScriptStop;
            lua_pushboolean(L, 0);
            return 1;
        }
        if (!lua_isnoneornil(L, 2)) script.result = to_s32(L, 2);
        const s32 count = to_s32(L, 3) + take(script);
        script.pc = take(script);
        drop(script, count);
        lua_pushboolean(L, 1);
        return 1;
    }
    static int finish(lua_State* L) {
        running(L, self(L)).flags |= kScriptStop;
        lua_pushboolean(L, 0);
        return 1;
    }
    static int jump(lua_State* L) {
        ScriptSystem& system = self(L);
        go_to(system, running(L, system), to_s32(L, 2));
        lua_pushboolean(L, 1);
        return 1;
    }
    // return s:become("name"): goes on as another script.  // [800642FC]
    static int become(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        const char* text = luaL_checkstring(L, 2);
        const ScriptLibrary::Location location = system.library_.find_script(Name8(text));
        if (!location) {
            system.report_missing(Name8(text), "");
            script.flags |= kScriptStop;
            lua_pushboolean(L, 0);
            return 1;
        }
        system.library_.acquire(location.item);
        system.library_.release(script.module);
        script.module = location.item;
        script.entry = location.entry;
        script.pc = system.library_.item(location.item).entries[static_cast<std::size_t>(location.entry)].start;
        lua_pushboolean(L, 1);
        return 1;
    }

    static int with(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        script.calls.push_back(script.subject.id);
        script.subject = EntityRef(to_s32(L, 2));
        system.subject_ = script.subject;
        lua_pushinteger(L, system.subject_.id);
        return 1;
    }
    static int end_with(lua_State* L) {
        ScriptSystem& system = self(L);
        ScriptInstance& script = running(L, system);
        script.subject = EntityRef(take(script));
        system.subject_ = script.subject ? script.subject : script.owner;
        lua_pushinteger(L, system.subject_.id);
        return 1;
    }

    // --- Reading the files

    // script(name, kind, function): in the file of a module's script, or one more written by hand. The reader of the
    // file (script_form.h) adds the list of its addresses; without it the function looks at s.pc itself.
    static int declare_script(lua_State* L) {
        ScriptSystem& system = self(L);
        const char* name = luaL_checkstring(L, 1);
        const char* kind = luaL_checkstring(L, 2);
        luaL_checktype(L, 3, LUA_TFUNCTION);
        lua_settop(L, 4);
        auto& loading = system.loading_;
        if (loading.entry >= 0) {
            if (loading.open_entry >= 0) return luaL_error(L, "only one script belongs into this file");
            loading.open_item = loading.item;
            loading.open_entry = loading.entry;
        } else {
            constexpr s32 kRange = 0x100;  // addresses of one hand-written script
            if (loading.hand_written == 0) return luaL_error(L, "this file cannot add scripts");
            ScriptItem& item = system.library_.item(loading.hand_written);
            if (static_cast<s32>(item.entries.size()) >= kCommonCode / kRange) return luaL_error(L, "too many scripts");
            ScriptEntry entry;
            entry.name = Name8(name);
            entry.kind = Name8(kind);
            entry.start = static_cast<s32>(item.entries.size()) * kRange;
            entry.size = kRange;
            entry.hand_written = true;
            // The newest one of a name wins.
            for (ScriptEntry& old : item.entries) {
                if (old.name == entry.name && old.kind == entry.kind) old.name = Name8("(old)");
            }
            item.entries.push_back(std::move(entry));
            loading.open_item = loading.hand_written;
            loading.open_entry = static_cast<s32>(item.entries.size()) - 1;
        }
        ScriptEntry& entry = open_entry(system);
        entry.code.clear();
        entry.parts.clear();
        entry.any_address = !lua_istable(L, 4);
        lua_pushvalue(L, 3);
        entry.function = luaL_ref(L, LUA_REGISTRYINDEX);
        if (!entry.any_address) add_code(L, entry, 4, entry.function);
        return 0;
    }
    static ScriptEntry& open_entry(ScriptSystem& system) {
        return system.library_.item(system.loading_.open_item)
            .entries[static_cast<std::size_t>(system.loading_.open_entry)];
    }
    // The function is the code at all addresses of the list.
    static s32 add_code(lua_State* L, ScriptEntry& entry, int list, int function) {
        s32 first = 0;
        for (lua_Integer i = 1; lua_rawgeti(L, list, i) == LUA_TNUMBER; ++i) {
            const s32 address = to_s32(L, -1);
            if (entry.hand_written && address >= entry.size) return luaL_error(L, "the script has too many waits");
            if (i == 1) first = address;
            // Where a script goes on after a wait may also be the beginning of a part: the beginning is asked first.
            const auto by_address = &std::pair<s32, int>::first;
            entry.code.insert(i == 1 ? std::ranges::lower_bound(entry.code, address, {}, by_address)
                                     : std::ranges::upper_bound(entry.code, address, {}, by_address),
                              {address, function});
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        return first;
    }
    // function part.name(self, s), as the reader of the file writes it.
    static int declare_part(lua_State* L) {
        ScriptSystem& system = self(L);
        const char* name = luaL_checkstring(L, 1);
        luaL_checktype(L, 2, LUA_TFUNCTION);
        luaL_checktype(L, 3, LUA_TTABLE);
        if (system.loading_.open_entry < 0) return luaL_error(L, "a part belongs behind its script");
        ScriptEntry& entry = open_entry(system);
        lua_pushvalue(L, 2);
        const s32 address = add_code(L, entry, 3, luaL_ref(L, LUA_REGISTRYINDEX));
        entry.parts.emplace_back(name, address);
        return 0;
    }

    static const s32* part_of(const ScriptEntry& entry, std::string_view name) {
        const auto it = std::ranges::find(entry.parts, name, &std::pair<std::string, s32>::first);
        return it != entry.parts.end() ? &it->second : nullptr;
    }
    // part.hit: the address of a part of the script this code is from.
    static int part_index(lua_State* L) {
        ScriptSystem& system = self(L);
        const std::string_view name = luaL_checkstring(L, 2);
        if (system.running_ == nullptr) return luaL_error(L, "`part` is only known while a script runs");
        const ScriptEntry& entry =
            system.library_.item(system.code_item_).entries[static_cast<std::size_t>(system.code_entry_)];
        const s32* address = part_of(entry, name);
        if (address == nullptr)
            return luaL_error(L, "the script %s has no part '%s'", entry.name.str().c_str(), lua_tostring(L, 2));
        lua_pushinteger(L, *address);
        return 1;
    }
    // at("COP"), at("COP", "hit"): the address of another script of this module, or of a part of it.
    static int at(lua_State* L) {
        ScriptSystem& system = self(L);
        const Name8 name(luaL_checkstring(L, 1));
        const char* part = luaL_optstring(L, 2, nullptr);
        if (system.running_ == nullptr) return luaL_error(L, "at() works only while a script runs");
        const s32 own = system.code_item_, common = system.library_.item(own).common;
        for (const s32 number : {own, common}) {
            const std::vector<ScriptEntry>& entries = system.library_.item(number).entries;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (entries[i].name != name || entries[i].size == 0) continue;
                // Within a script written by hand addresses count from its beginning.
                const bool itself = number == own && static_cast<s32>(i) == system.code_entry_;
                const s32 start = entries[i].start, base = entries[i].hand_written ? start : 0;
                s32 address = itself ? start - base : start;
                if (part != nullptr) {
                    if (!system.compile(number, static_cast<s32>(i))) continue;
                    const s32* found = part_of(system.library_.item(number).entries[i], part);
                    if (found == nullptr) continue;
                    address = *found + (itself ? 0 : base);
                }
                lua_pushinteger(L, number == common && !itself ? address + kCommonCode : address);
                return 1;
            }
        }
        return part == nullptr
                   ? luaL_error(L, "there is no script '%s' in this module", name.str().c_str())
                   : luaL_error(L, "there is no part '%s' of '%s' in this module", part, name.str().c_str());
    }

    // module{name = "MATT", items = {{name = "COMMON", scripts = {{"shipCam", "OBJ", 0, 11, "common/shipcam.lua",
    // {0, 7}}}}}}: name, kind, where it was in the original, file, addresses
    static int declare_module(lua_State* L) {
        ScriptSystem& system = self(L);
        if (system.loading_.module == 0) return luaL_error(L, "only module.lua declares a module");
        luaL_checktype(L, 1, LUA_TTABLE);
        lua_getfield(L, 1, "name");
        const char* name = luaL_checkstring(L, -1);
        const s32 module = system.library_.add_module(name);
        std::string directory = name;
        for (char& c : directory) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        lua_getfield(L, 1, "items");
        luaL_checktype(L, -1, LUA_TTABLE);
        for (lua_Integer i = 1; lua_rawgeti(L, -1, i) == LUA_TTABLE; ++i) {
            lua_getfield(L, -1, "name");
            const s32 item = system.library_.add_item(module, Name8(text_at(L, -1)));
            lua_pop(L, 1);
            lua_getfield(L, -1, "scripts");
            luaL_checktype(L, -1, LUA_TTABLE);
            for (lua_Integer j = 1; lua_rawgeti(L, -1, j) == LUA_TTABLE; ++j) {
                for (int k = 1; k <= 5; ++k) lua_rawgeti(L, -k, k);
                lua_rawgeti(L, -6, 6);
                ScriptEntry entry;
                entry.name = Name8(text_at(L, -6));
                entry.kind = Name8(text_at(L, -5));
                entry.start = to_s32(L, -4);
                entry.size = to_s32(L, -3);
                if (entry.size != 0) entry.file = "scripts/" + directory + "/" + std::string(text_at(L, -2));
                for (lua_Integer k = 1; lua_istable(L, -1); ++k) {
                    const bool more = lua_rawgeti(L, -1, k) == LUA_TNUMBER;
                    if (more) entry.points.push_back(to_s32(L, -1));
                    lua_pop(L, 1);
                    if (!more) break;
                }
                system.library_.item(item).entries.push_back(std::move(entry));
                lua_pop(L, 7);
            }
            lua_pop(L, 3);  // the nil after the last script, scripts, item
        }
        lua_settop(L, 0);
        system.library_.finish_module(module);
        return 0;
    }
    static std::string_view text_at(lua_State* L, int index) {
        std::size_t size = 0;
        const char* text = lua_tolstring(L, index, &size);
        return text != nullptr ? std::string_view(text, size) : std::string_view{};
    }

    static void open(ScriptSystem& system) {
        lua_State* L = system.lua_->raw();
        system.lua_->add_functions("", kArithmetic);

        // Fields and commands of objects by name.
        lua_newtable(L);
        const int members = lua_gettop(L);
        for (std::size_t i = 1; i < system.members_.size(); ++i) {
            for (const FieldInfo* field : system.members_[i].fields) {
                if (field == nullptr) continue;
                lua_pushlstring(L, field->name.data(), field->name.size());
                lua_pushinteger(L, static_cast<lua_Integer>(i));
                lua_rawset(L, members);
                break;
            }
        }
        // Methods of `s`.
        lua_newtable(L);
        const int methods = lua_gettop(L);
        const auto infos = command_infos();
        for (std::size_t i = infos.size(); i-- > 0;) {  // backwards: of two commands with one name the first stays
            if (infos[i].scope == CommandScope::Inline) continue;
            lua_pushlstring(L, infos[i].name.data(), infos[i].name.size());
            lua_pushlightuserdata(L, &system);
            lua_pushinteger(L, static_cast<lua_Integer>(i));
            lua_pushcclosure(L, command, 2);
            lua_rawset(L, infos[i].scope == CommandScope::Script ? methods : members);
        }
        const luaL_Reg kMethods[] = {
            {"push", push},      {"push_ref", push_ref}, {"pop", pop},           {"reserve", reserve}, {"hold", hold},
            {"take", take_held}, {"call", call},         {"ret", ret},           {"finish", finish},   {"jump", jump},
            {"become", become},  {"with", with},         {"end_with", end_with}, {nullptr, nullptr}};
        lua_pushvalue(L, methods);
        lua_pushlightuserdata(L, &system);
        lua_pushvalue(L, members);
        luaL_setfuncs(L, kMethods, 2);
        lua_pop(L, 1);

        const auto metatable = [&](lua_CFunction index, lua_CFunction newindex, int table) {
            lua_newtable(L);
            for (const auto& [name, function] : {std::pair{"__index", index}, std::pair{"__newindex", newindex}}) {
                lua_pushlightuserdata(L, &system);
                lua_pushvalue(L, table);
                lua_pushcclosure(L, function, 2);
                lua_setfield(L, -2, name);
            }
        };
        lua_pushinteger(L, 0);
        metatable(object_index, object_newindex, members);
        lua_setmetatable(L, -2);  // of all numbers
        lua_pop(L, 1);

        lua_newuserdatauv(L, 1, 0);
        metatable(script_index, script_newindex, methods);
        lua_setmetatable(L, -2);
        lua_rawsetp(L, LUA_REGISTRYINDEX, &system);
        lua_settop(L, 0);

        const luaL_Reg kDeclarations[] = {{"script", declare_script},
                                          {"__part", declare_part},
                                          {"module", declare_module},
                                          {"at", at},
                                          {nullptr, nullptr}};
        system.lua_->add_functions("", kDeclarations, &system);
        // part.name, and the numbers of the events by name.
        lua_newtable(L);
        lua_newtable(L);
        lua_pushlightuserdata(L, &system);
        lua_pushcclosure(L, part_index, 1);
        lua_setfield(L, -2, "__index");
        lua_setmetatable(L, -2);
        lua_setglobal(L, "part");
        lua_newtable(L);
#define BL_SCRIPT_EVENT(number, name, meaning) \
    lua_pushinteger(L, number);                \
    lua_setfield(L, -2, #name);
#include "game/script/events.def"
        lua_setglobal(L, "event");
        system.lua_->set_global("game", static_cast<std::int64_t>(EntityRef::make(EntityKind::Game, 0, 0).id));
    }
};

ScriptSystem::ScriptSystem(World& world) : world_(world), stub_logged_(command_infos().size(), false) {
    members_.emplace_back();  // number 0 is none
    for (const FieldInfo& field : fields()) {
        const auto [it, added] = member_numbers_.emplace(field.name, static_cast<s32>(members_.size()));
        if (added) members_.emplace_back();
        members_[static_cast<std::size_t>(it->second)].fields[static_cast<std::size_t>(field.owner)] = &field;
    }
    sh::script::Options options;
    options.name = "scripts";
    options.memory_limit = 256u << 20;
    lua_ = std::make_unique<sh::script::State>(std::move(options));
    if (lua_->valid()) Binding::open(*this);
}

ScriptSystem::~ScriptSystem() = default;

bool ScriptSystem::load_library() {
    if (!lua_->valid()) return false;
    const DataSource& data = world_.data();
    if (!data.read) return false;
    for (const char* module : kModuleFiles) {
        const std::string path = std::string("scripts/") + module + "/module.lua";
        const auto text = data.read(path);
        if (!text) continue;
        loading_.module = 1;
        if (const auto result = lua_->run(*text, path); !result) {
            SH_LOG_ERROR(SCRIPT, "%s: %s", path.c_str(), result.error().c_str());
        }
    }
    const bool found = library_.module_count() != 0;
    if (!found) SH_LOG_WARN(SCRIPT, "no script modules found below scripts/");

    // Scripts written by hand are found before the original ones of the same name.
    loading_ = {};
    const s32 module = library_.add_module("");
    loading_.hand_written = library_.add_item(module, "COMMON");
    if (data.list) {
        for (const char* directory : {"scripts/core", "scripts/mods"}) {
            for (const std::string& file : data.list(directory)) {
                if (!file.ends_with(".lua")) continue;
                const std::string path = std::string(directory) + "/" + file;
                const auto text = data.read(path);
                if (!text) continue;
                run_scripts(*text, path);
            }
        }
    }
    loading_ = {};
    library_.finish_module(module);
    return found;
}

bool ScriptSystem::run_scripts(const std::string& text, const std::string& path) {
    const auto file = ScriptFile::read(text);
    if (!file) {
        SH_LOG_ERROR(SCRIPT, "%s:%s", path.c_str(), file.error().c_str());
        return false;
    }
    std::vector<s32> numbers;
    for (const ScriptForm& form : file.value().scripts()) {
        const auto count = static_cast<std::size_t>(form.points);
        if (loading_.entry < 0) {
            // Beside a function that has numbers of its own the parts begin further up.
            const s32 first = form.by_hand ? 0x80 : 0;
            for (s32 i = 0; i < form.points; ++i) numbers.push_back(first + i);
            continue;
        }
        const ScriptEntry& entry = library_.item(loading_.item).entries[static_cast<std::size_t>(loading_.entry)];
        if (entry.points.size() == count) {
            numbers.insert(numbers.end(), entry.points.begin(), entry.points.end());
            continue;
        }
        if (form.points > entry.size) {
            SH_LOG_ERROR(SCRIPT, "%s: too many waits, %d are possible", path.c_str(), entry.size - 1);
            return false;
        }
        for (s32 i = 0; i < form.points; ++i) numbers.push_back(entry.start + i);
    }
    loading_.open_entry = -1;
    if (const auto result = lua_->run(file.value().text(numbers), path); !result) {
        SH_LOG_ERROR(SCRIPT, "%s: %s", path.c_str(), result.error().c_str());
        return false;
    }
    return true;
}

bool ScriptSystem::compile(s32 item, s32 entry_number) {
    ScriptEntry& entry = library_.item(item).entries[static_cast<std::size_t>(entry_number)];
    if (entry.function != 0) return entry.function > 0;
    entry.function = -1;
    const auto text = world_.data().read ? world_.data().read(entry.file) : std::nullopt;
    if (!text) {
        SH_LOG_ERROR(SCRIPT, "%s is missing", entry.file.c_str());
        return false;
    }
    const auto before = loading_;
    loading_ = {.item = item, .entry = entry_number};
    const bool good = run_scripts(*text, entry.file);
    loading_ = before;
    if (!good) entry.function = -1;
    return entry.function > 0;
}

std::vector<std::string> ScriptSystem::compile_all() {
    std::vector<std::string> errors;
    for (s32 item = 1; item <= library_.item_count(); ++item) {
        for (std::size_t entry = 0; entry < library_.item(item).entries.size(); ++entry) {
            if (library_.item(item).entries[entry].size == 0) continue;  // a name for the code of the next one
            if (!compile(item, static_cast<s32>(entry))) errors.push_back(library_.item(item).entries[entry].file);
        }
    }
    return errors;
}

bool ScriptSystem::push_code(ScriptInstance& script) {
    s32 item = script.module;
    s32 pc = script.pc;
    pc_base_ = 0;
    if (pc >= kCommonCode) {
        item = library_.item(item).common;
        pc -= kCommonCode;
        pc_base_ = kCommonCode;
    }
    const int entry = item != 0 ? library_.item(item).entry_at(pc) : -1;
    if (entry < 0) {
        stop_with_error(script, "there is no code");
        return false;
    }
    if (!compile(item, entry)) {
        stop_with_error(script, "its Lua file is missing or has an error");
        return false;
    }
    const ScriptEntry& code = library_.item(item).entries[static_cast<std::size_t>(entry)];
    if (code.hand_written) pc_base_ = code.start + (pc_base_ != 0 ? kCommonCode : 0);
    const int function = code.function_at(code.hand_written ? pc - code.start : pc);
    if (function == 0) {
        stop_with_error(script, "no code goes on here; is the script another one than when the game was saved?");
        return false;
    }
    code_item_ = item;
    code_entry_ = entry;
    lua_rawgeti(lua_->raw(), LUA_REGISTRYINDEX, function);
    return true;
}

}  // namespace blasto
