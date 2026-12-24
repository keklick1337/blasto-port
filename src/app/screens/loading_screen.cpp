#include "app/screens/screen.h"

#include <cstdio>
#include <utility>

namespace blasto::app {

namespace {

// One of the pictures LOADIN1..8: two figures that run after each other and the turning sign.  // [80036A08, 80056EB8]
class LoadingScreen final : public Screen {
public:
    LoadingScreen(int picture, std::function<bool()> ready) : ready_(std::move(ready)) {
        std::snprintf(name_, sizeof name_, "LOADIN%d", (picture & 7) + 1);
    }

    void step(Shell&, const MenuInput& in) override {
        ++time_;
        if (in.hit(kButtonCross | kButtonStart | kButtonTriangle) || in.clicked) hurry_ = true;
        finished = (time_ >= kSteps || hurry_) && (!ready_ || ready_());
    }

    void draw(Shell& shell, view::Scene& scene) override {
        scene.screen_fill({0, 0, 0}, sh::gfx::Blend::Opaque, 9);
        const view::Texture sheet = shell.textures.find(name_);
        if (!sheet) return;
        const int t = time_ & 0x3F, column = (t & 0xC) << 4, row = (t & 0x10) << 2;
        // Behind and slower in the original too, whose loading took long enough to begin outside of the picture.
        part(scene, sheet, 0x40 + time_, 0x32, 0x40, column, 0x80 + row, 0x3F);
        part(scene, sheet, -0x40 + time_ * 2, 0x32, 0x40, column, row, 0x3F);
        part(scene, sheet, 0x180, 0xC0, 0x20, 0x100 + ((t >> 4) << 6), (t & 0xE) << 4, 0x1F);
    }

private:
    static constexpr int kSteps = 50;

    static void part(view::Scene& scene, view::Texture sheet, int x, int y, int height, int u, int v, int texels_high) {
        view::ScreenStyle style;
        style.texture = sheet;
        style.order = 2;
        view::ScreenSprite s{.x = static_cast<float>(x), .y = static_cast<float>(y), .width = 0x5C,
                             .height = static_cast<float>(height)};
        s.texels = {static_cast<float>(u), static_cast<float>(v), static_cast<float>(u + 0x3F),
                    static_cast<float>(v + texels_high)};
        s.color = {100, 100, 100};
        scene.screen_sprite(s, style);
    }

    std::function<bool()> ready_;
    char name_[12];
    int time_ = 0;
    bool hurry_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_loading_screen(int picture, std::function<bool()> ready) {
    return std::make_unique<LoadingScreen>(picture, std::move(ready));
}

}  // namespace blasto::app
