#include "app/game/input_script.h"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace blasto::app {

namespace {

// The file has the pad's bytes: 0..255, 128 in the middle, up is small.
s8 from_byte(int value) { return static_cast<s8>(std::clamp(value - 128, -127, 127)); }

}  // namespace

sh::Result<InputScript> InputScript::parse(std::string_view text) {
    using R = sh::Result<InputScript>;
    InputScript script;
    std::istringstream lines{std::string(text)};
    std::string line;
    for (int number = 1; std::getline(lines, line); ++number) {
        if (const auto comment = line.find('#'); comment != std::string::npos) line.resize(comment);
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        int tick = 0, lx = 128, ly = 128, rx = 128, ry = 128;
        unsigned buttons = 0;
        const int read = std::sscanf(line.c_str(), "%d %x %d %d %d %d", &tick, &buttons, &lx, &ly, &rx, &ry);
        if ((read != 2 && read != 6) || tick < 0)
            return R::fail("input file, line " + std::to_string(number) + ": \"tick buttons [lx ly rx ry]\" expected");
        PlayerInput in;
        in.buttons = buttons;
        in.left_x = from_byte(lx);
        in.left_y = static_cast<s8>(-from_byte(ly));
        in.right_x = from_byte(rx);
        in.right_y = static_cast<s8>(-from_byte(ry));
        script.lines_[tick] = in;
    }
    return R::ok(std::move(script));
}

PlayerInput InputScript::at(s32 tick) const {
    auto next = lines_.upper_bound(tick);
    return next == lines_.begin() ? PlayerInput{} : std::prev(next)->second;
}

void InputRecorder::add(s32 tick, const PlayerInput& in) {
    char line[64];
    std::snprintf(line, sizeof line, "%04X %d %d %d %d", in.buttons, 128 + in.left_x, 128 - in.left_y, 128 + in.right_x,
                  128 - in.right_y);
    if (last_ == line) return;
    last_ = line;
    text_ += std::to_string(tick) + " " + last_ + "\n";
}

}  // namespace blasto::app
