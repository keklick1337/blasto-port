#include "app/screens/screen.h"

#include <algorithm>
#include <string>
#include <vector>

namespace blasto::app {

namespace {

constexpr int kPages = 9;

std::string page_name(int page) { return "FINAL" + std::to_string(page); }

// What lies behind the text of the original's pages, which is painted into their pictures: the same on all of them, so
// the colour that most of them have at a place. Empty when a mod has pages of different sizes.
view::TextureStore::Pixels background(const view::TextureStore& textures) {
    std::vector<view::TextureStore::Pixels> pages;
    for (int page = 1; page <= kPages; ++page) {
        auto pixels = textures.pixels("LEVEL1/TIM/" + page_name(page));
        if (!pixels || (!pages.empty() && (pixels->width != pages[0].width || pixels->height != pages[0].height))) return {};
        pages.push_back(std::move(*pixels));
    }
    view::TextureStore::Pixels out = pages[0];
    for (std::size_t at = 0; at + 3 < out.rgba.size(); at += 4) {
        const auto same = [&](std::size_t a, std::size_t b) {
            return std::equal(&pages[a].rgba[at], &pages[a].rgba[at] + 3, &pages[b].rgba[at]);
        };
        int most = 0;
        for (std::size_t a = 0; a < pages.size(); ++a) {
            const std::uint8_t* c = &pages[a].rgba[at];
            if (c[0] > 200 && c[1] > 180 && c[2] < 90) continue;  // the yellow of the letters, not of the ring
            int votes = 0;
            for (std::size_t b = 0; b < pages.size(); ++b) votes += same(a, b);
            if (votes > most) most = votes, std::copy(c, c + 3, &out.rgba[at]);
        }
        out.rgba[at + 3] = 255;
    }
    return out;
}

// The port's own page, then FINAL1..9, eight seconds each. Cross goes on, Triangle or Start end it.  // [8003BF38]
class CreditsScreen final : public Screen {
public:
    explicit CreditsScreen(FrontEndState& state) : state_(state) {}
    ~CreditsScreen() override {
        if (background_) gpu_->destroy(background_.id);
    }

    void step(Shell&, const MenuInput& in) override {
        if (in.hit(kButtonTriangle | kButtonStart)) skip_ = true;
        switch (phase_) {
            case Phase::In:
                if (fade_.in() || skip_) phase_ = Phase::Show;
                break;
            case Phase::Show:
                if (++age_ >= kSteps || skip_ || in.hit(kButtonCross) || in.clicked) phase_ = Phase::Out;
                break;
            case Phase::Out:
                if (!fade_.out()) break;
                if (skip_ || page_ == kPages) return go(make_title_screen(state_));
                ++page_;
                age_ = 0;
                phase_ = Phase::In;
                break;
        }
    }

    void draw(Shell& shell, view::Scene& scene) override {
        if (page_ == kOwnPage) draw_own_page(shell, scene);
        else shell.picture(scene, page_name(page_));
        fade_.draw(scene);
    }

private:
    static constexpr int kSteps = 480, kOwnPage = 0;

    void draw_own_page(Shell& shell, view::Scene& scene) {
        if (!gpu_) {
            gpu_ = &shell.textures.textures();
            const auto pixels = background(shell.textures);
            if (pixels.width > 0) {
                background_.id = gpu_->create(pixels.width, pixels.height, pixels.rgba,
                                              {.wrap_u = sh::gfx::Wrap::Clamp, .wrap_v = sh::gfx::Wrap::Clamp, .name = "credits"});
                background_.width = 512, background_.height = 256;
            }
        }
        if (background_) Shell::picture(scene, background_);
        constexpr view::Color kHeading{250, 150, 30}, kName{250, 225, 40}, kLink{90, 200, 235};
        constexpr int kLeft = 40, kRight = 268, kMiddle = 256;
        const auto text = [&](int x, int y, std::string_view what, view::Color color) {
            shell.fonts.draw(scene, x, y, what, {.color = color, .order = 3});
        };
        const auto centered = [&](int y, std::string_view what, view::Color color) {
            shell.fonts.draw_centered(scene, kMiddle, y, what, {.color = color, .order = 3});
        };
        text(kLeft, 40, shell.tr("PC PORT"), kHeading);
        text(kRight, 40, "VLADISLAV TISLENKO", kName);
        text(kRight, 55, "(KEKLICK1337)", kName);
        text(kLeft, 86, shell.tr("BASED ON THE"), kHeading);
        text(kLeft, 101, shell.tr("DECOMPILATION BY"), kHeading);
        text(kRight, 86, "FROZEN BURNSIDE", kName);
        text(kRight, 101, "(FMIL95)", kName);
        centered(148, shell.tr("THANK YOU, FROZEN BURNSIDE,"), kHeading);
        centered(163, shell.tr("AND EVERYONE WHO WORKED ON BLASTO-DECOMP!"), kHeading);
        centered(190, "GITHUB.COM/FMIL95/BLASTO-DECOMP", kLink);
    }

    enum class Phase { In, Show, Out };
    FrontEndState& state_;
    Phase phase_ = Phase::In;
    int page_ = kOwnPage, age_ = 0;
    bool skip_ = false;
    Fade fade_{255};
    sh::gfx::Textures* gpu_ = nullptr;
    view::Texture background_;
};

}  // namespace

std::unique_ptr<Screen> make_credits_screen(FrontEndState& state) { return std::make_unique<CreditsScreen>(state); }

}  // namespace blasto::app
