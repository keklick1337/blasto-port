// A game as the program plays it, with the debug aids around each tick.
#pragma once

#include "app/game/debug_aids.h"
#include "app/game/session.h"
#include "level/disc_world.h"

#include <cstdint>
#include <string_view>

namespace blasto::test {

// Somebody who walks, looks around, shoots and jumps, the same each time.
inline PlayerInput played(s32 tick) {
    PlayerInput input;
    const auto noise = static_cast<std::uint32_t>(tick / 12) * 2654435761u;
    input.left_y = static_cast<s8>((noise >> 8) % 3 == 0 ? 0 : 127);
    input.left_x = static_cast<s8>(static_cast<int>((noise >> 12) % 3) * 80 - 80);
    if ((noise >> 16) % 2 == 0) input.buttons |= kButtonSquare;
    if ((noise >> 20) % 5 == 0) input.buttons |= kButtonCross;
    return input;
}

struct DebugGame {
    explicit DebugGame(std::string_view level, s32 start = 0)
        : source(disc_source()), session(source, app::find_level(LevelTable(source), level).value(), start) {
        aids.connect(world());
    }
    World& world() { return session.world(); }
    Actor& player() { return *world().actor(world().player(0).actor); }

    void tick(const PlayerInput& input = {}) {
        aids.before_tick(world());
        session.tick({&input, 1});
        aids.after_tick(world(), input);
    }
    void ticks(int count) {
        for (int i = 0; i < count; ++i) tick();
    }
    void play(int count) {
        for (int i = 0; i < count; ++i) tick(played(session.ticks()));
    }
    void ask(std::function<void(World&)> what) {
        aids.ask("test", std::move(what));
        tick();
    }

    DataSource source;
    app::Session session;
    app::DebugAids aids;
};

}  // namespace blasto::test
