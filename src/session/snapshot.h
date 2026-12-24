#pragma once

#include "game/world.h"

#include <optional>
#include <span>
#include <vector>

namespace blasto::session {

// The state of a world after a tick, with the borders of its parts.
struct Snapshot {
    u32 tick = 0;
    std::vector<u8> data;  // World::save_state()
    std::vector<StateIo::Part> parts;
};

Snapshot take_snapshot(const World& world, u32 tick);

// What turns `base` into `now`; without a base the whole state. Packed.
std::vector<u8> encode(const Snapshot* base, const Snapshot& now);
// Nothing when the bytes are damaged or were made against another base.
std::optional<Snapshot> decode(const Snapshot* base, std::span<const u8> bytes);

}  // namespace blasto::session
