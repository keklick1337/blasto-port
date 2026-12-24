#include "game/script/script_system.h"

#include "engine/log/sh_log.h"
#include "engine/script/script_state.h"
#include "game/state/fields.h"

extern "C" {
#include "lua.h"
}

#include <algorithm>

namespace blasto {

// --- Starting and ending scripts ---------------------------------------------------------------------------------

s32 ScriptSystem::start(EntityRef owner, Name8 name, Name8 kind, std::initializer_list<s32> args) {
    if (on_start) on_start(owner, name, kind, args);
    const ScriptLibrary::Location location = library_.find_script(name, kind);
    if (!location) {
        report_missing(name, kind.view());
        return 0;
    }
    const s32 number = create_script(owner, location.item, location.entry, 0, 0);
    if (number != 0) {
        for (s32 value : args) push_argument(number, value);
    }
    return number;
}

s32 ScriptSystem::start_for(int slot, EntityRef owner, Name8 name, Name8 kind, std::initializer_list<s32> args) {
    const s32 number = start(owner, name, kind, args);
    if (ScriptInstance* script = scripts_.find(number)) script->player = slot;
    return number;
}

void ScriptSystem::report_missing(Name8 name, std::string_view kind) {
    std::string text = name.str() + (kind.empty() ? "" : " " + std::string(kind));
    if (std::find(missing_.begin(), missing_.end(), text) != missing_.end()) return;
    // Common: passages between levels and many surfaces have none, and the original says nothing.
    SH_LOG_INFO(SCRIPT, "there is no loaded script %s", text.c_str());
    missing_.push_back(std::move(text));
}

// The original ran out of memory; levels stay below a few hundred of each. Only a mistake in a script gets here.
// The command that wanted one more ends its script with an error (script_lua.cpp).
bool ScriptSystem::full(std::size_t count, std::size_t most, const char* what) {
    if (count < most) return false;
    if (too_many_ == nullptr) SH_LOG_DEBUG(SCRIPT, "there are %zu %s, no more", count, what);
    too_many_ = what;
    return true;
}

s32 ScriptSystem::create_script(EntityRef owner, s32 item, s32 entry, s32 pc, s32 parent) {
    auto lists = world_.script_lists(owner);
    if (!lists) {
        SH_LOG_WARN(SCRIPT, "a script was started on an object that does not exist");
        return 0;
    }
    if (full(scripts_.count(), kMostScripts, "scripts")) return 0;
    const s32 number = scripts_.create();
    ScriptInstance& script = scripts_[number];
    script.prev = last_script_;
    if (last_script_ != 0) {
        scripts_[last_script_].next = number;
    } else {
        first_script_ = number;
    }
    last_script_ = number;

    s32& first = parent == 0 ? lists->first_script : scripts_[parent].first_child;
    if (first != 0) scripts_[first].prev_sibling = number;
    script.next_sibling = first;
    first = number;

    script.parent = parent;
    script.module = item;
    script.entry = entry;
    script.pc = pc < kCommonCode ? library_.item(item).entries[static_cast<std::size_t>(entry)].start + pc : pc;
    script.owner = owner;
    const int slot = world_.player_slot_of(owner);
    script.player = slot >= 0 ? slot : running_ != nullptr ? running_->player : -1;
    for (const Scene& scene : scenes_) {
        if (scene.owner == owner) script.player = scene.player;
    }
    library_.acquire(item);
    return number;
}

void ScriptSystem::push_argument(s32 script, s32 value) {
    scripts_[script].values.push_back({value, StackValue::RefKind::None, 0, 0});
    // Who touched, shot or met the object is an argument of most events: the script is about that player.
    const int slot = world_.player_slot_of(EntityRef(value));
    if (slot >= 0) scripts_[script].player = slot;
}

void ScriptSystem::free_script(s32 number) {
    if (cursor_ == number) cursor_ = scripts_[number].next;
    ScriptInstance& script = scripts_[number];
    if (script.next != 0) {
        scripts_[script.next].prev = script.prev;
    } else {
        last_script_ = script.prev;
    }
    if (script.prev != 0) {
        scripts_[script.prev].next = script.next;
    } else {
        first_script_ = script.next;
    }

    if (script.next_sibling != 0) scripts_[script.next_sibling].prev_sibling = script.prev_sibling;
    if (script.prev_sibling != 0) {
        scripts_[script.prev_sibling].next_sibling = script.next_sibling;
    } else if (script.parent != 0) {
        scripts_[script.parent].first_child = script.next_sibling;
    } else if (auto lists = world_.script_lists(script.owner)) {
        lists->first_script = script.next_sibling;
    }
    while (script.first_child != 0) free_script(script.first_child);
    while (script.first_trigger != 0) free_trigger(script.first_trigger);
    library_.release(script.module);
    if (number == running_number_) {
        running_ = nullptr;
        running_number_ = 0;
    }
    scripts_.free(number);
}

s32 ScriptSystem::number_of(const ScriptInstance& script) const {
    if (running_ == &script) return running_number_;
    for (s32 number = first_script_; number != 0; number = scripts_[number].next) {
        if (&scripts_[number] == &script) return number;
    }
    return 0;
}

ScriptInstance* ScriptSystem::find_running(EntityRef owner, Name8 name) {
    const auto lists = world_.script_lists(owner);
    if (!lists) return nullptr;
    const auto search = [&](auto&& recurse, s32 number) -> ScriptInstance* {
        for (; number != 0; number = scripts_[number].next_sibling) {
            if (scripts_[number].name == name) return &scripts_[number];
            if (ScriptInstance* found = recurse(recurse, scripts_[number].first_child)) return found;
        }
        return nullptr;
    };
    return search(search, lists->first_script);
}

// --- Triggers and events -----------------------------------------------------------------------------------------

s32 ScriptSystem::create_trigger(EntityRef owner, s32 item, s32 entry, s32 pc, s32 script, s32 event) {
    auto lists = world_.script_lists(owner);
    if (!lists || full(triggers_.count(), kMostScripts, "triggers")) return 0;
    const s32 number = triggers_.create();
    Trigger& trigger = triggers_[number];
    if (lists->first_trigger != 0) triggers_[lists->first_trigger].prev = number;
    trigger.next = lists->first_trigger;
    lists->first_trigger = number;
    trigger.event = event;
    trigger.module = item;
    trigger.entry = entry;
    trigger.pc = pc;
    trigger.owner = owner;
    if (event > 0xFFFF) {
        if (first_global_trigger_ != 0) triggers_[first_global_trigger_].prev_global = number;
        trigger.next_global = first_global_trigger_;
        first_global_trigger_ = number;
    }
    if (script != 0) {
        s32& first = scripts_[script].first_trigger;
        trigger.script = script;
        if (first != 0) triggers_[first].prev_of_script = number;
        trigger.next_of_script = first;
        first = number;
    }
    library_.acquire(item);
    return number;
}

void ScriptSystem::free_trigger(s32 number) {
    const Trigger trigger = triggers_[number];
    if (trigger.event > 0xFFFF) {
        if (trigger.next_global != 0) triggers_[trigger.next_global].prev_global = trigger.prev_global;
        if (trigger.prev_global != 0) {
            triggers_[trigger.prev_global].next_global = trigger.next_global;
        } else {
            first_global_trigger_ = trigger.next_global;
        }
    }
    if (trigger.next != 0) triggers_[trigger.next].prev = trigger.prev;
    if (trigger.prev != 0) {
        triggers_[trigger.prev].next = trigger.next;
    } else if (auto lists = world_.script_lists(trigger.owner)) {
        lists->first_trigger = trigger.next;
    }
    if (trigger.script != 0) {
        if (trigger.next_of_script != 0) triggers_[trigger.next_of_script].prev_of_script = trigger.prev_of_script;
        if (trigger.prev_of_script != 0) {
            triggers_[trigger.prev_of_script].next_of_script = trigger.next_of_script;
        } else {
            scripts_[trigger.script].first_trigger = trigger.next_of_script;
        }
    }
    library_.release(trigger.module);
    triggers_.free(number);
}

void ScriptSystem::fire(s32 number, std::span<const s32> args) {
    Trigger& trigger = triggers_[number];
    if ((trigger.flags & kTriggerDisabled) != 0 && trigger.pause_count != 0) return;
    const s32 script = create_script(trigger.owner, trigger.module, trigger.entry, trigger.pc, 0);
    if (script == 0) return;
    for (s32 value : args) push_argument(script, value);
    scripts_[script].pause_count = trigger.pause_count;
    if (trigger.pause_count != 0) trigger.flags |= kTriggerDisabled;
    if ((trigger.flags & kTriggerKeep) == 0) free_trigger(number);
}

void ScriptSystem::raise_event(EntityRef object, s32 event, s32 arg) {
    if (arg != 0) {
        raise_event(object, event, std::span(&arg, 1));
    } else {
        raise_event(object, event, std::span<const s32>{});
    }
}

void ScriptSystem::raise_event(EntityRef object, s32 event, std::span<const s32> args) {
    if (on_event) on_event(object, event, args);
    const bool global = event > 0xFFFF;
    s32 number = first_global_trigger_;
    if (!global) {
        const auto lists = world_.script_lists(object);
        if (!lists) return;
        number = lists->first_trigger;
    }
    while (number != 0) {
        const Trigger& trigger = triggers_[number];
        const s32 next = global ? trigger.next_global : trigger.next;
        if (trigger.event == event && trigger.pause_count == 0) fire(number, args);
        number = next;
    }
}

// --- Messages ----------------------------------------------------------------------------------------------------

void ScriptSystem::send_message(EntityRef receiver, EntityRef sender, s32 type, std::span<const s32> args) {
    if (on_message) on_message(receiver, sender, type, args);
    auto lists = world_.script_lists(receiver);
    if (!lists || full(messages_.count(), kMostScripts, "messages")) return;
    const s32 number = messages_.create();
    Message& message = messages_[number];
    if (lists->first_message != 0) messages_[lists->first_message].prev = number;
    message.next = lists->first_message;
    lists->first_message = number;
    message.sender = sender;
    message.type = type;
    for (s32 value : args) {
        if (message.count < static_cast<s32>(std::size(message.args))) message.args[message.count++] = value;
    }
    raise_event(receiver, 0);
}

s32 ScriptSystem::oldest_message(EntityRef object) {
    const auto lists = world_.script_lists(object);
    if (!lists || lists->first_message == 0) return 0;
    s32 number = lists->first_message;
    while (messages_[number].next != 0) number = messages_[number].next;
    return number;
}

void ScriptSystem::free_message(s32 number) {
    // The owner is not recorded, as in the original: the caller frees the oldest one of an object.
    const Message message = messages_[number];
    if (message.next != 0) messages_[message.next].prev = message.prev;
    if (message.prev != 0) messages_[message.prev].next = message.next;
    messages_.free(number);
}

void ScriptSystem::remove_object(EntityRef object) {
    auto lists = world_.script_lists(object);
    if (!lists) return;
    std::erase_if(scenes_, [&](const Scene& scene) { return scene.owner == object; });
    while (lists->first_script != 0) free_script(lists->first_script);
    while (lists->first_trigger != 0) free_trigger(lists->first_trigger);
    while (lists->first_message != 0) {
        const s32 next = messages_[lists->first_message].next;
        free_message(lists->first_message);
        lists->first_message = next;
    }
}

// --- Running -----------------------------------------------------------------------------------------------------

void ScriptSystem::run() {
    library_.deliver_requested();
    cursor_ = first_script_;
    constexpr int kMostTurns =
        50'000;  // a script that ends by starting itself anew would keep this pass going for ever
    for (int turns = 0; cursor_ != 0; ++turns) {
        const s32 number = cursor_;
        if (turns >= kMostTurns) stop_with_error(scripts_[number], "scripts start each other without an end");
        if ((scripts_[number].flags & kScriptStop) == 0) execute(number);
        // free_script() has moved the cursor on when the script is gone. Scripts that were started while it ran are
        // behind it in the list and have their turn in this pass.
        if (cursor_ != number) continue;
        cursor_ = scripts_[number].next;
        if ((scripts_[number].flags & kScriptStop) != 0) free_script(number);
    }
}

void ScriptSystem::execute(s32 number) {
    ScriptInstance& script = scripts_[number];
    if (script.pause_count != 0) return;
    if ((script.flags & kScriptWaiting) != 0) {
        if (--script.wait_frames > 0) return;
        // The original runs the command `wait` a second time here, which clears the flag and goes on.
        script.flags &= ~kScriptWaiting;
    }
    running_ = &script;
    running_number_ = number;
    subject_ = script.subject ? script.subject : script.owner;

    // A turn is a few calls: one more for every subroutine and jump into other code. Without any end it would hang.
    constexpr int kMaxCalls = 20000;
    int calls = 0;
    while (running_ != nullptr) {
        if (++calls > kMaxCalls) {
            stop_with_error(script, "jumps from code to code without an end");
            break;
        }
        if (!push_code(script)) break;
        lua_State* L = lua_->raw();
        lua_pushinteger(L, script.owner.id);
        lua_rawgetp(L, LUA_REGISTRYINDEX, this);  // `s`
        const ScriptItem& item = library_.item(script.module);
        const std::string what = "script " + (script.entry < static_cast<s32>(item.entries.size())
                                                  ? item.entries[static_cast<std::size_t>(script.entry)].name.str()
                                                  : std::string("?"));
        if (!lua_->call_stack(2, 1, what)) {
            // An error of the script itself, already in the log: only this script ends.
            ++errors_;
            if (running_ != nullptr) script.flags |= kScriptStop;
            break;
        }
        const bool go_on = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        if (!go_on) break;
    }
    running_ = nullptr;
    running_number_ = 0;
    subject_ = {};
    pc_base_ = 0;
}

void ScriptSystem::stop_with_error(ScriptInstance& script, const std::string& what) {
    ++errors_;
    const ScriptItem& item = library_.item(script.module);
    const std::string name = script.entry < static_cast<s32>(item.entries.size())
                                 ? item.entries[static_cast<std::size_t>(script.entry)].name.str()
                                 : "?";
    SH_LOG_ERROR(SCRIPT, "script %s of %s/%s at %d: %s; it is stopped", name.c_str(),
                 library_.module(item.module).name.c_str(), item.name.str().c_str(), script.pc, what.c_str());
    script.flags |= kScriptStop;
}

int ScriptSystem::player_slot(const ScriptInstance& script) const {
    if (script.player >= 0 && world_.player(script.player).connected != 0) return script.player;
    const EntityRef object = script.owner;
    if (const Actor* actor = world_.actor(object)) return world_.nearest_player(actor->pos);
    if (const TaggedObject* tagged = world_.tagged_object(object)) return world_.nearest_player(tagged->pos);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (world_.player(slot).connected != 0) return slot;
    }
    return 0;
}

