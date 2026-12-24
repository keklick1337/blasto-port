// The controls on a touch screen. Fingers become actions (InputSystem::touch_action), the turn of the view, or in menus
// the pointer. A stick lies where the left thumb comes down, the right thumb turns the view anywhere on its side, also
// from a button it holds; buttons show while they mean something. The player arranges them (touch_layout).
#pragma once

#include "app/game.h"
#include "app/touch/play_controls.h"
#include "input/touch/touch_gestures.h"

#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace blasto::app {

struct GameActions;

// Registers touch_controls and its siblings.
void add_touch_settings(sh::config::Config& config);

class TouchControls {
public:
    TouchControls(Services& services, const GameActions& actions);
    ~TouchControls();
    TouchControls(const TouchControls&) = delete;
    TouchControls& operator=(const TouchControls&) = delete;

    enum class Mode : std::uint8_t { Off, Menu, Movie, Play };
    struct Facts {
        Mode mode = Mode::Off;
        bool back = false;  // Menu: it can be left, and has no button of its own for that
        PlaySituation play;
    };

    void handle(const SDL_Event& event);
    // Once in each frame, before the ticks.
    void update(double seconds, const Facts& facts);
    void draw();  // over everything else on the canvas

    // The player moves the buttons about; `done` when he is through.
    void arrange(std::function<void()> done);
    bool arranging() const { return arranging_; }
    void release_all();

private:
    using Point = sh::input::touch::Point;
    using Circle = sh::input::touch::Circle;
    using Color = sh::draw2d::Color;
    enum class Role : std::uint8_t { None, Pointer, Stick, Look, Button, Back, Skip, Arrange };
    struct Finger {
        std::uint64_t id = 0;
        Role role = Role::None;
        TouchControl control = TouchControl::Count;
        Point start, at;
        double since = 0.0;  // time_ when it came down
        bool turns = false;  // it went far enough from a button to turn the view
    };
    struct Sprite {
        sh::gfx::TextureId texture;
        int size = 0;
    };

    void finger_down(std::uint64_t id, Point at);
    void finger_moved(Finger& finger, Point at);
    void finger_up(const Finger& finger);
    void set_mode(Mode mode);
    void measure();  // the window, its safe area
    Circle circle(TouchControl control) const;
    Circle fixed_circle(sh::input::touch::Place place) const;
    static bool within(const Circle& circle, Point at, float slop);
    bool takes_play() const;
    void steer();
    void press(TouchControl control, bool down);
    void hold(TouchControl control, bool down);
    int holders(TouchControl control) const;
    void feel() const;
    void turn(Point from, Point to) const;
    // Arranging
    void arrange_down(Finger& finger);
    void arrange_moved();
    void regrip();
    void finish_arranging();

    // Pictures: made at the size they are shown with, point for point.
    void sprite(const Sprite& sprite, Point at, const Color& color);
    const Sprite& made(int kind, float a, float b, std::string_view icon = {});
    void disc(Point at, float r, const Color& color);
    void ring(Point at, float r, float width, const Color& color);
    void halo(Point at, float r, float spread, const Color& color);
    void draw_button(const Circle& c, std::string_view icon, float opacity, bool lit, const Color& rim);
    void draw_stick(float opacity);
    void draw_arranging(float opacity);
    void forget_sprites();

    Services& s_;
    const GameActions& actions_;
    sh::input::ActionId menu_back_, menu_confirm_;
    sh::config::StringVar& show_;
    sh::config::StringVar& arrangement_;
    sh::config::FloatVar& scale_;
    sh::config::FloatVar& opacity_;
    sh::config::BoolVar& haptics_;

    sh::input::touch::Layout layout_;
    std::string read_layout_;  // the text layout_ was made from
    sh::input::touch::Visibility visibility_{kTouchControls};
    Mode mode_ = Mode::Off;
    Facts facts_;
    bool forced_ = false;  // the mouse stands for a finger
    double time_ = 0.0;
    float window_w_ = 1.f, window_h_ = 1.f;  // of the window, in its own units
    sh::input::touch::Area area_;            // the safe area, in pixels of the canvas' target
    std::vector<Finger> fingers_;
    Point stick_middle_, stick_push_;
    bool stick_held_ = false;
    bool camera_stays_ = false;  // a short touch leaves the sniper's view on
    double skip_until_ = -1.0;
    int health_ = 0;

    bool arranging_ = false;
    bool ends_arranging_ = false;  // after this frame
    std::function<void()> arranged_;
    TouchControl moved_ = TouchControl::Count;
    Point grip_;                              // from the finger to the middle of what it moves
    float spread_ = 0.f, size_before_ = 0.f;  // of two fingers

    std::map<std::tuple<int, int, int, const char*>, Sprite> sprites_;
};

}  // namespace blasto::app
