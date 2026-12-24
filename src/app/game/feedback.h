// The disco lights: the picture before, coloured and a little larger, is added to the picture. A cheat in the levels,
// a button among the babes.
#pragma once

#include "render/frame/renderer.h"
#include "view/scene.h"

#include <array>
#include <cstdint>

namespace blasto {
class World;
}

namespace blasto::app {

class Feedback {
public:
    explicit Feedback(sh::frame::Renderer& renderer) : renderer_(renderer) {}
    ~Feedback();
    Feedback(const Feedback&) = delete;
    Feedback& operator=(const Feedback&) = delete;

    void reset();
    void tick(const World& world);
    void draw(view::Scene& scene) const;  // after the world is finished
    // Keeps the first picture of each tick: the lights are as long as the original's at any frame rate.
    void keep(view::Scene& scene, const std::array<float, 4>& background);

private:
    sh::frame::Renderer& renderer_;
    std::array<sh::frame::ViewId, 2> views_{};
    std::size_t last_ = 0;   // the view with the picture of the tick before
    bool filled_ = false;    // it has one
    bool on_ = false;
    bool fresh_ = false;     // the picture of this tick is still to be kept
    bool turn_ = false;      // it was kept: from the next tick on it is the one before
    std::int32_t color_ = 1, shown_ = 1;
};

}  // namespace blasto::app