// A script that takes the controls from the nearest player begins a scene with him. Everything its object does is about
// this player until the end, whoever comes nearer meanwhile: otherwise the controls go back to somebody else.
void ScriptSystem::note_scene(const FieldInfo& field, s32 value) {
    if (running_ == nullptr || field.owner != StructId::PlayerState ||
        field.offset != offsetof(PlayerState, controls_locked)) {
        return;
    }
    const EntityRef owner = running_->owner;
    std::erase_if(scenes_, [&](const Scene& scene) { return scene.owner == owner; });
    if (value == 0) return;
    running_->player = player_slot(*running_);
    // The game and the levels do more than one thing at a time.
    if (owner.kind() == EntityKind::Actor || owner.kind() == EntityKind::TaggedObject)
        scenes_.push_back({owner, running_->player});
}

s32 ScriptSystem::label_offset(const Call& call, int index) const {
    const s32 given = call.arg(index);
    if (given >= kCommonCode) return given;
    const s32 target = given + pc_base_;
    if (target >= kCommonCode) return target;
    return target - library_.item(call.script.module).entries[static_cast<std::size_t>(call.script.entry)].start;
}

// --- Fields by name ----------------------------------------------------------------------------------------------

const FieldInfo* ScriptSystem::resolve(const Member& member, World::Record& record, int slot) {
    const FieldInfo* field = member.fields[static_cast<std::size_t>(record.type)];
    if (field != nullptr) return field;
    if (record.type == StructId::GameState) {
        // What the original kept once in its game structure and the port keeps for each player.
        field = member.fields[static_cast<std::size_t>(StructId::PlayerState)];
        if (field != nullptr) record = {StructId::PlayerState, &world_.player(slot)};
        return field;
    }
    // Code written for one kind of object that runs on another (some scripts run on into the next one): the same place
    // in the original's structure.
    for (const FieldInfo* other : member.fields) {
        if (other != nullptr && other->original_offset >= 0) return find_field_at(record.type, other->original_offset);
    }
    return nullptr;
}

