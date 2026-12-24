#pragma once

#include <string>
#include <string_view>
#include <vector>

// Names of the game's fields, commands and events for the translator, from the lists fields.def, commands.def and
// events.def.
namespace blasto::scripts {

enum class Owner { Actor, Game, Level, Group, Model, Tagged, Unknown };

Owner owner_from_kind(std::string_view kind);  // OBJ -> Actor, ...

struct FieldName {
    std::string name;
    int size = 0;  // 1, 2, 4
    bool is_signed = true;
    Owner points_to = Owner::Unknown;  // for references
    bool is_reference = false;
};

// The field at an offset of the original structure; null when the list has none.
const FieldName* find_field_name(Owner owner, int offset);

enum class Scope { Inline, Script, Object, Game };
enum class Flow { Next, Wait, Jump };
enum class ResultKind { None, Always, MayKeep };
enum class Arg { Int, Actor, Name8, Text, Id4, Label, Vec, Out, VecOut, InOut };

struct Command {
    int number;
    std::string_view name;
    Scope scope;
    Flow flow;
    ResultKind result;
    std::vector<Arg> args;
    bool varargs = false;

    Arg arg(std::size_t index) const {
        if (index < args.size()) return args[index];
        return varargs && !args.empty() ? args.back() : Arg::Int;
    }
};

const Command* find_command(int number);
std::string_view event_name(int event);  // empty when it has none

}  // namespace blasto::scripts
