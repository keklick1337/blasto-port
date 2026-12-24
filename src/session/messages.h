#pragma once

#include "game/events.h"
#include "game/input.h"
#include "net/protocol/wire.h"

#include <span>
#include <vector>

namespace blasto::session {

// Number of the rules both sides follow: these messages and the results of the simulation.
constexpr u32 kProtocol = 1;

// The first byte of a message.
enum class Message : u8 {
    // To the host.
    Hello = 1,  // protocol; asks for a place in the game                                   reliable
    Input,      // the inputs the host has not used yet, the snapshot that arrived last     unreliable
    Bye,        //                                                                          reliable
    // To the client.
    Welcome = 16,  // protocol, slot; or no place: slot 255                                 reliable
    Whole,         // a piece of a whole snapshot: number, count, last input in it, bytes                     reliable
    Tick,          // the inputs of a tick and what changed since a snapshot the client has unreliable
    Events,        // what happened in a tick                                               reliable
};

// Bytes for the other side. The channel is one of a WebRTC data channel pair (src/net/transport/peer_link.h).
struct Packet {
    bool reliable = true;
    std::vector<u8> bytes;
};

void write(sh::net::Writer& out, const PlayerInput& input);
PlayerInput read_input(sh::net::Reader& in);
void write(sh::net::Writer& out, const Event& event);
Event read_event(sh::net::Reader& in);

}  // namespace blasto::session
