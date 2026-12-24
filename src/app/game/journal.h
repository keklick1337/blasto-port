// What happens in the game, in words, for the log: levels, deaths, babes, weapons, checkpoints; with `log = *=debug` also
// each hurt and who comes and goes. It compares the world with what it was a tick before and changes nothing.
#pragma once

#include "game/world.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace blasto::app {

class Journal {
public:
    // Another world: a new game, a loaded one, a level from the console. `how`: "begins", "goes on".
    void begin(const World& world, std::string_view how);
    void after_tick(const World& world);
    void end(const World& world, std::string_view why);

private:
    struct Moment {
        s32 level = -1, frame = 0, health = 0, mode = 0, special = 0, ammo = 0, pistol = 0;
        s16 lives = 0, babes = 0, enemies = 0, paused = 0;
        s32 continues = 0;
        Vec3i start{};
    };
    static Moment look(const World& world);
    void level_begins(const World& world, std::string_view how);
    void level_ends(std::string_view why) const;
    void tell_events(const World& world) const;
    void tell_actors(const World& world);

    std::string begins_;  // how, until the level is there: a new world makes it in its first tick
    std::optional<Moment> last_;
    s32 deaths_ = 0, ticks_ = 0;  // since the level began
    std::map<std::uint32_t, std::string> actors_;
};

}  // namespace blasto::app
