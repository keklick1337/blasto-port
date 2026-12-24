#pragma once

#include "session/messages.h"
#include "session/smoother.h"
#include "session/snapshot.h"

#include <deque>
#include <vector>

namespace blasto::session {

struct ClientSettings {
    int farthest = 15;        // ticks the client goes ahead of the host's last state at most
    int kept_snapshots = 45;  // the host may build on any of them
};

// The side that shows somebody else's game. Its world is the host's last state and, from there on, a guess: the same
// simulation with the client's own inputs that the host has not used yet and the last inputs of the others. So the
// own player obeys at once, and a lost packet is a guess that goes on a little longer.
class Client {
public:
    enum class State { Joining, Playing, Refused };

    // `world` is overwritten with the host's states; it needs the same data.
    explicit Client(World& world, ClientSettings settings = {});

    void receive(std::span<const u8> bytes);
    // The next tick of the shown world. False while there is nothing to show yet, or the host is silent for too long.
    bool tick(const PlayerInput& own);
    void leave();
    std::vector<Packet> take() { return std::exchange(out_, {}); }

    State state() const { return state_; }
    int slot() const { return slot_; }
    const World& world() const { return world_; }
    const Smoother& smoother() const { return smoother_; }
    // What the host told of since the last tick(), instead of World::events(): a guess makes no sound.
    const EventQueue& events() const { return events_; }
    u32 host_tick() const { return snapshots_.empty() ? 0 : snapshots_.back().tick; }
    const Snapshot* last_snapshot() const { return snapshots_.empty() ? nullptr : &snapshots_.back(); }
    int ahead() const { return static_cast<int>(waiting_.size()); }

private:
    struct Own {
        u32 number;
        PlayerInput input;
    };
    void take_snapshot(std::optional<Snapshot> snapshot);
    void play(const PlayerInput& own);
    void send_inputs();

    World& world_;
    ClientSettings settings_;
    State state_ = State::Joining;
    int slot_ = -1;
    std::vector<u8> whole_;  // pieces so far
    std::size_t pieces_ = 0;
    std::deque<Snapshot> snapshots_;
    bool fresh_ = false;  // a state came that the world does not show yet
    u32 used_ = 0;        // the last own input in that state
    std::array<PlayerInput, kMaxPlayers> others_{};
    u32 number_ = 0;
    std::deque<Own> waiting_;  // own inputs the host has not used in any state that came
    EventQueue arriving_, events_;
    Smoother smoother_;
    std::vector<Packet> out_;
};

}  // namespace blasto::session
