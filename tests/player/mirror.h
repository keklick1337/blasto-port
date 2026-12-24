#pragma once

#include "game/player/player_system.h"
#include "game/world.h"
#include "oracle.h"

#include <map>
#include <string>
#include <vector>

namespace blasto::test {

// The state of the running original as a World: reads actors, levels, the game and the player's variables from its
// memory by the offsets of fields.def and body_fields.def.
class Mirror {
public:
    Mirror(oracle::Machine& machine, World& world) : m(machine), w(world) {}

    void import();  // everything, once a comparison

    // One number of the original's state and its place in the World.
    struct Number {
        std::string name;
        u32 address;
        int size;  // 1, 2, 4; negative: signed
        bool is_ref;
        void* place;
    };
    // Those of the structures the player's code changes.
    const std::vector<Number>& numbers() const { return numbers_; }
    s32 original(const Number& number);  // as it would be in the World
    static s32 ported(const Number& number);
    static void store(const Number& number, s32 value);

    EntityRef ref(u32 address) const;
    u32 address(EntityRef ref) const;
    u32 random_seed_address();
    u32 global(u32 address) { return m.r32(m.relocate(address)); }

    oracle::Machine& m;
    World& w;

private:
    void add_record(const std::string& name, StructId type, u32 address, void* record);
    void add(std::string name, u32 address, int size, bool is_ref, void* place);

    std::map<u32, EntityRef> refs_;
    std::map<s32, u32> addresses_;
    std::vector<Number> numbers_;
    std::vector<LevelInstance*> levels_;
    u32 seed_address_ = 0;
};

}  // namespace blasto::test
