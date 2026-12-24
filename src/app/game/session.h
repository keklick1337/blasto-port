// One game being played: the world, its input and what is recorded of it.
#pragma once

#include "app/game.h"
#include "app/game/input_script.h"
#include "game/world.h"

#include <cstdio>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace blasto::app {

// Number of a level by its name ("SPORT1", upper and lower case are the same) or number. [D_800BFB50]
std::optional<s32> find_level(const LevelTable& levels, std::string_view name);

inline constexpr const char* kModsLayer = "mods";  // name of the layer with the files of mods

// The world's files: scripts/ is the program's own under gamedata, and what the import made under gamedata/convert.
DataSource data_source(const sh::vfs::Vfs& files);

class Session {
public:
    // A new game that begins in this level, at the first of its start points or another one.
    Session(const sh::vfs::Vfs& files, s32 level, s32 start = 0);
    Session(DataSource data, s32 level, s32 start = 0);

    World& world() { return *world_; }
    const World& world() const { return *world_; }

    // One input for each player; as many as there are inputs take part.
    void tick(std::span<const PlayerInput> inputs);
    s32 ticks() const { return ticks_; }
    std::string_view level_name() const { return world_->level_table().name(world_->game().level_id); }

private:
    std::unique_ptr<World> world_;
    s32 ticks_ = 0;
};

// The options of unattended runs: input from a file, a trace, pictures.
class TestRun {
public:
    TestRun() = default;
    ~TestRun();
    TestRun(const TestRun&) = delete;
    TestRun& operator=(const TestRun&) = delete;

    sh::Result<void> open(const LaunchOptions& options);
    bool active() const { return active_; }  // pictures show the tick itself, not a moment between two
    // The file's input, if there is one.
    std::optional<PlayerInput> input(s32 tick, int player = 0) const;
    void after_tick(World& world, s32 tick);
    // The picture file for this tick, empty = none. Only the first call for a tick answers.
    std::filesystem::path shot(s32 tick);

private:
    LaunchOptions options_;
    std::vector<InputScript> scripts_;  // of the players
    std::FILE* trace_ = nullptr;
    s32 last_shot_ = 0;
    bool active_ = false;
};

}  // namespace blasto::app
