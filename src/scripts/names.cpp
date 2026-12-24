#include "scripts/names.h"

#include <map>
#include <unordered_map>
#include <utility>

namespace blasto::scripts {
namespace {

Owner owner_from_structure(std::string_view name) {
    if (name == "Actor") return Owner::Actor;
    if (name == "GameState" || name == "PlayerState") return Owner::Game;  // one structure in the original
    if (name == "LevelInstance") return Owner::Level;
    if (name == "Group") return Owner::Group;
    if (name == "Model") return Owner::Model;
    if (name == "TaggedObject") return Owner::Tagged;
    return Owner::Unknown;
}

Owner target_of(std::string_view field) {
    if (field == "level" || field == "player_level") return Owner::Level;
    if (field == "group") return Owner::Group;
    if (field == "model" || field == "skin_model") return Owner::Model;
    if (field == "tagged_objects") return Owner::Tagged;
    return Owner::Actor;
}

using FieldTable = std::map<std::pair<Owner, int>, FieldName>;

void add_field(FieldTable& table, std::string_view structure, int offset, std::string_view type, std::string name,
               int count) {
    if (offset < 0) return;
    const Owner owner = owner_from_structure(structure);
    int size = 4;
    int elements = 1;
    bool is_signed = true;
    if (type == "u8" || type == "s8") size = 1;
    if (type == "u16" || type == "s16" || type == "Vec3s") size = 2;
    if (type == "u8" || type == "u16") is_signed = false;
    if (type == "Vec3s" || type == "Vec3i") elements = 3;
    if (type == "Name8" || type == "SafePosition") return;  // no numbers
    for (int i = 0; i < (count != 0 ? count : 1); ++i) {
        for (int e = 0; e < elements; ++e) {
            FieldName field;
            field.name = name;
            if (count != 0) field.name += "_" + std::to_string(i);
            if (elements == 3) field.name += e == 0 ? "_x" : e == 1 ? "_y" : "_z";
            field.size = size;
            field.is_signed = is_signed;
            field.is_reference = type == "EntityRef";
            if (field.is_reference) field.points_to = target_of(name);
            table.emplace(std::pair(owner, offset + (i * elements + e) * size), std::move(field));
        }
    }
}

const FieldTable& field_table() {
    static const FieldTable table = [] {
        FieldTable out;
#define BL_FIELD(structure, offset, type, name, meaning) add_field(out, #structure, offset, #type, #name, 0);
#define BL_FIELD_AS(structure, offset, type, name, script_name, meaning) \
    add_field(out, #structure, offset, #type, script_name, 0);
#define BL_ARRAY(structure, offset, type, name, count, meaning) add_field(out, #structure, offset, #type, #name, count);
#include "game/state/fields.def"
        // The original has a pointer to the game in every object; in Lua it is the global `game`.
        for (const auto& [owner, offset] : {std::pair(Owner::Actor, 0x68), std::pair(Owner::Level, 0x1C),
                                            std::pair(Owner::Group, 0x5C), std::pair(Owner::Tagged, 0x7C)}) {
            out[{owner, offset}] = {"game", 4, true, Owner::Game, true};
        }
        return out;
    }();
    return table;
}

std::vector<Arg> parse_args(std::string_view text, bool& varargs) {
    std::vector<Arg> args;
    while (!text.empty()) {
        const std::size_t space = text.find(' ');
        std::string_view word = text.substr(0, space);
        text = space == std::string_view::npos ? std::string_view{} : text.substr(space + 1);
        if (word.ends_with("...")) {
            varargs = true;
            word.remove_suffix(3);
        }
        const std::string_view kind = word.substr(word.find(':') + 1);
        args.push_back(kind == "actor"     ? Arg::Actor
                       : kind == "name8"   ? Arg::Name8
                       : kind == "str16"   ? Arg::Text
                       : kind == "id4"     ? Arg::Id4
                       : kind == "label"   ? Arg::Label
                       : kind == "vec"     ? Arg::Vec
                       : kind == "out"     ? Arg::Out
                       : kind == "vec_out" ? Arg::VecOut
                       : kind == "inout"   ? Arg::InOut
                                           : Arg::Int);
    }
    return args;
}

const std::unordered_map<int, Command>& command_table() {
    static const std::unordered_map<int, Command> table = [] {
        std::unordered_map<int, Command> out;
        const auto add = [&](Command command, std::string_view args) {
            command.args = parse_args(args, command.varargs);
            out.emplace(command.number, std::move(command));
        };
#define BL_COMMAND(number, address, name, scope, flow, result, arguments, result_meaning, meaning) \
    add({number, #name, Scope::scope, Flow::flow, ResultKind::result, {}, false}, arguments);
#include "game/script/commands.def"
        return out;
    }();
    return table;
}

}  // namespace

Owner owner_from_kind(std::string_view kind) {
    if (kind == "OBJ") return Owner::Actor;
    if (kind == "GLOBAL") return Owner::Game;
    if (kind == "LEVEL") return Owner::Level;
    if (kind == "COMMON") return Owner::Group;
    if (kind == "TAGGED") return Owner::Tagged;
    return Owner::Unknown;
}

const FieldName* find_field_name(Owner owner, int offset) {
    const auto it = field_table().find({owner, offset});
    return it == field_table().end() ? nullptr : &it->second;
}

const Command* find_command(int number) {
    const auto it = command_table().find(number);
    return it == command_table().end() ? nullptr : &it->second;
}

std::string_view event_name(int event) {
    switch (event) {
#define BL_SCRIPT_EVENT(number, name, meaning) \
    case number:                               \
        return #name;
#include "game/script/events.def"
        default:
            return {};
    }
}

}  // namespace blasto::scripts
