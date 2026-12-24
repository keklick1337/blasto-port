#include "game/script/commands.h"

#include "engine/log/sh_log.h"
#include "game/script/script_system.h"

#include <string>

namespace blasto {
namespace {

ArgKind kind_from(std::string_view text) {
    if (text == "actor") return ArgKind::Actor;
    if (text == "name8") return ArgKind::Name8;
    if (text == "str16") return ArgKind::Text;
    if (text == "id4") return ArgKind::Id4;
    if (text == "label") return ArgKind::Label;
    if (text == "vec") return ArgKind::Vec;
    if (text == "out") return ArgKind::Out;
    if (text == "vec_out") return ArgKind::VecOut;
    if (text == "inout") return ArgKind::InOut;
    return ArgKind::Int;
}

// "x:int y:int args:out..."
void parse_arguments(CommandInfo& info) {
    std::string_view rest = info.arguments;
    while (!rest.empty()) {
        const std::size_t space = rest.find(' ');
        std::string_view word = rest.substr(0, space);
        rest = space == std::string_view::npos ? std::string_view{} : rest.substr(space + 1);
        if (word.ends_with("...")) {
            info.varargs = true;
            word.remove_suffix(3);
        }
        const std::size_t colon = word.find(':');
        info.args.push_back(kind_from(colon == std::string_view::npos ? word : word.substr(colon + 1)));
    }
}

const std::vector<CommandInfo>& infos() {
    static const std::vector<CommandInfo> table = [] {
        std::vector<CommandInfo> list = {
#define BL_COMMAND(number, address, name, scope, flow, result, arguments, result_meaning, meaning) \
    {                                                                                              \
        number,                                                                                    \
        address,                                                                                   \
        #name,                                                                                     \
        CommandScope::scope,                                                                       \
        CommandFlow::flow,                                                                         \
        CommandResult::result,                                                                     \
        arguments,                                                                                 \
        result_meaning,                                                                            \
        meaning,                                                                                   \
        {},                                                                                        \
        false},
#include "game/script/commands.def"
#undef BL_COMMAND
        };
        for (CommandInfo& info : list) parse_arguments(info);
        return list;
    }();
    return table;
}

}  // namespace

std::span<const CommandInfo> command_infos() { return infos(); }

const CommandInfo* find_command(s32 number) {
    for (const CommandInfo& info : infos()) {
        if (info.number == number) return &info;
    }
    return nullptr;
}

const CommandInfo* find_command(std::string_view name) {
    for (const CommandInfo& info : infos()) {
        if (info.name == name) return &info;
    }
    return nullptr;
}

int Call::player_slot() const { return world.scripts().player_slot(script); }

CommandTable::CommandTable() : functions_(infos().size()) {}

CommandFunction CommandTable::bind(std::string_view name, CommandFunction function) {
    CommandFunction previous;
    bool found = false;
    for (std::size_t i = 0; i < infos().size(); ++i) {
        const CommandInfo& info = infos()[i];
        if (info.name != name || info.scope == CommandScope::Inline) continue;
        previous = std::move(functions_[i]);
        functions_[i] = function;
        found = true;
    }
    if (!found) {
        SH_LOG_ERROR(SCRIPT, "a function is bound to the unknown command %.*s", static_cast<int>(name.size()),
                     name.data());
    }
    return previous;
}

void CommandTable::bind(std::string_view name, std::function<void(Call&, Actor&)> function) {
    bind(name, CommandFunction([function = std::move(function)](Call& call) {
             if (Actor* actor = call.world.actor(call.subject)) function(call, *actor);
         }));
}

std::vector<std::string_view> CommandTable::stubs() const {
    std::vector<std::string_view> names;
    for (std::size_t i = 0; i < infos().size(); ++i) {
        const CommandInfo& info = infos()[i];
        if (info.scope == CommandScope::Inline || functions_[i]) continue;
        if (names.empty() || names.back() != info.name) names.push_back(info.name);
    }
    return names;
}

}  // namespace blasto
