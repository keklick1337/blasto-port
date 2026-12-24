#pragma once

#include "scripts/analysis.h"

#include <string>
#include <vector>

namespace blasto::scripts {

struct TranslatedScript {
    std::string text;         // script("NAME", "KIND", function(self, s) ... end) and its parts
    std::vector<int> points;  // the addresses its code begins and goes on at, in the order of the text
};
TranslatedScript translate_function(const ItemInfo& info, const GpEntry& entry, std::vector<std::string>& notes);

// A text as a Lua string literal.
std::string quoted(std::string_view text);

}  // namespace blasto::scripts
