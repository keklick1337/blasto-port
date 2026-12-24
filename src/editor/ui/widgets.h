// Fields that the windows of the level editor share.
#pragma once

#include "editor/style/style.h"

#include <functional>
#include <string>
#include <vector>

namespace blasto::editor {

struct Choice {
    std::string name;
    std::string note;  // grey, at the right
    ImU32 ink = 0;
};
// A field that opens a list with a search over it. True: `value` is another one. What is typed may be taken as it is
// with `free_text`.
bool choice_field(const char* id, std::string& value, const std::vector<Choice>& choices, bool mixed = false,
                  bool free_text = true, const char* empty = "");
bool colour_field(const char* id, std::uint8_t& r, std::uint8_t& g, std::uint8_t& b);
// A field for a line of text; true when it was finished with another value.
bool text_field(const char* id, std::string& value, std::size_t most, const char* hint = "");
std::string chord_name(int key);                                       // "Ctrl+D"
bool fits_search(const std::string& search, const std::string& text);  // every word somewhere, case ignored

}  // namespace blasto::editor
