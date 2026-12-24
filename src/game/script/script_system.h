#pragma once

#include "game/script/commands.h"
#include "game/script/script_library.h"
#include "game/state/script_state.h"

#include <deque>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct lua_State;
namespace sh::script {
class State;
}

namespace blasto {

// Records that refer to each other by number: 1 = first, 0 = none. References stay valid while others are added.
template <class T>
class NumberedPool {
public:
    s32 create() {
        s32 number;
        if (!free_.empty()) {
            number = free_.back();
            free_.pop_back();
        } else {
            records_.emplace_back();
            number = static_cast<s32>(records_.size());
        }
        T& record = (*this)[number];
        record = T{};
        record.in_use = 1;
        return number;
    }
    void free(s32 number) {
        (*this)[number] = T{};
        free_.push_back(number);
    }
    T& operator[](s32 number) { return records_[static_cast<std::size_t>(number - 1)]; }
    const T& operator[](s32 number) const { return records_[static_cast<std::size_t>(number - 1)]; }
    // Null for 0 and for a free record.
    T* find(s32 number) {
        if (number <= 0 || number > static_cast<s32>(records_.size())) return nullptr;
        T& record = (*this)[number];
        return record.in_use != 0 ? &record : nullptr;
    }
    std::size_t count() const { return records_.size() - free_.size(); }
    std::deque<T>& records() { return records_; }
    std::vector<s32>& free_list() { return free_; }

private:
    std::deque<T> records_;
    std::vector<s32> free_;
};

// Runs the scripts of a world with the rules of the original's interpreter (pathkern.c). Everything that changes is
// plain data in here and in the objects' lists; Lua holds only the code.
class ScriptSystem {
public:
    explicit ScriptSystem(World& world);
    ~ScriptSystem();
    ScriptSystem(const ScriptSystem&) = delete;
    ScriptSystem& operator=(const ScriptSystem&) = delete;

    CommandTable& commands() { return commands_; }
    const CommandTable& commands() const { return commands_; }

    // Reads scripts/<module>/module.lua of the converted modules, then scripts/core/*.lua and scripts/mods/*.lua. The
    // world calls it once, after the parts of the game bound their commands. False when no module was found.
    bool load_library();
    const ScriptLibrary& library() const { return library_; }
    // Reads the Lua file of every script of every item; returns the errors. For tests and mod tools: the game reads a
    // file when a script of it first runs.
    std::vector<std::string> compile_all();

    // --- For the C++ code of the game ---------------------------------------------------------------------------

    // Starts a script on an object by its name. Returns its number, 0 when there is no such script. The new script runs
    // for the first time in the same tick when it is started before or during the scripts' phase.  // [80062D60]
    s32 start(EntityRef owner, Name8 name, Name8 kind = {}, std::initializer_list<s32> args = {});
    // The same about one player: what the script calls `player` is he, whoever is nearer.
    s32 start_for(int slot, EntityRef owner, Name8 name, Name8 kind = {}, std::initializer_list<s32> args = {});
    // Starts the scripts waiting for the event on the object; numbers above 0xFFFF reach the triggers of all objects.
    // `arg` 0 passes no argument, like the original.  // [8006371C]
    void raise_event(EntityRef object, s32 event, s32 arg = 0);
    void raise_event(EntityRef object, s32 event, std::span<const s32> args);  // [800635FC]
    // Leaves a message on an object and raises event 0 there.  // [80062540]
    void send_message(EntityRef receiver, EntityRef sender, s32 type, std::span<const s32> args);
    // Ends the scripts, triggers and messages of an object that goes away.  // [80063878]
    void remove_object(EntityRef object);
    // Runs all scripts until each of them waits.  // [80062E80]
    void run();

    // --- For the commands ---------------------------------------------------------------------------------------

    NumberedPool<ScriptInstance>& scripts() { return scripts_; }
    NumberedPool<Trigger>& triggers() { return triggers_; }
    NumberedPool<Message>& messages() { return messages_; }
    s32 first_script() const { return first_script_; }
    s32 first_global_trigger() const { return first_global_trigger_; }
    s32 number_of(const ScriptInstance& script) const;

    // Starts code: `pc` counts from the start of the entry, or is a COMMON address. parent 0: a script of the owner's
    // own list, else a child that ends with its parent.  // [80062C04]
    s32 create_script(EntityRef owner, s32 item, s32 entry, s32 pc, s32 parent);
    void push_argument(s32 script, s32 value);
    void free_script(s32 script);  // [80062A54]
    // script 0: the trigger stays until it is raised or removed.  // [80063754]
    s32 create_trigger(EntityRef owner, s32 item, s32 entry, s32 pc, s32 script, s32 event);
    void free_trigger(s32 trigger);  // [800632C4]
    void free_message(s32 message);  // [80062648]
    // The oldest message of an object, 0 = none.  // [80062610]
    s32 oldest_message(EntityRef object);
    // A script of the object, or a child of one, by the name set_script_name gave it.  // [80062F0C]
    ScriptInstance* find_running(EntityRef owner, Name8 name);
    // A label argument of the running script as an offset from its entry (or a COMMON address): what create_script and
    // create_trigger take.
    s32 label_offset(const Call& call, int index) const;

