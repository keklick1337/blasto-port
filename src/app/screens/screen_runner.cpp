#include "app/screens/screen_runner.h"

#include <SDL3/SDL.h>

#include <algorithm>

namespace blasto::app {

ScreenRunner::ScreenRunner(Services& services, view::TextureStore& textures, MenuSound& sound)
    : services_(services), fonts_(textures, &services.renderer.ui_font(), view_options_), shell_(services, textures, fonts_, sound),
      sampler_(services.input) {
    actions_.add(services.input);
}

MenuInput ScreenRunner::read_input() {
    const auto& picture = services_.renderer.picture();
    fonts_.set_pixel_scale(static_cast<float>(picture.h) / view::kCanvasH);
    SDL_Window* window = SDL_GetMouseFocus();
    const float density = window ? SDL_GetWindowPixelDensity(window) : 1.f;
    // The menus of the original know one player.
    return actions_.read(sampler_.sample(0), services_.input, services_.renderer.canvas(), density);
}

void ScreenRunner::show(std::unique_ptr<Screen> screen) {
    screen_ = std::move(screen);
    waiting_ = 0.0;
    forget_presses();
}

std::unique_ptr<Screen> ScreenRunner::make(std::string_view name) {
    if (name == "boot") return make_boot_screen(state_);
    if (name == "title") return make_title_screen(state_);
    if (name == "options") return make_title_screen(state_, true);
    if (name == "sound") return make_sound_screen(state_);
    if (name == "speech") return make_sound_screen(state_, true);
    if (name == "controls") return make_options_screen(state_, true);
    if (name == "load") return make_load_screen(state_);
    if (name == "credits") return make_credits_screen(state_);
    if (name == "setup") return make_options_screen(state_, false);
    return nullptr;
}

std::optional<Outcome> ScreenRunner::update(double seconds) {
    if (!screen_) return std::nullopt;
    constexpr double kStep = 1.0 / 60.0;
    waiting_ = std::min(waiting_ + seconds, 0.25);
    // A little early is better than a picture without a step at 60 Hz. Without one the presses wait in the sampler.
    if (waiting_ <= kStep * 0.5) return std::nullopt;
    MenuInput input = read_input();
    while (waiting_ > kStep * 0.5) {
        waiting_ -= kStep;
        screen_->step(shell_, input);
        input.clear_edges();
        if (!screen_->finished) continue;
        if (screen_->next) {
            screen_ = std::move(screen_->next);
            continue;
        }
        const Outcome outcome = screen_->outcome;
        screen_.reset();
        return outcome;
    }
    return std::nullopt;
}

void ScreenRunner::draw(const FrameInfo& frame) {
    if (!screen_) return;
    const auto* smooth = dynamic_cast<const sh::config::BoolVar*>(services_.config.find("smooth_text"));
    view_options_.smooth_text = smooth == nullptr || smooth->get();
    auto& renderer = services_.renderer;
    view::FrameTime time;
    time.seconds = frame.seconds;
    scene_.begin(time, {}, renderer.aspect());
    screen_->draw(shell_, scene_);
    scene_.finish_world();
    renderer.draw_scene(scene_.meshes(), scene_.mesh_camera());
    scene_.draw_screen(renderer.canvas());
    screen_->draw_over(shell_);
}

}  // namespace blasto::app
