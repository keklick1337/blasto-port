#include "app/screens/movie_screen.h"

#include "engine/log/sh_log.h"

namespace blasto::app {

bool MoviePlayer::start(Services& services, std::string_view name) {
    stop();
    services_ = &services;
    const std::string relative = "convert/movies/" + std::string(name) + ".STR";
    std::filesystem::path file = services.data_dir / relative;
    if (const auto replaced = services.mods.find(relative)) file = *replaced;
    auto movie = sh::fmv::Movie::open(file, &services.audio);
    if (!movie) {
        SH_LOG_WARN(GAME, "movie %s: %s", relative.c_str(), movie.error().c_str());
        return false;
    }
    movie_ = std::move(movie.value());
    return true;
}

void MoviePlayer::draw() {
    if (!services_) return;
    auto& canvas = services_->renderer.canvas();
    canvas.set_units_centered(320.f, 240.f);
    canvas.fill({0.f, 0.f, 0.f, 1.f});
    if (!movie_) return;
    movie_->upload(services_->renderer.textures());
    if (!movie_->texture()) return;
    sh::draw2d::SpriteOptions options;
    options.opaque = true;
    options.filtering = sh::gfx::Filtering::Bilinear;
    const float height = 320.f * static_cast<float>(movie_->height()) / static_cast<float>(movie_->width());
    canvas.sprite(movie_->texture(), {0.f, (240.f - height) * 0.5f, 320.f, height}, {}, options);
}

void MoviePlayer::stop() {
    if (!movie_) return;
    movie_->stop();
    movie_->release(services_->renderer.textures());
    movie_.reset();
}

namespace {

class MovieScreen final : public Screen {
public:
    MovieScreen(std::vector<std::string> names, std::function<std::unique_ptr<Screen>()> then, std::uint32_t music_frame)
        : names_(std::move(names)), then_(std::move(then)), music_frame_(music_frame) {}

    void step(Shell& shell, const MenuInput& in) override {
        if (!running_) {
            if (index_ >= names_.size() || skipped_) return end(shell);
            running_ = player_.start(shell.services, names_[index_++]);
            return;
        }
        player_.update(1.0 / 60.0);
        if (music_frame_ != 0 && player_.frame() >= music_frame_) start_music(shell);
        const bool skip = in.hit(kButtonCross | kButtonStart | kButtonTriangle | kButtonSquare) ||
                          (in.clicked && !in.touch);  // a finger has a button for it
        if (!skip && player_.playing()) return;
        skipped_ = skip;
        player_.stop();
        running_ = false;
    }

    void draw(Shell&, view::Scene&) override {}
    bool plays_movie() const override { return true; }
    void draw_over(Shell&) override { player_.draw(); }

private:
    void start_music(Shell& shell) {
        shell.sound.music("SHELL");
        music_frame_ = 0;
    }
    void end(Shell& shell) {
        if (music_frame_ != 0) start_music(shell);
        if (then_) go(then_());
        finished = true;
    }

    std::vector<std::string> names_;
    std::function<std::unique_ptr<Screen>()> then_;
    std::uint32_t music_frame_;
    std::size_t index_ = 0;
    MoviePlayer player_;
    bool running_ = false, skipped_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_movie_screen(std::vector<std::string> names, std::function<std::unique_ptr<Screen>()> then,
                                          std::uint32_t music_frame) {
    return std::make_unique<MovieScreen>(std::move(names), std::move(then), music_frame);
}

}  // namespace blasto::app
