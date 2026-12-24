#pragma once

#include "disc_world.h"
#include "game/player/player_system.h"

#include <cstdlib>
#include <memory>
#include <random>

namespace blasto::test {

// A world with several players, each with input of his own.
struct Party {
    explicit Party(s32 level, int players = 1, s32 ticks_before = 250) : world(std::make_unique<World>(disc_source())) {
        levels(*world).begin_level(level);
        for (s32 i = 0; i < ticks_before; ++i) world->tick({});
        if (players > 1) {
            TickInput input;
            for (int slot = 1; slot < players; ++slot) input.join = static_cast<u8>(input.join | 1 << slot);
            world->tick(input);
        }
    }

    Actor& body(int slot) { return *world->actor(world->player(slot).actor); }
    PlayerState& player(int slot) { return world->player(slot); }
    void run(s32 ticks, const TickInput& input = {}) {
        for (s32 i = 0; i < ticks; ++i) world->tick(input);
    }

    std::unique_ptr<World> world;
};

inline TickInput pressed(int slot, u32 buttons) {
    TickInput input;
    input.players[static_cast<std::size_t>(slot)].buttons = buttons;
    return input;
}

inline s32 apart(const Vec3i& a, const Vec3i& b) { return std::abs(a.x - b.x) + std::abs(a.z - b.z); }

// Somebody who presses this and that; the same seed presses the same.
class RandomPlayers {
public:
    explicit RandomPlayers(u32 seed) : random_(seed) {}
    TickInput next(int players) {
        static constexpr u32 kChoice[] = {kButtonUp,     kButtonUp,       kButtonUp,    kButtonDown,
                                          kButtonLeft,   kButtonRight,    kButtonCross, kButtonSquare,
                                          kButtonCircle, kButtonTriangle, kButtonL1,    kButtonR1};
        TickInput input;
        for (int slot = 0; slot < players; ++slot) {
            u32& held = held_[static_cast<std::size_t>(slot)];
            if (random_() % 12 == 0) held ^= kChoice[random_() % std::size(kChoice)];
            if (random_() % 60 == 0) held = kButtonUp;
            input.players[static_cast<std::size_t>(slot)].buttons = held;
        }
        return input;
    }

private:
    std::mt19937 random_;
    std::array<u32, kMaxPlayers> held_{};
};

}  // namespace blasto::test
