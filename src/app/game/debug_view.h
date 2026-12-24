// What a developer sees over the game: what the collision goes by, the boxes of the actors with their names, where the
// player is. Drawn by the first player's PlayView after everything else of the world.
#pragma once

#include "view/hud/game_font.h"
#include "view/scene.h"
#include "view/view_part.h"

#include <string>
#include <vector>

namespace blasto {
class World;
}

namespace blasto::app {

struct DebugPicture {
    bool collision = false;  // the triangles around the player that one can stand on or walk against
    bool actors = false;     // boxes, names, health
    bool position = false;   // a line with the place of the player and the camera
    bool hide_hud = false;   // no bars, numbers, texts
};

class DebugView {
public:
    explicit DebugView(const view::ViewServices& services);

    void reset();
    // In Phase::Picture: bodies are where the picture shows them.
    void tick(const World& world, const DebugPicture& what);
    void draw(const World& world, const DebugPicture& what, view::Scene& scene);  // before the world is finished

private:
    struct Shown {
        std::uint64_t id = 0;
        view::Vec3 low, high;  // of the box, from the place of the body
        view::Color color;
        std::string text;
    };
    void take(const World& world);
    void draw_collision(const World& world, view::Scene& scene) const;
    void draw_actors(view::Scene& scene) const;
    void draw_position(const World& world, view::Scene& scene) const;

    sh::frame::Renderer& renderer_;
    view::GameFonts fonts_;
    std::vector<Shown> shown_;
    view::History<view::Vec3> places_;
    bool fresh_ = true;  // nothing was taken of this world yet
};

}  // namespace blasto::app
