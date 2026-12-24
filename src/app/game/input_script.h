// A recording of a player's input: the oracle's file format (docs/ORACLE.md, "Input file"), so the same file drives the
// original and the port.
#pragma once

#include "formats/common/status.h"
#include "game/input.h"

#include <map>
#include <string>
#include <string_view>

namespace blasto::app {

class InputScript {
public:
    static sh::Result<InputScript> parse(std::string_view text);

    // What pass number `tick` (from 0) of the main loop reads: the last line at or before it.
    PlayerInput at(s32 tick) const;
    s32 last_tick() const { return lines_.empty() ? 0 : lines_.rbegin()->first; }

private:
    std::map<s32, PlayerInput> lines_;
};

// Writes the same format, one line for each change.
class InputRecorder {
public:
    void add(s32 tick, const PlayerInput& input);
    const std::string& text() const { return text_; }

private:
    std::string text_ = "# frame buttons_hex lx ly rx ry\n", last_;
};

}  // namespace blasto::app
