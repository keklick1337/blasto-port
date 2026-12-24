// The picture of a session: the parts of src/view drawn into one Scene.
#pragma once

#include "app/game.h"
#include "app/game/debug_view.h"
#include "app/game/feedback.h"
#include "view/hud/crosshair.h"
#include "view/view_part.h"
#include "view/world/eye_track.h"

#include <cstdint>
#include <array>
#include <memory>
#include <vector>

namespace blasto::app {

// The one place that knows all parts of the presentation, in the order they draw (view_parts.cpp).
std::vector<std::unique_ptr<view::ViewPart>> make_view_parts(const view::ViewServices& services,
                                                             const Services& app, int slot);

class PlayView {
public:
    // Of the player `slot`, on a `part` of the picture (fractions). The sound is that of the first one.
    PlayView(Services& services, view::TextureStore& textures, int slot = 0,
             sh::draw2d::Rect part = {0.f, 0.f, 1.f, 1.f});

    void reset();                    // another world, or a loaded state
    void connect(World& world);      // the view follows this world: once for each world, before its first tick
    void after_tick(const World& world);
    // `exact`: the state after the last tick, not a moment before it. `since_tick`: what the player has turned his view
    // since then (EyeTrack).
    void draw(const World& world, const FrameInfo& frame, bool exact, view::Look since_tick = {});
    // How much nearer the picture is than usual: the hand turns as much slower.
    float zoom() const { return eye_.zoom(); }

    std::optional<CameraPose> camera_pose() const;
    view::Scene& scene() { return scene_; }
    // What a developer wants to see; null: nothing. It is read for each picture.
    void show_debug(const DebugPicture* what) { debug_ = what; }

private:
    void tick(World& world);
    float free_way(const view::Vec3& from, const view::Vec3& to) const;

    Services& services_;
    int slot_;
    sh::draw2d::Rect part_;
    const sh::config::FloatVar* draw_distance_;
    const sh::config::BoolVar* distance_fade_;
    const sh::config::BoolVar* clear_glass_;
    const sh::config::IntVar* field_of_view_;
    const sh::config::BoolVar* smooth_text_;
    const sh::config::BoolVar* crosshair_on_;
    World* world_ = nullptr;
    view::ViewOptions options_;
    view::Scene scene_;
    std::vector<std::unique_ptr<view::ViewPart>> parts_;
    Feedback feedback_;
    view::EyeTrack eye_;
    view::Crosshair crosshair_;
    const DebugPicture* debug_ = nullptr;
    DebugView debug_view_;
    std::array<float, 4> background_{0.f, 0.f, 0.f, 1.f};
    std::int32_t frame_ = 0;  // GameState::frame of the last picture
};

}  // namespace blasto::app