bool ScriptSystem::read_member(EntityRef object, std::string_view name, int slot, s32& value) {
    const auto number = member_numbers_.find(name);
    World::Record record = world_.record(object);
    value = 0;
    if (!record || number == member_numbers_.end()) return false;
    const FieldInfo* field = resolve(members_[static_cast<std::size_t>(number->second)], record, slot);
    if (field == nullptr) return false;
    value = read_field(record.data, *field);
    return true;
}

bool ScriptSystem::write_member(EntityRef object, std::string_view name, int slot, s32 value) {
    const auto number = member_numbers_.find(name);
    World::Record record = world_.record(object);
    if (!record || number == member_numbers_.end()) return false;
    const FieldInfo* field = resolve(members_[static_cast<std::size_t>(number->second)], record, slot);
    if (field == nullptr) return false;
    write_field(record.data, *field, value);
    return true;
}

void ScriptSystem::store(const StackValue& variable, StackValue& entry, s32 value) {
    switch (variable.kind) {
        case StackValue::RefKind::None:
            entry.value = value;
            break;
        case StackValue::RefKind::Field: {
            if (variable.slot < 0) break;
            const FieldInfo& field = fields()[static_cast<std::size_t>(variable.slot)];
            World::Record record = world_.record(EntityRef(variable.object));
            if (!record) break;
            if (field.owner == StructId::PlayerState) {
                record = {StructId::PlayerState, &world_.player(running_ != nullptr ? player_slot(*running_) : 0)};
            }
            write_field(record.data, field, value);
            note_scene(field, value);
            break;
        }
        case StackValue::RefKind::Stack: {
            ScriptInstance* script = scripts_.find(variable.object);
            if (script != nullptr && variable.slot < static_cast<s32>(script->values.size())) {
                script->values[static_cast<std::size_t>(variable.slot)].value = value;
            }
            break;
        }
    }
}

