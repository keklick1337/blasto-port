// What the console may do to the player: no harm, flying through walls. For tests and for fun; a recording does not
// hold it.
#pragma once

#include "game/input.h"
#include "game/math/fixed.h"

namespace blasto {
class World;
}

namespace blasto::app {

struct Cheats {
    bool god = false;
    bool noclip = false;

    void after_tick(World& world, const PlayerInput& input);

private:
    Vec3i place_{};
    bool flying_ = false;
};

}  // namespace blasto::app
