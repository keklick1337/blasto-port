// A part of the presentation: the level, the actors, the effects, the weapons, the heads-up display, the sound.
#pragma once

#include "view/scene.h"

namespace sh::frame {
class Renderer;
}

namespace sh::audio {
class Mixer;
}

namespace blasto {
class World;
}

namespace blasto::view {

// What the player chooses of the picture; read for each picture.
struct ViewOptions {
    float draw_distance = 1.f;  // times the original's
    bool distance_fade = false;  // what is far away, or comes and goes there, does so softly
    bool clear_glass = false;    // MeshStyle::clear_glass, of what moves
    bool smooth_text = true;    // letters as outlines; false: the pixels of the console's fonts
    bool hide_hud = false;      // no bars, numbers and texts over the picture: a debug aid
};
inline constexpr ViewOptions kDefaultViewOptions;

struct ViewServices {
    sh::frame::Renderer& renderer;
    TextureStore& textures;
    TextureStore::ReadFile read;  // files below gamedata, with the mods over them
    const ViewOptions& options = kDefaultViewOptions;
    sh::audio::Mixer* audio = nullptr;  // null: a picture without sound
};

// The view calls tick() within each tick of the world, in Phase::Picture: where the original has drawn the frame, after
// scripts, animation and effects and before anything moves. Only there camera, bodies and effects belong together; at
// the end of the tick the bodies are a step ahead of the glow, the smoke and the bolts that were put on them.
// draw() is called for each picture, when the tick is over: a part draws what it took in tick(), and keeps what it
// needs of the tick before itself (History).
class ViewPart {
public:
    virtual ~ViewPart() = default;
    // Another world, or a loaded state: forget what was remembered.
    virtual void reset() {}
    virtual void tick(const World& /*world*/) {}
    // At the end of each tick: World::events() is complete.
    virtual void after_tick(const World& /*world*/) {}
    virtual void draw(const World& /*world*/, Scene& /*scene*/) {}
};

}  // namespace blasto::view
