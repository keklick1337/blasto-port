#include "app/screens/screen.h"
#include "render/draw2d/canvas.h"

#include <utility>

namespace blasto::app {

namespace {

using sh::draw2d::Color;

// Something went wrong that the player has to know. Does not need the files of the game: they may be what is missing.
class MessageScreen final : public Screen {
public:
    MessageScreen(FrontEndState& state, std::string text) : state_(state), text_(std::move(text)) {}

    void step(Shell&, const MenuInput& in) override {
        constexpr int kNotBefore = 20;  // a key still held from before
        if (++steps_ > kNotBefore && (in.hit(kButtonCross | kButtonStart | kButtonTriangle) || in.clicked))
            go(make_title_screen(state_));
    }

    void draw(Shell&, view::Scene&) override {}
    void draw_over(Shell& shell) override {
        auto& canvas = shell.services.renderer.canvas();
        auto& font = shell.services.renderer.ui_font();
        canvas.set_units_centered(320.f, 240.f);
        canvas.fill(Color::rgb(0x0A1030));
        sh::draw2d::TextStyle style;
        style.size = 11.f;
        style.align = sh::draw2d::Align::Center;
        style.color = Color::rgb(0xFFA030);
        style.wrap = 280.f;
        canvas.text(font, 160.f, 80.f, text_, style);
        style.size = 8.f;
        style.color = Color::rgb(0x8C98B8);
        canvas.text(font, 160.f, 200.f, shell.tr("Enter: back to the title"), style);
    }

private:
    FrontEndState& state_;
    std::string text_;
    int steps_ = 0;
};

}  // namespace

std::unique_ptr<Screen> make_message_screen(FrontEndState& state, std::string text) {
    return std::make_unique<MessageScreen>(state, std::move(text));
}

}  // namespace blasto::app