// --- State -------------------------------------------------------------------------------------------------------

namespace {

struct RecordSync {
    StateIo& io;

    void operator()(ScriptInstance& r) {
        io.sync(r.next);
        io.sync(r.prev);
        io.sync(r.next_sibling);
        io.sync(r.prev_sibling);
        io.sync(r.parent);
        io.sync(r.first_child);
        io.sync(r.first_trigger);
        io.sync(r.calls);
        u32 count = static_cast<u32>(r.values.size());
        io.sync(count);
        if (io.is_loading()) r.values.resize(io.ok() && count < 0x10000 ? count : 0);
        for (StackValue& value : r.values) {
            io.sync(value.value);
            io.sync(value.kind);
            io.sync(value.object);
            io.sync(value.slot);
        }
        io.sync(r.module);
        io.sync(r.entry);
        io.sync(r.pc);
        io.sync(r.wait_frames);
        io.sync(r.pause_count);
        io.sync(r.owner);
        io.sync(r.name);
        io.sync(r.result);
        io.sync(r.subject);
        io.sync(r.flags);
        io.sync(r.player);
    }
    void operator()(Trigger& r) {
        for (s32* value : {&r.next, &r.prev, &r.next_global, &r.prev_global, &r.next_of_script, &r.prev_of_script,
                           &r.script, &r.module, &r.entry, &r.pc}) {
            io.sync(*value);
        }
        io.sync(r.pause_count);
        io.sync(r.owner);
        io.sync(r.event);
        io.sync(r.flags);
    }
    void operator()(Message& r) {
        io.sync(r.next);
        io.sync(r.prev);
        io.sync(r.sender);
        io.sync(r.type);
        io.sync(r.count);
        io.sync(r.args);
    }
};

template <class T>
void sync_pool(StateIo& io, NumberedPool<T>& pool) {
    io.section();
    u32 count = static_cast<u32>(pool.records().size());
    io.sync(count);
    if (io.is_loading()) {
        pool.records().clear();
        pool.records().resize(io.ok() && count < 0x100000 ? count : 0);
    }
    u32 number = 0;
    for (T& record : pool.records()) {
        io.part(number++);
        io.sync(record.in_use);
        if (record.in_use != 0) RecordSync{io}(record);
    }
    io.section();
    io.sync(pool.free_list());
}

}  // namespace

