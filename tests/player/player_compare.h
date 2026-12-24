#pragma once

#include "mirror.h"

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace blasto::test {

struct Recorder;

// Runs along with the original: whenever it calls the player's update, the camera or the buttons, the same is done with
// the port's code on a copy of the state from before the call. Calls into other parts of the game are not made by the
// port: they get the results and the changes the original had from them, and must come in the same order.
class PlayerCompare {
public:
    explicit PlayerCompare(oracle::Machine& machine);
    ~PlayerCompare();

    int updates = 0;                   // compared calls
    std::map<std::string, int> calls;  // compared calls by name
    int failures = 0;                  // calls with a difference
    int max_reports = 20;
    std::function<void(const std::string&)> report;
    // Changes of the original's state during the run, to reach what an input file alone does not: a value by its name
    // in Mirror::numbers(), or a call of one of its functions, before the player's update of a tick.
    struct Change {
        u32 tick = 0;                     // counted from the start of the comparison
        std::string name;                 // "player.health"; empty: a call
        std::vector<std::string> values;  // the value, or address and arguments: numbers, "player", "str:text"
    };
    std::deque<Change> changes;
    void load_changes(const std::string& path);  // lines "<tick> set <name> <value>" and "<tick> call <address> ..."
    std::set<std::string> anims_seen;            // "mode/anim", what the run has covered

private:
    void make_changes();
    void compare(const char* what, u32 address, const std::function<void()>& port);

    oracle::Machine& m_;
    std::unique_ptr<World> world_;
    std::unique_ptr<Mirror> mirror_;
    std::unique_ptr<Recorder> recorder_;
    bool active_ = false;
    u32 first_tick_ = 0;
    std::vector<int> hooks_;
};

}  // namespace blasto::test
