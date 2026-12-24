#pragma once

#include "session/messages.h"
#include "session/snapshot.h"

#include <deque>
#include <map>
#include <memory>
#include <vector>

namespace blasto::session {

struct HostSettings {
    int snapshot_every = 1;       // ticks between two states that a client gets
    int kept_snapshots = 45;      // a client that is further behind gets the whole state again
    int longest_input_queue = 4;  // inputs that wait here are delay: beyond this the oldest are used up faster
};

// The side whose world counts. It plays slot 0 itself and gives the others to who comes.
//
// The program calls tick() instead of World::tick() and carries the packets.
class Host {
public:
    using Peer = int;

    explicit Host(World& world, HostSettings settings = {});

    // Somebody is connected; he has a place in the game after his Hello.
    Peer connect();
    void disconnect(Peer peer);
    void receive(Peer peer, std::span<const u8> bytes);
    // Runs a tick of the world with the inputs that are there.
    void tick(const PlayerInput& own);
    // What is to be sent to a peer now.
    std::vector<Packet> take(Peer peer);

    u32 ticks() const { return tick_; }
    int slot_of(Peer peer) const;  // -1 = none

    struct Statistics {
        u64 whole_bytes = 0, whole_count = 0;
        u64 tick_bytes = 0, tick_count = 0, largest_tick = 0;
        u64 event_bytes = 0;
        u64 missing_inputs = 0;  // ticks in which a client's last input had to do again
    };
    const Statistics& statistics() const { return statistics_; }

private:
    struct Client {
        int slot = -1;
        bool wants_in = false;
        std::map<u32, PlayerInput> inputs;  // by their number
        u32 used = 0;                       // number of the last input that was played
        PlayerInput last;
        u32 has_tick = 0;    // the newest snapshot he told of, 0 = none
        u32 whole_tick = 0;  // the whole one that is on its way
        std::vector<Packet> out;
    };

    void let_in(Client& client, TickInput& input);
    PlayerInput next_input(Client& client);
    void send(Client& client);
    void send_whole(Client& client);
    const Snapshot* snapshot(u32 tick) const;

    World& world_;
    HostSettings settings_;
    std::map<Peer, Client> clients_;
    Peer next_peer_ = 1;
    u32 tick_ = 0;
    u8 leaving_ = 0;
    TickInput played_;
    std::deque<Snapshot> snapshots_;
    Statistics statistics_;
};

}  // namespace blasto::session
