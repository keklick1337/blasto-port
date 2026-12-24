// The engine's test picture: everything the renderer, the canvas, the mixer, the input and the movie player do, in one
// place. Shown with --test-scene. Also the smallest example of a Game.
#pragma once

#include "app/game.h"
#include "media/fmv/movie.h"

#include <memory>

namespace blasto::app {

class TestScene final : public Game {
public:
    sh::Result<void> init(Services& services) override;
    void tick(const std::array<sh::input::Snapshot, sh::input::kPlayers>& input) override;
    void render(const FrameInfo& frame) override;
    void shutdown() override;
    std::optional<CameraPose> camera_pose() const override { return CameraPose{{0.f, 1.2f, 7.f}, 0.f, -0.05f, 4.f}; }
    std::vector<std::string> debug_lines() const override;

private:
    void make_textures();
    void fill_scene(sh::mesh3d::Scene& scene, float angle);

    Services* s_ = nullptr;
    struct State {
        float angle = 0.f, turn = 0.f;
    };
    State now_, before_;  // of the last tick and the one before it: render() blends them
    int ticks_ = 0;
    sh::mesh3d::MeshId cube_, floor_;
    sh::gfx::TextureId tiles_, glass_, sprite_;
    sh::mesh3d::Scene scene_, small_;
    sh::frame::ViewId view_;
    sh::audio::SoundPtr tone_;
    sh::input::ActionId sound_action_ = -1, turn_action_ = -1, quit_action_ = -1;
    std::unique_ptr<sh::fmv::Movie> movie_;
};

}  // namespace blasto::app
