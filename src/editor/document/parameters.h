// What the numbers of a placement are for: names for the inspector, and which of them a script reads.
#pragma once

#include "formats/blasto/nmc.h"

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::editor {

enum class ParameterForm : unsigned char {
    Number,
    Angle,  // 4096 = a full turn
    Distance,
    Group,      // visibility group: hidden until a script shows it
    LevelFlag,  // number of a flag of the level
    Waypoints,  // four waypoint numbers, a byte each
    Actions,    // what is done at them, a byte each
    Flag,       // there or not, without a value
    Unread,     // the game does not look at it
};
struct ParameterInfo {
    const char* name;   // text key: "editor.parameter.<name>"; its explanation: the same with ".tip"
    const char* field;  // of the actor, as scripts write it; "" when it is no field
    ParameterForm form;
};
const ParameterInfo& parameter_info(std::size_t number);

// How scripts use a parameter, found in their text.
struct ParameterUse {
    std::size_t number = 0;
    std::string script;  // the one that reads it
    std::string line;    // the first line that does
    int byte = -1;       // of a waypoint or action parameter: which of its four values, -1 = one a script works out
};
// Reads the text of the script and of those it starts on the same actor. `text_of` gives the file of a script by its
// name, nothing when there is none.
std::vector<ParameterUse> parameters_read_by(
    const std::string& script, const std::function<std::optional<std::string>(const std::string& script)>& text_of);

// What the model of a placement makes of it.
enum class Role : unsigned char { Enemy, Babe, Item, Trap, Object };
Role role_of(std::string_view object, std::string_view script, bool level_object);
// Which parameter holds the number of a babe; nothing for other things.
std::optional<std::size_t> babe_parameter(std::string_view object);

}  // namespace blasto::editor
