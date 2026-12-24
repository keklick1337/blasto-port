#pragma once

#include "game/world.h"

#include <unordered_map>

namespace blasto::session {

// Hides the corrections of a client's world. A new state from the host may say that an actor stands elsewhere than was
// guessed: the picture goes on where it was and moves over to the right place within a few ticks.
class Smoother {
public:
    // The world as it was shown last.
    void shown(const World& world);
    // The same tick again after the host's state came: the difference to what was shown becomes an offset.
    void corrected(const World& world);
    // Once a tick.
    void fade();
    // To be added to Actor::pos in the picture.
    Vec3i offset(EntityRef actor) const;

private:
    std::unordered_map<u32, Vec3i> shown_;
    std::unordered_map<u32, Vec3i> offsets_;
};

}  // namespace blasto::session
