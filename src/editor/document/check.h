// What is wrong with a level, as far as it can be seen without playing it.
#pragma once

#include "editor/document/document.h"

#include <functional>
#include <string>
#include <vector>

namespace blasto::editor {

struct Problem {
    enum class Weight : unsigned char { Note, Warning, Error };  // Error: the level cannot be played as it is
    Weight weight = Weight::Warning;
    const char* text = "";             // text key: "editor.problem.<text>"
    std::vector<std::string> details;  // for {0}, {1}
    std::vector<Ref> things;           // where to look
    Vec3i at;
};

// What is known outside of the level. An empty function is not asked.
struct CheckAgainst {
    std::function<bool(const std::string& object)> model_exists;
    std::function<bool(const std::string& script)> script_exists;
    std::function<bool(const std::string& texture)> texture_exists;  // somewhere in the game
    std::function<bool(const std::string& script)> ends_level;       // the script leads on to another level
    std::function<bool(int number)> level_exists;
    bool leads_on = false;  // the table of levels names a level after this one
};
std::vector<Problem> check_level(const Document& document, const CheckAgainst& against);

}  // namespace blasto::editor
