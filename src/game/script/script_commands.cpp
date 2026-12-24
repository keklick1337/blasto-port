#include "game/script/script_commands.h"

#include "engine/log/sh_log.h"
#include "game/script/script_system.h"
#include "game/world.h"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace blasto {
namespace {

// --- Scripts -----------------------------------------------------------------------------------------------------

// spawn, spawn_sibling, spawn_child: a label or a script's name, then the arguments of the new script.  // [800647C0]
void spawn(Call& call, s32 parent) {
    ScriptSystem& scripts = call.world.scripts();
    s32 number = 0;
    if (call.is_text(0)) {
        const auto location = scripts.library().find_script(call.name(0));
        if (!location) {
            SH_LOG_WARN(SCRIPT, "%s: there is no loaded script %s", call.info.name.data(), call.name(0).str().c_str());
            return;
        }
        number = scripts.create_script(call.subject, location.item, location.entry, 0, parent);
    } else {
        number = scripts.create_script(call.subject, call.script.module, call.script.entry,
                                       scripts.label_offset(call, 0), parent);
    }
    if (number == 0) return;
    ScriptInstance& started = scripts.scripts()[number];
    started.subject = call.script.subject;
    if (started.player < 0) started.player = call.script.player;
    for (int i = 1; i < call.count(); ++i) scripts.push_argument(number, call.arg(i));
}

// [80064484]
void add_trigger(Call& call, bool while_running) {
    ScriptSystem& scripts = call.world.scripts();
    const s32 owner_script = while_running ? scripts.number_of(call.script) : 0;
    s32 number = 0;
    if (call.is_text(0)) {
        const auto location = scripts.library().find_script(call.name(0));
        if (!location) {
            SH_LOG_WARN(SCRIPT, "%s: there is no loaded script %s", call.info.name.data(), call.name(0).str().c_str());
            return;
        }
        number = scripts.create_trigger(call.subject, location.item, location.entry, 0, owner_script, call.arg(1));
    } else {
        number = scripts.create_trigger(call.subject, call.script.module, call.script.entry,
                                        scripts.label_offset(call, 0), owner_script, call.arg(1));
    }
    if (number != 0 && call.count() == 3 && (call.arg(2) & 1) != 0) scripts.triggers()[number].flags |= kTriggerKeep;
}

// [80065AC4]
void remove_trigger(Call& call) {
    ScriptSystem& scripts = call.world.scripts();
    const s32 event = call.arg(0);
    const auto lists = call.world.script_lists(call.subject);
    if (!lists) return;
    // With a script's name the original compares with a value left over from an earlier command, so nothing matches.
    if (call.is_text(1)) return;
    const s32 target = call.count() == 1 ? 0 : scripts.label_offset(call, 1);
    const bool global = event > 0xFFFF;
    s32 number = global ? scripts.first_global_trigger() : lists->first_trigger;
    while (number != 0) {
        const Trigger& trigger = scripts.triggers()[number];
        const s32 next = global ? trigger.next_global : trigger.next;
        // Target 0, also the first address of the script itself, stands for all.
        const bool code = target == 0 || (trigger.pc == target && trigger.module == call.script.module);
        if (code && trigger.event == event && trigger.owner == call.subject) scripts.free_trigger(number);
        number = next;
    }
}

// The scripts of a list and their children, except the running one.  // [800656DC, 80065744]
void change_script_pause(Call& call, s32 number, int change) {
    ScriptSystem& scripts = call.world.scripts();
    for (; number != 0; number = scripts.scripts()[number].next_sibling) {
        ScriptInstance& script = scripts.scripts()[number];
        if (&script != &call.script) script.pause_count = static_cast<u16>(script.pause_count + change);
        if (change < 0 && static_cast<s16>(script.pause_count) < 0) script.pause_count = 0;
        change_script_pause(call, script.first_child, change);
    }
}

constexpr s32 kEventRemoved = 0x2B;

// [800657C0]
void pause_triggers(Call& call) {
    ScriptSystem& scripts = call.world.scripts();
    const auto lists = call.world.script_lists(call.subject);
    if (!lists) return;
    for (s32 number = lists->first_trigger; number != 0; number = scripts.triggers()[number].next) {
        Trigger& trigger = scripts.triggers()[number];
        if (trigger.event != kEventRemoved) ++trigger.pause_count;
        if (call.count() == 1 && call.arg(0) == 1) trigger.flags |= kTriggerDisabled;
    }
}

// [8006581C]
void resume_triggers(Call& call) {
    ScriptSystem& scripts = call.world.scripts();
    const auto lists = call.world.script_lists(call.subject);
    if (!lists) return;
    for (s32 number = lists->first_trigger; number != 0; number = scripts.triggers()[number].next) {
        Trigger& trigger = scripts.triggers()[number];
        trigger.flags &= ~kTriggerDisabled;
        --trigger.pause_count;
        if (static_cast<s16>(trigger.pause_count) < 0) trigger.pause_count = 0;
    }
}

void register_control(CommandTable& commands) {
    commands.bind("spawn", [](Call& call) { spawn(call, 0); });
    commands.bind("spawn_sibling", [](Call& call) { spawn(call, call.script.parent); });
    commands.bind("spawn_child", [](Call& call) { spawn(call, call.world.scripts().number_of(call.script)); });
    commands.bind("on_event", [](Call& call) { add_trigger(call, false); });
    commands.bind("on_event_while_running", [](Call& call) { add_trigger(call, true); });
    commands.bind("remove_trigger", remove_trigger);
    commands.bind("remove_all_triggers", [](Call& call) {
        ScriptSystem& scripts = call.world.scripts();
        const auto lists = call.world.script_lists(call.subject);
        if (!lists) return;
        for (s32 number = lists->first_trigger; number != 0;) {
            const s32 next = scripts.triggers()[number].next;
            if (scripts.triggers()[number].event != kEventRemoved) scripts.free_trigger(number);
            number = next;
        }
    });
    commands.bind("pause_triggers", pause_triggers);
    commands.bind("resume_triggers", resume_triggers);
    commands.bind("pause_scripts", [](Call& call) {
        if (const auto lists = call.world.script_lists(call.subject)) change_script_pause(call, lists->first_script, 1);
        pause_triggers(call);
    });
    commands.bind("resume_scripts", [](Call& call) {
        if (const auto lists = call.world.script_lists(call.subject))
            change_script_pause(call, lists->first_script, -1);
        resume_triggers(call);
    });
    commands.bind("pause_script", [](Call& call) {
        if (ScriptInstance* found = call.world.scripts().find_running(call.subject, call.name(0))) ++found->pause_count;
    });
    commands.bind("resume_script", [](Call& call) {
        ScriptInstance* found = call.world.scripts().find_running(call.subject, call.name(0));
        if (found == nullptr) return;
        --found->pause_count;
        if (static_cast<s16>(found->pause_count) < 0) found->pause_count = 0;
    });
    commands.bind("stop_script", [](Call& call) {
        ScriptInstance* found = call.world.scripts().find_running(call.subject, call.name(0));
        if (found != nullptr) found->flags |= kScriptStop;
    });
    commands.bind("stop_parent", [](Call& call) {
        if (ScriptInstance* parent = call.world.scripts().scripts().find(call.script.parent))
            parent->flags |= kScriptStop;
    });
    commands.bind("stop_other_scripts", [](Call& call) {
        ScriptSystem& scripts = call.world.scripts();
        const auto lists = call.world.script_lists(call.script.owner);
        if (!lists) return;
        for (s32 number = lists->first_script; number != 0; number = scripts.scripts()[number].next_sibling) {
            if (number != scripts.number_of(call.script)) scripts.scripts()[number].flags |= kScriptStop;
        }
    });
    commands.bind("set_script_name", [](Call& call) { call.script.name = call.name(0); });
    commands.bind("signal_script", [](Call& call) {
        ScriptInstance* found = call.world.scripts().find_running(call.subject, call.name(0));
        if (found != nullptr) found->flags |= kScriptSignalled;
        call.result(found != nullptr ? 1 : 0);
    });
    commands.bind("signal_parent_script", [](Call& call) {
        ScriptInstance* parent = call.world.scripts().scripts().find(call.script.parent);
        if (parent != nullptr) parent->flags |= kScriptSignalled;
    });
    commands.bind("take_signal", [](Call& call) {
        call.result((call.script.flags & kScriptSignalled) != 0 ? -1 : 0);
        call.script.flags &= ~kScriptSignalled;
    });
    commands.bind("wait_signal", [](Call& call) {
        if ((call.script.flags & kScriptSignalled) == 0) return call.wait();
        call.script.flags &= ~kScriptSignalled;
    });
    // The translator writes the address behind the command into s.pc, so unlike the original's this one is not run
    // again after the wait: ScriptSystem::execute() clears the flag.  // [800643E4]
    commands.bind("wait", [](Call& call) {
        const s16 frames = static_cast<s16>(std::min(call.arg(0), 0x7FFF));
        call.script.wait_frames = frames;
        if (frames == 0) return;
        call.script.flags |= kScriptWaiting;
        call.wait();
    });
}

// --- Events and messages -----------------------------------------------------------------------------------------

void register_messages(CommandTable& commands) {
    commands.bind("raise_event", [](Call& call) {
        s32 args[kMaxCommandArgs];
        const int count = std::max(call.count() - 1, 0);
        for (int i = 0; i < count; ++i) args[i] = call.arg(i + 1);
        call.world.scripts().raise_event(call.subject, call.arg(0),
                                         std::span<const s32>(args, static_cast<std::size_t>(count)));
    });
    commands.bind("send_message", [](Call& call) {
        s32 args[kMaxCommandArgs];
        const int count = std::max(call.count() - 2, 0);
        for (int i = 0; i < count; ++i) args[i] = call.arg(i + 2);
        call.world.scripts().send_message(call.ref(0), call.script.owner, call.arg(1),
                                          std::span<const s32>(args, static_cast<std::size_t>(count)));
    });
    // [80064B30]: every actor, a parent before its children
    commands.bind("broadcast_message", [](Call& call) {
        s32 args[kMaxCommandArgs];
        const int count = std::max(call.count() - 2, 0);
        for (int i = 0; i < count; ++i) args[i] = call.arg(i + 2);
        World& world = call.world;
        const auto walk = [&](auto&& recurse, EntityRef first) -> void {
            for (Actor* actor = world.actor(first); actor != nullptr; actor = world.actor(actor->next_sibling)) {
                if (actor->message_kind == call.arg(0)) {
                    world.scripts().send_message(actor->self, call.script.owner, call.arg(1),
                                                 std::span<const s32>(args, static_cast<std::size_t>(count)));
                }
                recurse(recurse, actor->first_child);
            }
        };
        walk(walk, world.game().root_actors);
    });
    commands.bind("wait_message", [](Call& call) {
        if (call.world.scripts().oldest_message(call.script.owner) == 0) call.wait();
    });
    commands.bind("receive_message", [](Call& call) {
        ScriptSystem& scripts = call.world.scripts();
        const s32 number = scripts.oldest_message(call.script.owner);
        if (number == 0) return call.result(0);
        const Message& message = scripts.messages()[number];
        // Who touched, shot or met the object: the script is about that player, as with the arguments of an event.
        int about = call.world.player_slot_of(message.sender);
        for (s32 i = 0; i < message.count && about < 0; ++i) about = call.world.player_slot_of(EntityRef(message.args[i]));
        if (about >= 0) call.script.player = about;
        call.out(0, message.type);
        for (int i = 0; i < static_cast<int>(std::size(message.args)); ++i) call.out(i + 1, message.args[i]);
        call.result(-1);
        auto lists = call.world.script_lists(call.script.owner);
        if (lists->first_message == number) lists->first_message = 0;  // the oldest is the last of the list
        scripts.free_message(number);
    });
}

// --- Shared values -----------------------------------------------------------------------------------------------

constexpr s32 kEventSharedValue = 0x1002C;
constexpr std::size_t kMaxSharedValues = 220;

s16 level_id_of(Call& call, EntityRef ref) {
    const LevelInstance* level = call.world.level(ref);
    if (level == nullptr) level = call.world.level(call.world.first_level());
    return shared_level_id(level != nullptr ? level->level_id : call.world.game().level_id);
}

SharedValue* find_shared(Call& call, EntityRef level) {
    const s16 level_id = level_id_of(call, level);
    for (SharedValue& shared : call.world.scripts().shared_values()) {
        if (shared.name == call.name(0) && shared.number == call.arg(1) && shared.level_id == level_id) return &shared;
    }
    return nullptr;
}

void create_shared(Call& call, EntityRef level) {
    call.world.scripts().raise_event({}, kEventSharedValue, call.arg(2));
    std::vector<SharedValue>& values = call.world.scripts().shared_values();
    if (values.size() >= kMaxSharedValues) {
        SH_LOG_WARN(SCRIPT, "no room for the shared value %s", call.name(0).str().c_str());
        return;
    }
    values.push_back({call.name(0), static_cast<s16>(call.arg(1)), level_id_of(call, level), call.arg(2)});
}

void set_shared(Call& call, EntityRef level) {
    SharedValue* shared = find_shared(call, level);
    call.result(shared != nullptr ? 1 : 0);
    if (shared == nullptr) return;
    shared->value = call.arg(2);
    call.world.scripts().raise_event({}, kEventSharedValue, call.arg(2));
}

void get_shared(Call& call, EntityRef level) {
    const SharedValue* shared = find_shared(call, level);
    call.result(shared != nullptr ? 1 : 0);
    if (shared != nullptr) call.out(2, shared->value);
}

EntityRef level_of_actor(Call& call) {
    const Actor* actor = call.world.actor(call.subject);
    return actor != nullptr ? actor->level : EntityRef{};
}
EntityRef level_of_surface(Call& call) {
    const TaggedObject* object = call.world.tagged_object(call.subject);
    return object != nullptr ? object->level : EntityRef{};
}

void register_values(CommandTable& commands) {
    commands.bind("create_shared_value", [](Call& call) { create_shared(call, level_of_actor(call)); });
    commands.bind("set_shared_value", [](Call& call) { set_shared(call, level_of_actor(call)); });
    commands.bind("get_shared_value", [](Call& call) { get_shared(call, level_of_actor(call)); });
    commands.bind("create_surface_shared_value", [](Call& call) { create_shared(call, level_of_surface(call)); });
    commands.bind("set_surface_shared_value", [](Call& call) { set_shared(call, level_of_surface(call)); });
    commands.bind("get_surface_shared_value", [](Call& call) { get_shared(call, level_of_surface(call)); });
    commands.bind("set_shared_value_of_self", [](Call& call) { set_shared(call, call.subject); });
    commands.bind("get_shared_value_of_self", [](Call& call) { get_shared(call, call.subject); });

    const auto find_array = [](Call& call) -> ScriptArray* {
        for (ScriptArray& array : call.world.scripts().arrays()) {
            if (array.id == call.arg(0)) return &array;
        }
        return nullptr;
    };
    commands.bind("create_array", [](Call& call) {
        ScriptSystem& scripts = call.world.scripts();
        ScriptArray array;
        array.id = scripts.new_array_id();
        array.values.resize(static_cast<std::size_t>(std::clamp(call.arg(0), 0, 0x10000)));
        call.result(array.id);
        scripts.arrays().push_back(std::move(array));
    });
    commands.bind("free_array", [](Call& call) {
        std::erase_if(call.world.scripts().arrays(), [&](const ScriptArray& array) { return array.id == call.arg(0); });
    });
    commands.bind("get_array", [find_array](Call& call) {
        const ScriptArray* array = find_array(call);
        if (array == nullptr) return;
        const s32 index = call.arg(1);
        const bool inside = index >= 0 && index < static_cast<s32>(array->values.size());
        call.result(inside ? array->values[static_cast<std::size_t>(index)] : 0);
    });
    commands.bind("set_array", [find_array](Call& call) {
        ScriptArray* array = find_array(call);
        if (array == nullptr) return;
        for (int i = 2; i < call.count(); ++i) {
            const s32 index = call.arg(1) + i - 2;
            if (index >= 0 && index < static_cast<s32>(array->values.size())) {
                array->values[static_cast<std::size_t>(index)] = call.arg(i);
            }
        }
    });
    commands.bind("random", [](Call& call) { call.result(call.world.random().below(call.arg(0))); });
}

// --- Modules -----------------------------------------------------------------------------------------------------

s32 module_item_of(Call& call) {
    ScriptLibrary& library = call.world.scripts().mutable_library();
    const s32 module =
        call.text(0).empty() ? library.item(call.script.module).module : library.find_module(call.text(0));
    return library.find_item(module, call.name(1));
}

void register_modules(CommandTable& commands) {
    // The original waits for the disc, and at least until the next frame: the scripts count on that. No longer here.
    commands.bind("load_module_item", [](Call& call) {
        const s32 number = module_item_of(call);
        if (number == 0) {
            SH_LOG_WARN(SCRIPT, "there is no script module item %s/%s", call.name(0).str().c_str(),
                        call.name(1).str().c_str());
            return;
        }
        ScriptItem& item = call.world.scripts().mutable_library().item(number);
        item.unload_when_unused = static_cast<u8>(call.arg(2) & 1);
        if (item.loaded == 1) return;
        item.loaded = kItemRequested;
        call.wait();
    });
    commands.bind("unload_module_item", [](Call& call) {
        const s32 number = module_item_of(call);
        if (number != 0) call.world.scripts().mutable_library().item(number).loaded = 0;
    });
    commands.bind("unload_module", [](Call& call) {
        ScriptLibrary& library = call.world.scripts().mutable_library();
        const s32 number = library.find_module(call.text(0));
        if (number == 0) return;
        for (s32 item : library.module(number).items) {
            if (library.item(item).use_count != 0) return;
        }
        library.module(number).unloaded = 1;
    });
    commands.bind("is_script_loaded",
                  [](Call& call) { call.result(call.world.scripts().library().find_script(call.name(0)) ? 1 : 0); });
}

// --- Objects -----------------------------------------------------------------------------------------------------

void register_objects(CommandTable& commands) {
    commands.bind("get_game", [](Call& call) { call.result(call.world.game().self); });
    commands.bind("find_actor_by_model", [](Call& call) {
        World& world = call.world;
        for (Actor* actor = world.actor(world.game().all_actors); actor != nullptr;
             actor = world.actor(actor->next_actor)) {
            const Model* model = world.model(actor->model);
            if (model != nullptr && actor->being_removed == 0 && model->name == call.name(0))
                return call.result(actor->self);
        }
        call.result(0);
    });
    commands.bind("join_group", [](Call& call, Actor& self) {
        World& world = call.world;
        if (world.group(self.group) == nullptr) {
            bool created = false;
            Group& group = world.find_or_create_group(call.name(0), call.arg(1), &created);
            if (created && !call.name(2).empty()) world.scripts().start(group.self, call.name(2), "COMMON");
            world.join_group(self, group);
        }
        call.result(self.group);
    });
    commands.bind("set_light_color", [](Call& call, Actor& self) {
        for (int i = 0; i < 3; ++i) self.light_color[i] = static_cast<u8>(call.arg(i));
    });
    // [8003ED60]
    commands.bind("get_model_number", [](Call& call, Actor& self) {
        const Model* model = call.world.model(self.model);
        if (model == nullptr) return call.result(2);
        const std::string name = model->name.str();
        const std::size_t digit = name.find_first_of("0123456789");
        call.result(digit == std::string::npos ? 0 : static_cast<s32>(std::strtol(name.c_str() + digit, nullptr, 0)));
    });
    commands.bind("mark_reference_point", [](Call& call, Actor& self) {
        call.world.game().reference_point = self.pos;
        call.world.scripts().raise_event(call.subject, 0x1002B);
    });
    commands.bind("attach_to_bone", [](Call& call, Actor& self) {
        if (Actor* holder = call.world.actor(call.ref(0))) {
            if (call.arg(2) == 0) {
                holder->gun_bone = call.arg(1);
                holder->gun = call.subject;
            } else {
                holder->jetpack_bone = call.arg(1);
                holder->jetpack = call.subject;
            }
        }
        self.has_own_matrix = static_cast<s16>(call.arg(0) != 0 ? 1 : 0);
    });
    commands.bind("shake_camera", [](Call& call) { call.world.emit(EventType::ShakeCamera).args[0] = call.arg(0); });
    commands.bind("set_rumble", [](Call& call) {
        Event& event = call.world.emit(EventType::Rumble);
        event.player = static_cast<s16>(call.player_slot());
        event.args = {call.player_slot(), call.arg(0)};
    });
    for (const char* name : {"no_operation_90", "no_operation_109", "no_operation_113", "no_operation_114",
                             "no_operation_115", "debug_print", "debug_print_value"}) {
        commands.bind(name, [](Call&) {});
    }
}

}  // namespace

s16 shared_level_id(s32 level_id) {
    switch (level_id) {
        case 8:
        case 9:
            return 7;
        case 0x17:
        case 0x18:
        case 0x15:
        case 0xE:
            return 0x11;
        default:
            return static_cast<s16>(level_id);
    }
}

void register_script_commands(World& world) {
    CommandTable& commands = world.scripts().commands();
    register_control(commands);
    register_messages(commands);
    register_values(commands);
    register_modules(commands);
    register_objects(commands);
}

}  // namespace blasto
