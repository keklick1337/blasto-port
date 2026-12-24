// Plays a level without a window and writes the same trace as BlastoPC --trace.
#pragma once

#include "game/world.h"

#include <filesystem>
#include <functional>
#include <string>

namespace lockstep {

struct Run {
    std::filesystem::path gamedata;  // with convert/ in it
    std::string level;
    std::filesystem::path input;  // empty: nothing pressed
    std::filesystem::path plan;   // empty: everything is there at once
    std::filesystem::path pokes;  // what is changed from outside, as tests/playthrough and load_plan.py write and read it
    int ticks = 0;
    bool full = false;  // every field of every actor
};

// Calls `line` with the number of each tick, from 1, and its trace; false stops. Returns what went wrong, or "".
std::string play(const Run& run, const std::function<bool(blasto::World&, int, const std::string&)>& line);

}  // namespace lockstep
