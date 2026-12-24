// The state of a world after a tick as one line of JSON, with the keys of the oracle's trace (docs/ORACLE.md): the same
// input file through both gives two files to compare. References are the port's numbers instead of addresses.
#pragma once

#include <string>

namespace blasto {
class World;
}

namespace blasto::app {

// `full`: every field of every actor.
std::string trace_line(World& world, int tick, bool full = false);

}  // namespace blasto::app
