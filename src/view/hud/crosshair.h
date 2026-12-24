// The mark that shows where a shot goes while the player turns the view himself. The original has none: there Blasto
// shoots where he stands, and the game looks for a target near by.
#pragma once

#include "view/scene.h"

namespace blasto {
class World;
}

namespace blasto::view {

class Crosshair {
public:
    void reset() { *this = {}; }
    // In Phase::Picture. Only asks the world, but the level's search tables are not const.
    void tick(World& world, int slot);
    void draw(Scene& scene) const;

private:
    enum class Shown { No, Yes, OnTarget };
    Shown before_ = Shown::No, now_ = Shown::No;
};

}  // namespace blasto::view
