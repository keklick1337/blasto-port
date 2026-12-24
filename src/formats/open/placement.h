#pragma once

#include "formats/blasto/nmc.h"
#include "formats/common/status.h"

#include <string>
#include <string_view>

// convert/levels/<NAME>.json: what stands where in a level, its fog, lights and horizon (docs/FORMATS.md, "Level
// placement"). It holds all of an NMC file: read(write(p)) == p.
namespace blasto::open {

std::string write_placement(const fmt::LevelPlacement& placement);

// The error names the line. Fields that are absent have the values of an empty level; a level needs no more than a
// start point.
sh::Result<fmt::LevelPlacement> read_placement(std::string_view json);

// An empty level: the lights of the game, the 256 waypoints unused.
fmt::LevelPlacement new_placement();

// The key of a placement's parameter in the file ("visibility_group"), "" for one without a name of its own.
std::string_view parameter_name(std::size_t parameter);

}  // namespace blasto::open
