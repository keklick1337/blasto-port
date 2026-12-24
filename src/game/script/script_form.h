// Scripts are written as if they could wait anywhere:
//
//     while self.scale_z > 0 do
//         self.scale_z = self.scale_z - 341
//         s:wait(1)
//     end
//
// A saved game or a snapshot has to keep the place where a script waits, and a Lua function cannot be stopped in its
// middle and written to a file. So a file is rewritten before Lua reads it: every place where a script can go on gets
// a number, the loops and ifs around it become jumps, and the function begins with a jump to the number in `s.pc`.
// Everything else stays as it is, and every line keeps its number, so that errors name the right one.
#pragma once

#include "formats/common/status.h"
#include "game/state/types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace blasto {

// A script of a file: the function given to script() and the parts that follow it (function part.name(self, s)).
struct ScriptForm {
    std::string name;
    // How many numbers its code needs: for each function its beginning and every place where it goes on, in the order
    // of the text.
    int points = 0;
    std::vector<std::string> parts;
    bool by_hand = false;  // the function given to script() looks at s.pc itself
};

class ScriptFile {
public:
    // Fails with "line: message".
    static sh::Result<ScriptFile> read(std::string_view text);

    const std::vector<ScriptForm>& scripts() const { return scripts_; }
    // The text for Lua. `numbers`: those of all scripts of the file, one after the other.
    std::string text(std::span<const s32> numbers) const;

private:
    friend class FormWriter;
    std::vector<ScriptForm> scripts_;
    std::string text_;  // with the index of a number between \1 and \2
};

}  // namespace blasto
