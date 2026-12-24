// What a developer has switched on or asked for, while a game is played: the debug menu and the console set it, the
// program calls it around each tick.
//
// The switches change the world only while it ticks: before_tick() puts them on, after_tick() takes them back. So what
// is saved, hashed or compared between two ticks never holds one, and with everything off nothing is touched at all.
// What was asked for once (a weapon, an enemy, a sound) is done within the next tick.
#pragma once

#include "app/game/cheats.h"
#include "game/world.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace blasto::app {

class DebugAids {
public:
    Cheats cheats;         // no harm, flying through walls
    bool endless = false;  // ammunition, fuel of the jet pack, air under water
    bool unseen = false;   // enemies do not notice the player; what is hit, or asleep like a turret, still does
    bool freeze_enemies = false;
    bool show_hidden = false;  // things that wait for a flag of the level are there (GameState::ignore_required_flags)
    bool original_cheats =
        false;  // the original's own switch: L2 + R2 lifts, the door of the 35 babes (cheats_enabled)

    bool any() const {
        return cheats.god || cheats.noclip || endless || unseen || freeze_enemies || show_hidden || original_cheats;
    }

    // Another world: once for each, before its first tick.
    void connect(World& world);
    // `what` goes to the log. Done in the next tick, before the scripts run.
    void ask(std::string what, std::function<void(World&)> action);
    bool asked() const { return !actions_.empty(); }

    void before_tick(World& world);
    void after_tick(World& world, const PlayerInput& input);
    // Before the game is saved: nothing of the switches goes into the file.
    void release(World& world) const;
    // One was on, or something was asked for, since the world was connected.
    bool used() const { return used_; }

private:
    void note_use();
    void blind(World& world);

    std::vector<std::pair<std::string, std::function<void(World&)>>> actions_;
    bool used_ = false;

    // What before_tick() changed, to be put back.
    struct Senses {
        EntityRef actor{};
        s32 sight = 0, near = 0;
    };
    struct Frozen {
        EntityRef actor{};
        Vec3i vel{};
        Vec3s local_vel{};
        s32 sense_flags = 0;
        s16 gravity = 0, forward_speed = 0;
        std::vector<s32> scripts;
    };
    std::vector<Senses> senses_;
    std::vector<Frozen> frozen_;
    std::pair<s32, s32> hidden_{}, original_{};  // 1 = changed, and the value it had
};

}  // namespace blasto::app
