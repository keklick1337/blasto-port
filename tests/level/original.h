#pragma once

#include "disc_world.h"
#include "game/level/collision.h"
#include "oracle.h"
#include "player/mirror.h"

#include <memory>
#include <string>
#include <vector>

namespace blasto::test {

// A snapshot of the original in the middle of a level (.tmp/reference/<level>/start.snap) and a World with the same
// levels, cells and actors.
class Original {
public:
    explicit Original(const std::string& level_name);  // skips the test without the disc or the snapshot

    oracle::Machine& m;
    World world;
    Mirror mirror;

    // Copies the state again after the original has run: levels, cells, actors, the player's variables.
    void import();
    // Writes the number of a triangle as the port has it.
    s32 level_key(u32 key, u32 level, s32 cell_x, s32 cell_z);
    s32 object_key(u32 polygon, u32 actor);
    // Triangle numbers and the like of an actor.
    void convert_contacts(Actor& actor, u32 address);
    // All fields of an actor and the variables of the movement that differ; empty = the same.
    std::string difference(Actor& ported, u32 address);

    u32 global(u32 address) { return m.r32(m.relocate(address)); }
    s32 number(u32 address) { return static_cast<s32>(global(address)); }
    Vec3i vector(u32 address) { return {m.rs32(address), m.rs32(address + 4), m.rs32(address + 8)}; }
    void write(u32 address, const Vec3i& v);
    u32 call(u32 address, std::initializer_list<u32> args) { return m.call(m.relocate(address), args); }
    // The address of a polygon of a loaded cell; 0 = the cell is not loaded.
    u32 cell_address(u32 level, s32 x, s32 z);

    // Every polygon of the loaded cells was the same after loading, but for what scripts had changed.
    int broken_numbers = 0;  // triangle numbers of the original that stand for no polygon, passed over
    int polygons = 0, wrong_polygons = 0, changed_polygons = 0;

private:
    bool is_broken(u32 address, u32 number);
    void copy_cells(LevelInstance& level, u32 address);
};

// The machine is started once and shared.
oracle::Machine& shared_machine();

}  // namespace blasto::test
