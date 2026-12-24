// What lies behind the world: the background picture, which turns with the camera, and the horizon plane.
#pragma once

#include "view/level_mesh.h"
#include "view/scene.h"

#include <string>
#include <string_view>

namespace blasto::view {

// GameState::sky_id.  // [D_800BFB2C]
inline constexpr std::array<std::string_view, 8> kBackgroundNames = {"BLACK", "SPORT1", "SPORT2", "SPORT3",
                                                                     "DESERT", "SPIRE", "CITY", "NULL"};

struct HorizonState {
    bool enabled = false;
    float y = 0.f;  // below the eye, wherever that is
    Color color;
    bool translucent = false;
    int blend_mode = 0;     // ABR
    int scroll_shift = 0;
    double game_time = 0.0;
};

// Everything about the place that is not geometry, at the moment of the picture.
struct Surroundings {
    DrawDistance distance;       // with the colour behind everything
    int sky_id = 0;
    bool sky_visible = true;     // false: the eye is above where the picture may be seen (water levels)
    float sky_brightness = 128.f;
    int sky_column_shift = 0;
    HorizonState horizon;
    bool under_water = false;    // the picture sways
    bool tinted = false;
    Color tint;
    int tint_blend_mode = 0;     // ABR
    float darkness = 0.f;        // GameState::white_flash, which darkens in truth: 64 and more is black
    double game_time = 0.0;      // ticks, interpolated
};

class Sky {
public:
    explicit Sky(TextureStore& textures, sh::gfx::Textures& gpu) : textures_(textures), gpu_(gpu) {}
    ~Sky();
    Sky(const Sky&) = delete;
    Sky& operator=(const Sky&) = delete;

    // `brightness` 128 = the picture's own; `column_shift` turns it by 1/16.  // [80066E14]
    void draw_background(Scene& scene, int sky_id, float brightness, int column_shift);
    void draw_horizon(Scene& scene, const HorizonState& state);  // [800A2C3C, 80080924]
    // Both, the fog, the sway and the tints of the whole picture. Before everything else in the frame.
    void draw(Scene& scene, const Surroundings& surroundings);
    void clear();  // pictures were changed

private:
    void compose(int sky_id);

    TextureStore& textures_;
    sh::gfx::Textures& gpu_;
    int composed_ = -1;
    sh::gfx::TextureId panorama_;
};

}  // namespace blasto::view
