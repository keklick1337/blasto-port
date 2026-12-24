// Lets a Lua script play the game without a window: the functions of `host` in the scripts of this directory.
#pragma once

#include "game/world.h"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

struct lua_State;

namespace playthrough {

class Pilot {
public:
    explicit Pilot(blasto::DataSource source);
    ~Pilot();
    Pilot(const Pilot&) = delete;
    Pilot& operator=(const Pilot&) = delete;

    // Where the script may read its helpers from: require("pilot").
    void set_directory(const std::filesystem::path& directory);
    // Runs a script file with its arguments in `arg`. Returns what went wrong, "" when every step was right.
    std::string run(const std::filesystem::path& script, const std::vector<std::string>& arguments);

    blasto::World& world() { return *world_; }

private:
    struct Bindings;
    friend struct Bindings;

    void new_world();
    void note(const std::string& line) { pokes_ += line + "\n"; }

    blasto::DataSource source_;
    std::unique_ptr<blasto::World> world_;
    lua_State* lua_ = nullptr;
    int ticks_ = 0;       // since the last begin
    std::string pokes_;   // what was changed from outside, for the same in the original (tools/oracle/replay.py)
    std::string inputs_;  // the buttons
    std::string last_input_;
    std::string trace_;
    bool tracing_ = false;
};

}  // namespace playthrough