    std::vector<SharedValue>& shared_values() { return shared_values_; }
    std::vector<ScriptArray>& arrays() { return arrays_; }
    s32 new_array_id() { return next_array_id_++; }
    ScriptLibrary& mutable_library() { return library_; }

    // The slot a script's `player` means.
    int player_slot(const ScriptInstance& script) const;

    // Reads and writes a field by its name in the scripts; false when the object is gone or has no such field.
    // `slot`: whose PlayerState the fields of the game come from.
    bool read_member(EntityRef object, std::string_view name, int slot, s32& value);
    bool write_member(EntityRef object, std::string_view name, int slot, s32 value);

    void sync(StateIo& io);

    // Called for every command before it runs, for traces and tests.
    std::function<void(const Call&)> on_command;
    // What the C++ code of the game does with scripts, before it happens and whether or not somebody listens.
    std::function<void(EntityRef owner, Name8 name, Name8 kind, std::span<const s32> args)> on_start;
    std::function<void(EntityRef object, s32 event, std::span<const s32> args)> on_event;
    std::function<void(EntityRef receiver, EntityRef sender, s32 type, std::span<const s32> args)> on_message;
    // Names of scripts the game asked for and did not find, each once.
    // True when there is no room for one more of `what`: the command that asked ends its script with an error.
    bool full(std::size_t count, std::size_t most, const char* what);
    const std::vector<std::string>& missing_scripts() const { return missing_; }
    sh::script::State& lua() { return *lua_; }
    // How many scripts were stopped because of an error in this world; the log names each.
    s32 errors() const { return errors_; }

private:
    struct Binding;  // the Lua side, script_lua.cpp
    friend struct Binding;

    void execute(s32 number);
    // The function for a code address of the running script on the Lua stack; false: there is none.
    bool push_code(ScriptInstance& script);
    bool compile(s32 item, s32 entry);
    // Runs the text of a file with scripts.
    bool run_scripts(const std::string& text, const std::string& path);
    void stop_with_error(ScriptInstance& script, const std::string& what);
    void fire(s32 trigger, std::span<const s32> args);  // [80063440]
    void store(const StackValue& variable, StackValue& entry, s32 value);
    void note_scene(const FieldInfo& field, s32 value);  // after a script wrote it
    void report_missing(Name8 name, std::string_view kind);

    // What `self.name` means for each structure: a field, as found by its name.
    struct Member {
        const FieldInfo* fields[static_cast<std::size_t>(StructId::Count)] = {};
    };
    const FieldInfo* resolve(const Member& member, World::Record& record, int slot);
    void* player_or(World::Record& record, const FieldInfo& field, int slot);

    World& world_;
    CommandTable commands_;
    ScriptLibrary library_;
    std::unique_ptr<sh::script::State> lua_;
    std::vector<Member> members_;
    std::unordered_map<std::string_view, s32> member_numbers_;

    NumberedPool<ScriptInstance> scripts_;
    NumberedPool<Trigger> triggers_;
    NumberedPool<Message> messages_;
    s32 first_script_ = 0;  // running order: D_800CCFF0
    s32 last_script_ = 0;
    s32 first_global_trigger_ = 0;            // D_800CCFF4
    std::vector<SharedValue> shared_values_;  // D_801F6148
    std::vector<ScriptArray> arrays_;         // D_800CCFE8
    s32 next_array_id_ = 0;                   // D_800CCFEC
    // Objects that took the controls from a player and did not give them back yet: all their scripts are about him.
    struct Scene {
        EntityRef owner{};
        s32 player = 0;
    };
    std::vector<Scene> scenes_;

    // While run() works: not state.
    s32 cursor_ = 0;  // script that runs next
    s32 errors_ = 0;
    s32 running_number_ = 0;
    ScriptInstance* running_ = nullptr;
    EntityRef subject_{};  // of the running script, null after with(null)
    s32 pc_base_ = 0;      // subtracted from addresses the running function sees
    s32 code_item_ = 0;    // where the running function is from
    s32 code_entry_ = 0;
    static constexpr std::size_t kMostScripts = 8192;
    const char* too_many_ = nullptr;  // what the running command wanted one more of
    std::vector<std::string> missing_;
    std::vector<bool> stub_logged_;
    struct {
        s32 item = 0;
        s32 entry = -1;
        s32 hand_written = 0;  // the item hand-written scripts go to
        s32 module = 0;        // 1 while a module.lua runs
        s32 open_item = 0;     // the script that the parts behind it belong to
        s32 open_entry = -1;
    } loading_;
};

}  // namespace blasto
