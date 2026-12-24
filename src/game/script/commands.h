#pragma once

#include "game/state/script_state.h"
#include "game/world.h"

#include <array>
#include <functional>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

// The commands of the scripts: their description (commands.def) and the C++ functions bound to them.
// docs/SCRIPTING.md shows how to write one.
namespace blasto {

enum class CommandScope : u8 { Inline, Script, Object, Game };
enum class CommandFlow : u8 { Next, Wait, Jump };
enum class CommandResult : u8 { None, Always, MayKeep };
enum class ArgKind : u8 { Int, Actor, Name8, Text, Id4, Label, Vec, Out, VecOut, InOut };

constexpr int kMaxCommandArgs = 32;

struct CommandInfo {
    s32 number;   // in the original's table
    u32 address;  // of the original's handler
    std::string_view name;
    CommandScope scope;
    CommandFlow flow;
    CommandResult result;
    std::string_view arguments;  // as commands.def writes them
    std::string_view result_meaning;
    std::string_view meaning;
    std::vector<ArgKind> args;
    bool varargs = false;  // the last kind repeats

    ArgKind arg_kind(int index) const {
        if (index < static_cast<int>(args.size())) return args[static_cast<std::size_t>(index)];
        return varargs && !args.empty() ? args.back() : ArgKind::Int;
    }
};

// In the order of commands.def.
std::span<const CommandInfo> command_infos();
const CommandInfo* find_command(s32 number);
// The first with this name (spawn, spawn_sibling and spawn_child stand for two numbers each).
const CommandInfo* find_command(std::string_view name);

// One execution of a command: its arguments, its results and what it works on.
class Call {
public:
    Call(World& w, ScriptInstance& running, EntityRef on, const CommandInfo& command)
        : world(w), script(running), subject(on), info(command) {}

    World& world;
    ScriptInstance& script;  // the running script
    const EntityRef
        subject;  // the object it works on: `self` in self:play_sound(...); null for the scopes Script, Game
    const CommandInfo& info;

    // Arguments given. Trailing ones may be missing: arg() returns the fallback for those.
    int count() const { return count_; }
    s32 arg(int index, s32 fallback = 0) const { return index < count_ ? args_[at(index)].value : fallback; }
    EntityRef ref(int index) const { return EntityRef(arg(index)); }
    std::string_view text(int index) const { return index < count_ ? args_[at(index)].text : std::string_view{}; }
    Name8 name(int index) const { return Name8(text(index)); }
    Vec3i vec(int index) const { return index < count_ ? args_[at(index)].vec : Vec3i{}; }
    // A label given as a script's name instead of a number.
    bool is_text(int index) const { return index < count_ && args_[at(index)].has_text; }

    // The slot of the player this script is about: who set it off, otherwise the nearest one. This is `player` in the
    // scripts.
    int player_slot() const;
    PlayerState& player() const { return world.player(player_slot()); }

    void result(s32 value) {
        result_ = value;
        has_result_ = true;
    }
    void result(EntityRef ref) { result(ref.id); }
    void out(int index, s32 value) {
        args_[at(index)].out = value;
        args_[at(index)].has_out = true;
    }
    void out(int index, const Vec3i& value) {
        args_[at(index)].vec = value;
        args_[at(index)].has_out = true;
    }
    // For commands with the flow Wait: end the script's turn and run this command again in the next frame.
    void wait() { waiting_ = true; }

private:
    friend class ScriptSystem;
    static std::size_t at(int index) { return static_cast<std::size_t>(index); }

    struct Argument {
        s32 value = 0;
        s32 out = 0;
        Vec3i vec{};
        std::string_view text;
        bool has_text = false;
        bool has_out = false;
    };
    std::array<Argument, kMaxCommandArgs> args_;
    int count_ = 0;
    s32 result_ = 0;
    bool has_result_ = false;
    bool waiting_ = false;
};

using CommandFunction = std::function<void(Call&)>;

// The functions behind the names. Every world has its own table.
class CommandTable {
public:
    CommandTable();

    // Binds a name of commands.def. Binding again replaces: `previous` of the return value can be called.
    CommandFunction bind(std::string_view name, CommandFunction function);
    // For commands that work on actors: skipped when the subject is something else.
    void bind(std::string_view name, std::function<void(Call&, Actor&)> function);

    const CommandFunction* find(std::size_t info_index) const {
        return functions_[info_index] ? &functions_[info_index] : nullptr;
    }
    // Names of the commands that have no function yet: they log "TODO(port)" once and return a neutral result.
    std::vector<std::string_view> stubs() const;

private:
    std::vector<CommandFunction> functions_;  // by index in command_infos()
};

}  // namespace blasto