void ScriptSystem::sync(StateIo& io) {
    sync_pool(io, scripts_);
    sync_pool(io, triggers_);
    sync_pool(io, messages_);
    io.section();
    io.sync(first_script_);
    io.sync(last_script_);
    io.sync(first_global_trigger_);
    u32 count = static_cast<u32>(shared_values_.size());
    io.sync(count);
    if (io.is_loading()) shared_values_.assign(io.ok() && count < 0x10000 ? count : 0, {});
    for (SharedValue& shared : shared_values_) {
        io.sync(shared.name);
        io.sync(shared.number);
        io.sync(shared.level_id);
        io.sync(shared.value);
    }
    count = static_cast<u32>(arrays_.size());
    io.sync(count);
    if (io.is_loading()) arrays_.assign(io.ok() && count < 0x10000 ? count : 0, {});
    for (ScriptArray& array : arrays_) {
        io.sync(array.id);
        io.sync(array.values);
    }
    io.sync(next_array_id_);
    count = static_cast<u32>(scenes_.size());
    io.sync(count);
    if (io.is_loading()) scenes_.assign(io.ok() && count < 0x10000 ? count : 0, {});
    for (Scene& scene : scenes_) {
        io.sync(scene.owner);
        io.sync(scene.player);
    }
    library_.sync(io);
}

}  // namespace blasto
