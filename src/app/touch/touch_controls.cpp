#include "app/touch/touch_controls.h"

#include "app/screens/controls.h"
#include "engine/log/sh_log.h"
#include "engine/platform/phone.h"
#include "input/touch/touch_icons.h"
#include "input/touch/touch_sprites.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace blasto::app {

using sh::input::touch::Area;
using sh::input::touch::Mask;
using sh::input::touch::Place;

namespace {

// Shares of the safe area's height.
constexpr float kSlop = .035f;         // how far beside a button a finger still means it
constexpr float kTurnsFrom = .02f;     // how far a finger on a button moves before it turns the view
constexpr float kStickDead = .16f;     // of its radius
constexpr float kStickReach = 1.5f;    // radii after which its middle comes along
constexpr float kStickZone = .45f;     // of the width, from the left
constexpr float kStickZoneTop = .25f;  // of the height
constexpr double kShortTouch = .28;    // seconds
constexpr double kSkipShows = 3.0;
constexpr Place kBackPlace{.05f, .10f, .13f}, kSkipPlace{.94f, .12f, .14f}, kDonePlace{.43f, .12f, .13f},
    kResetPlace{.57f, .12f, .13f};

constexpr sh::draw2d::Color kInk{1.f, 1.f, 1.f, .94f}, kRim{1.f, 1.f, 1.f, .68f}, kWarmRim{1.f, .68f, .3f, .9f};

float distance(sh::input::touch::Point a, sh::input::touch::Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

}  // namespace

void add_touch_settings(sh::config::Config& c) {
    c.add_string(
        "touch_controls", "auto",
        "Controls on a touch screen. auto: while the screen is what is used; on: always, the mouse is a finger.",
        {"auto", "on", "off"});
    c.add_float("touch_scale", 1.f, .6f, 1.6f, "Size of the controls on a touch screen.");
    c.add_float("touch_opacity", .7f, .2f, 1.f, "How clearly the controls on a touch screen show.");
    c.add_string("touch_layout", "", "Controls the player has moved: name:x,y,size;... in shares of the screen.");
    c.add_float("touch_sensitivity", 1.f, .2f, 4.f, "How fast a finger turns the view.");
    c.add_bool("touch_haptics", true, "A phone's buttons are felt, and so is what hurts.");
}

TouchControls::TouchControls(Services& services, const GameActions& actions)
    : s_(services),
      actions_(actions),
      menu_back_(services.input.find("menu_back")),
      menu_confirm_(services.input.find("menu_confirm")),
      show_(dynamic_cast<sh::config::StringVar&>(*services.config.find("touch_controls"))),
      arrangement_(dynamic_cast<sh::config::StringVar&>(*services.config.find("touch_layout"))),
      scale_(dynamic_cast<sh::config::FloatVar&>(*services.config.find("touch_scale"))),
      opacity_(dynamic_cast<sh::config::FloatVar&>(*services.config.find("touch_opacity"))),
      haptics_(dynamic_cast<sh::config::BoolVar&>(*services.config.find("touch_haptics"))),
      layout_(touch_control_table()) {
    // A phone has nothing else until something else is used.
    if (sh::phone::kPhone) s_.input.touch_motion(0.f, 0.f);
}

TouchControls::~TouchControls() { forget_sprites(); }

// ---- Fingers --------------------------------------------------------------------------------------------------------

void TouchControls::handle(const SDL_Event& event) {
    const auto find = [&] {
        return std::find_if(fingers_.begin(), fingers_.end(), [&](const Finger& f) {
            return f.id == static_cast<std::uint64_t>(event.tfinger.fingerID);
        });
    };
    const auto at = [&] {
        return Point{event.tfinger.x * static_cast<float>(s_.renderer.window_width()),
                     event.tfinger.y * static_cast<float>(s_.renderer.window_height())};
    };
    switch (event.type) {
        case SDL_EVENT_FINGER_DOWN:
            measure();
            s_.input.touch_motion(0.f, 0.f);  // the screen is what is used now
            finger_down(event.tfinger.fingerID, at());
            break;
        case SDL_EVENT_FINGER_MOTION:
            if (const auto finger = find(); finger != fingers_.end()) finger_moved(*finger, at());
            break;
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED:
            if (const auto finger = find(); finger != fingers_.end()) {
                const Finger gone = *finger;
                fingers_.erase(finger);
                finger_up(gone);
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (event.key.key == SDLK_ESCAPE || event.key.key == SDLK_AC_BACK) ends_arranging_ = arranging_;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            release_all();
            break;
        default:
            break;
    }
}

bool TouchControls::takes_play() const { return mode_ == Mode::Play && show_.get() != "off"; }

void TouchControls::finger_down(std::uint64_t id, Point at) {
    std::erase_if(fingers_, [&](const Finger& f) { return f.id == id; });
    Finger finger{.id = id, .start = at, .at = at, .since = time_};
    if (arranging_) {
        arrange_down(finger);
    } else if (mode_ == Mode::Menu) {
        if (facts_.back && within(fixed_circle(kBackPlace), at, kSlop * area_.h)) {
            finger.role = Role::Back;
            feel();
        } else if (std::none_of(fingers_.begin(), fingers_.end(),
                                [](const Finger& f) { return f.role == Role::Pointer; })) {
            finger.role = Role::Pointer;
            s_.input.touch_pointer(at.x * window_w_ / static_cast<float>(s_.renderer.window_width()),
                                   at.y * window_h_ / static_cast<float>(s_.renderer.window_height()), true);
        }
    } else if (mode_ == Mode::Movie) {
        if (time_ < skip_until_ && within(fixed_circle(kSkipPlace), at, 2.f * kSlop * area_.h))
            finger.role = Role::Skip;
        skip_until_ = time_ + kSkipShows;
    } else if (takes_play()) {
        const auto hit = layout_.hit(area_, scale_.get(), visibility_.visible(), at, kSlop * area_.h);
        const bool left = at.x < area_.x + kStickZone * area_.w && at.y > area_.y + kStickZoneTop * area_.h;
        if (hit) {
            finger.role = Role::Button;
            finger.control = static_cast<TouchControl>(*hit);
            if (holders(finger.control) == 0) press(finger.control, true);
        } else if (left && !stick_held_ && (visibility_.visible() & bit(TouchControl::Stick)) != 0) {
            finger.role = Role::Stick;
            stick_held_ = true;
            stick_middle_ = at;
            stick_push_ = {};
            if (std::exchange(camera_stays_, false)) hold(TouchControl::Camera, false);
        } else {
            finger.role = Role::Look;
        }
    }
    fingers_.push_back(finger);
}

void TouchControls::finger_moved(Finger& finger, Point at) {
    const Point before = std::exchange(finger.at, at);
    switch (finger.role) {
        case Role::Pointer:
            s_.input.touch_pointer(at.x * window_w_ / static_cast<float>(s_.renderer.window_width()),
                                   at.y * window_h_ / static_cast<float>(s_.renderer.window_height()), true);
            break;
        case Role::Look:
            turn(before, at);
            break;
        case Role::Button:
            if (finger.control == TouchControl::Pause || finger.control == TouchControl::Map) break;
            if (finger.turns) turn(before, at);
            finger.turns = finger.turns || distance(finger.start, at) > kTurnsFrom * area_.h;
            break;
        case Role::Arrange:
            arrange_moved();
            break;
        default:
            break;
    }
}

// The finger is no longer among fingers_.
void TouchControls::finger_up(const Finger& finger) {
    switch (finger.role) {
        case Role::Pointer:
            s_.input.touch_pointer(finger.at.x * window_w_ / static_cast<float>(s_.renderer.window_width()),
                                   finger.at.y * window_h_ / static_cast<float>(s_.renderer.window_height()), false);
            break;
        case Role::Stick:
            stick_held_ = false;
            stick_push_ = {};
            steer();
            break;
        case Role::Button:
            if (holders(finger.control) != 0) break;
            if (finger.control == TouchControl::Camera && !camera_stays_ && !finger.turns &&
                time_ - finger.since < kShortTouch) {
                camera_stays_ = true;
                break;
            }
            press(finger.control, false);
            break;
        case Role::Back:
        case Role::Skip: {
            const bool back = finger.role == Role::Back;
            if (!within(fixed_circle(back ? kBackPlace : kSkipPlace), finger.at, 2.f * kSlop * area_.h)) break;
            const auto action = back ? menu_back_ : menu_confirm_;
            s_.input.touch_action(action, 1.f);
            s_.input.touch_action(action, 0.f);
            break;
        }
        case Role::Arrange:
            if (std::none_of(fingers_.begin(), fingers_.end(), [](const Finger& f) { return f.role == Role::Arrange; }))
                moved_ = TouchControl::Count;
            else
                spread_ = 0.f, regrip();
            break;
        default:
            break;
    }
}

int TouchControls::holders(TouchControl control) const {
    return static_cast<int>(std::count_if(fingers_.begin(), fingers_.end(), [&](const Finger& f) {
        return f.role == Role::Button && f.control == control;
    }));
}

void TouchControls::turn(Point from, Point to) const {
    s_.input.touch_motion((to.x - from.x) / area_.h, (to.y - from.y) / area_.h);
}

void TouchControls::feel() const {
    if (haptics_.get()) sh::phone::tick();
}

void TouchControls::press(TouchControl control, bool down) {
    if (down) feel();
    if (control == TouchControl::Camera) {
        // The next touch ends what a short one left on.
        if (down && std::exchange(camera_stays_, false)) return hold(control, false);
        camera_stays_ = false;
    }
    hold(control, down);
}

void TouchControls::hold(TouchControl control, bool down) {
    const auto set = [&](sh::input::ActionId id) { s_.input.touch_action(id, down ? 1.f : 0.f); };
    const auto button = [&](PadAction a) { set(actions_.buttons[static_cast<std::size_t>(a)]); };
    using Moves = PlaySituation::Moves;
    const Moves moves = facts_.play.moves;
    // What a finger holds may mean something else by the time it leaves.
    if (!down) {
        if (control == TouchControl::Jump || control == TouchControl::Dive) {
            set(actions_.somersault);
            set(actions_.dive);
            set(actions_.pad_directions[2]);
            return button(PadAction::Jump);
        }
        if (control == TouchControl::DodgeRight) button(PadAction::Walk);
    }
    switch (control) {
        case TouchControl::Shoot:
            return button(PadAction::Shoot);
        case TouchControl::Jump:
            return button(PadAction::Jump);
        case TouchControl::Special:
            return button(PadAction::Special);
        case TouchControl::Press:
            return button(PadAction::Press);
        case TouchControl::DodgeLeft:
            return button(PadAction::DodgeLeft);
        case TouchControl::DodgeRight:
            return button(moves == Moves::Jetpack ? PadAction::Walk : PadAction::DodgeRight);
        case TouchControl::Dive:
            if (moves == Moves::Ground) return set(actions_.somersault);
            return set(facts_.play.modern ? actions_.dive : actions_.pad_directions[2]);
        case TouchControl::Camera:
            return button(PadAction::Camera);
        case TouchControl::Pause:
            return set(actions_.pause);
        case TouchControl::Map:
            return set(actions_.map);
        case TouchControl::Stick:
        case TouchControl::Count:
            return;
    }
}

void TouchControls::steer() {
    // The game walks from 68 of a stick's 127 on (its dead zone, then kStickRest) and runs from 122; a thumb on glass
    // has had its dead zone already.
    constexpr float kWalksFrom = 68.f / 127.f;
    const float length = std::hypot(stick_push_.x, stick_push_.y);
    const float k = length > 0.f ? (kWalksFrom + (1.f - kWalksFrom) * length) / length : 0.f;
    s_.input.touch_action(actions_.move_x, stick_push_.x * k);
    s_.input.touch_action(actions_.move_y, -stick_push_.y * k);
}

void TouchControls::release_all() {
    fingers_.clear();
    stick_held_ = camera_stays_ = false;
    stick_push_ = {};
    moved_ = TouchControl::Count;
    s_.input.release_touch();
}

// Fingers that are down stay without a meaning: what they did belongs to the picture before.
void TouchControls::set_mode(Mode mode) {
    if (mode == mode_) return;
    if (!arranging_) {
        for (Finger& f : fingers_) f.role = Role::None;
        stick_held_ = camera_stays_ = false;
        stick_push_ = {};
        s_.input.release_touch();
    }
    mode_ = mode;
    skip_until_ = -1.0;
    if (mode != Mode::Play) visibility_.hide();
}

// ---- Each frame -----------------------------------------------------------------------------------------------------

void TouchControls::measure() {
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    SDL_Window* window = windows != nullptr && count > 0 ? windows[0] : nullptr;
    SDL_free(windows);
    int w = 0, h = 0;
    SDL_Rect safe{};
    if (window == nullptr || !SDL_GetWindowSize(window, &w, &h) || w <= 0 || h <= 0) return;
    if (sh::phone::kPhone) {
        // SDL's area also leaves out where the system's gestures begin; a button may lie there.
        const auto cut = sh::phone::cutout();
        safe = {cut[0], cut[1], w - cut[0] - cut[2], h - cut[1] - cut[3]};
    } else if (!SDL_GetWindowSafeArea(window, &safe)) {
        safe = {};
    }
    if (safe.w <= 0 || safe.h <= 0) safe = {0, 0, w, h};
    window_w_ = static_cast<float>(w), window_h_ = static_cast<float>(h);
    const float kx = static_cast<float>(s_.renderer.window_width()) / window_w_,
                ky = static_cast<float>(s_.renderer.window_height()) / window_h_;
    area_ = {static_cast<float>(safe.x) * kx, static_cast<float>(safe.y) * ky, static_cast<float>(safe.w) * kx,
             static_cast<float>(safe.h) * ky};
}

void TouchControls::update(double seconds, const Facts& facts) {
    time_ += seconds;
    measure();
    if (const bool forced = show_.get() == "on"; forced != forced_) {
        forced_ = forced;
        SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, forced && !sh::phone::kPhone ? "1" : "0");
        s_.input.set_mouse_is_finger(forced && !sh::phone::kPhone);
        if (forced) s_.input.touch_motion(0.f, 0.f);
    }
    if (read_layout_ != arrangement_.get()) {
        read_layout_ = arrangement_.get();
        if (!layout_.read(read_layout_)) SH_LOG_WARN(INPUT, "touch_layout: not all of it could be read");
    }
    set_mode(facts.mode);
    const auto moves_before = facts_.play.moves;
    facts_ = facts;
    if (arranging_ || mode_ != Mode::Play) {
        health_ = 0;
        return;
    }
    // A button held while he falls into the water is not the button for swimming.
    if (facts.play.moves != moves_before) {
        for (Finger& f : fingers_)
            if (f.role == Role::Button && f.control != TouchControl::Shoot && f.control != TouchControl::Special) {
                hold(f.control, false);
                f.role = Role::Look;
            }
    }
    const bool shown = show_.get() == "on" || (show_.get() == "auto" && s_.input.uses_touch());
    const std::uint32_t wanted = shown ? controls_for(facts.play) : 0;
    visibility_.update(wanted, bit(TouchControl::Press) | bit(TouchControl::Special), static_cast<float>(seconds));
    const std::uint32_t visible = visibility_.visible();
    for (Finger& f : fingers_) {
        if (f.role == Role::Button && (visible & bit(f.control)) == 0) {
            hold(f.control, false);
            f.role = Role::Look;
        }
        if (f.role == Role::Stick && (visible & bit(TouchControl::Stick)) == 0) {
            f.role = Role::None;
            stick_held_ = false;
            stick_push_ = {};
            steer();
        }
        if (f.role != Role::Stick) continue;
        const float r = circle(TouchControl::Stick).r;
        stick_middle_ = sh::input::touch::follow_finger(stick_middle_, f.at, r * kStickReach);
        const auto push =
            sh::input::touch::stick_push(f.at.x - stick_middle_.x, f.at.y - stick_middle_.y, r, kStickDead);
        stick_push_ = {push.x, push.y};
        steer();
    }
    if (camera_stays_ && (visible & bit(TouchControl::Camera)) == 0) {
        camera_stays_ = false;
        hold(TouchControl::Camera, false);
    }
    if (const int lost = health_ - facts.play.health; health_ > 0 && lost > 0 && shown && haptics_.get())
        sh::phone::vibrate(std::clamp(30 + lost / 20, 30, 120),
                           std::clamp(.35f + static_cast<float>(lost) / 2000.f, .35f, 1.f));
    health_ = facts.play.health;
}

// ---- Arranging ------------------------------------------------------------------------------------------------------

void TouchControls::arrange(std::function<void()> done) {
    release_all();
    arranging_ = true;
    ends_arranging_ = false;
    arranged_ = std::move(done);
}

void TouchControls::finish_arranging() {
    arranging_ = false;
    release_all();
    arrangement_.set(layout_.text());
    read_layout_ = arrangement_.get();
    if (const auto done = std::exchange(arranged_, {})) done();
}

void TouchControls::arrange_down(Finger& finger) {
    if (within(fixed_circle(kDonePlace), finger.at, kSlop * area_.h)) return finish_arranging();
    if (within(fixed_circle(kResetPlace), finger.at, kSlop * area_.h)) {
        feel();
        return layout_.reset();
    }
    if (moved_ != TouchControl::Count) {
        // The second one makes it larger and smaller.
        const auto holds = [](const Finger& f) { return f.role == Role::Arrange; };
        const auto first = std::find_if(fingers_.begin(), fingers_.end(), holds);
        if (first == fingers_.end() || std::count_if(fingers_.begin(), fingers_.end(), holds) > 1) return;
        finger.role = Role::Arrange;
        spread_ = std::max(distance(first->at, finger.at), 1.f);
        size_before_ = layout_[static_cast<std::size_t>(moved_)].size;
        return;
    }
    float nearest = kSlop * area_.h;
    for (std::size_t i = 0; i < kTouchControls; ++i) {
        const Circle c = circle(static_cast<TouchControl>(i));
        const float outside = distance({c.x, c.y}, finger.at) - c.r;
        if (outside > nearest) continue;
        nearest = outside;
        moved_ = static_cast<TouchControl>(i);
        spread_ = size_before_ = 0.f;
        grip_ = {c.x - finger.at.x, c.y - finger.at.y};
    }
    if (moved_ == TouchControl::Count) return;
    finger.role = Role::Arrange;
    feel();
}

// The finger that is left goes on moving it from where it is.
void TouchControls::regrip() {
    const auto finger =
        std::find_if(fingers_.begin(), fingers_.end(), [](const Finger& f) { return f.role == Role::Arrange; });
    if (moved_ == TouchControl::Count || finger == fingers_.end()) return;
    const Circle c = circle(moved_);
    grip_ = {c.x - finger->at.x, c.y - finger->at.y};
}

void TouchControls::arrange_moved() {
    if (moved_ == TouchControl::Count) return;
    std::array<const Finger*, 2> two{};
    std::size_t count = 0;
    for (const Finger& f : fingers_)
        if (f.role == Role::Arrange && count < 2) two[count++] = &f;
    const auto index = static_cast<std::size_t>(moved_);
    Place place = layout_[index];
    if (count == 2 && spread_ > 0.f) {
        place.size = size_before_ * distance(two[0]->at, two[1]->at) / spread_;
    } else if (count == 1) {
        place.x = (two[0]->at.x + grip_.x - area_.x) / area_.w;
        place.y = (two[0]->at.y + grip_.y - area_.y) / area_.h;
    }
    layout_.move(index, place);
}

// ---- Pictures -------------------------------------------------------------------------------------------------------

TouchControls::Circle TouchControls::circle(TouchControl control) const {
    return circle_of(layout_[static_cast<std::size_t>(control)], area_, scale_.get());
}

TouchControls::Circle TouchControls::fixed_circle(Place place) const { return circle_of(place, area_, 1.f); }

bool TouchControls::within(const Circle& c, Point at, float slop) { return distance({c.x, c.y}, at) <= c.r + slop; }

void TouchControls::forget_sprites() {
    for (const auto& [key, sprite] : sprites_) s_.renderer.textures().destroy(sprite.texture);
    sprites_.clear();
}

const TouchControls::Sprite& TouchControls::made(int kind, float a, float b, std::string_view icon) {
    // Sizes in quarters of a pixel.
    const std::tuple key{kind, static_cast<int>(std::lround(a * 4.f)), static_cast<int>(std::lround(b * 4.f)),
                         icon.data()};
    if (const auto known = sprites_.find(key); known != sprites_.end()) return known->second;
    if (sprites_.size() > 100) forget_sprites();  // somebody plays with the sizes
    Mask mask;
    switch (kind) {
        case 0:
            mask = sh::input::touch::disc_mask(a);
            break;
        case 1:
            mask = sh::input::touch::ring_mask(a, b);
            break;
        case 2:
            mask = sh::input::touch::halo_mask(a, b);
            break;
        default:
            if (const auto drawing = sh::input::touch::parse_svg_icon(icon))
                mask = icon_mask(drawing.value(), a);
            else
                SH_LOG_ERROR(INPUT, "touch icon: %s", drawing.error().c_str());
            break;
    }
    Sprite sprite;
    if (mask.size > 0) {
        std::vector<std::uint8_t> pixels(mask.alpha.size() * 4, 255);
        for (std::size_t i = 0; i < mask.alpha.size(); ++i) pixels[i * 4 + 3] = mask.alpha[i];
        sh::gfx::TextureOptions options{.wrap_u = sh::gfx::Wrap::Clamp,
                                        .wrap_v = sh::gfx::Wrap::Clamp,
                                        .mips = false,
                                        .filtering = sh::gfx::Filtering::Nearest,
                                        .name = "touch"};
        sprite = {s_.renderer.textures().create(mask.size, mask.size, pixels, options), mask.size};
    }
    return sprites_.emplace(key, sprite).first->second;
}

void TouchControls::sprite(const Sprite& sprite, Point at, const Color& color) {
    if (sprite.size == 0 || color.a <= .004f) return;
    const auto size = static_cast<float>(sprite.size);
    sh::draw2d::SpriteOptions options;
    options.color = color;
    s_.renderer.canvas().sprite(
        sprite.texture, {std::round(at.x) - size * .5f, std::round(at.y) - size * .5f, size, size}, {}, options);
}

void TouchControls::disc(Point at, float r, const Color& color) { sprite(made(0, r, 0.f), at, color); }
void TouchControls::ring(Point at, float r, float width, const Color& color) { sprite(made(1, r, width), at, color); }
void TouchControls::halo(Point at, float r, float spread, const Color& color) { sprite(made(2, r, spread), at, color); }

void TouchControls::draw_button(const Circle& c, std::string_view icon, float opacity, bool lit, const Color& rim) {
    const Point at{c.x, c.y};
    const float line = std::max(1.5f, .055f * c.r);
    halo({c.x, c.y + .04f * c.r}, c.r, .16f * c.r, {0.f, 0.f, 0.f, .30f * opacity});
    if (lit) halo(at, c.r, .22f * c.r, {1.f, .85f, .6f, .30f * opacity});
    disc(at, c.r, lit ? Color{1.f, .8f, .5f, .45f * opacity} : Color{.02f, .02f, .06f, .42f * opacity});
    ring(at, c.r - .5f * line, line, rim.faded(opacity));
    sprite(made(3, 1.16f * c.r, 0.f, icon), at, kInk.faded(opacity));
}

void TouchControls::draw_stick(float opacity) {
    const Circle c = circle(TouchControl::Stick);
    const Point at = stick_held_ ? stick_middle_ : Point{c.x, c.y};
    const float line = std::max(1.5f, .02f * c.r), knob = .42f * c.r;
    // At rest it only says where the thumb may go.
    const float k = opacity * (stick_held_ || arranging_ ? 1.f : .6f);
    halo(at, c.r, .1f * c.r, {0.f, 0.f, 0.f, .20f * k});
    disc(at, c.r, {.02f, .02f, .06f, .26f * k});
    ring(at, c.r - .5f * line, line, {1.f, 1.f, 1.f, .5f * k});
    const Point top{at.x + stick_push_.x * (c.r - .5f * knob), at.y + stick_push_.y * (c.r - .5f * knob)};
    halo({top.x, top.y + .05f * knob}, knob, .2f * knob, {0.f, 0.f, 0.f, .30f * k});
    disc(top, knob, {1.f, 1.f, 1.f, .45f * k});
    ring(top, knob - .5f * line, line, {1.f, 1.f, 1.f, .5f * k});
}

void TouchControls::draw_arranging(float opacity) {
    auto& canvas = s_.renderer.canvas();
    canvas.fill({0.f, 0.f, 0.f, .82f});
    for (std::size_t i = 0; i < kTouchControls; ++i) {
        const auto control = static_cast<TouchControl>(i);
        const float k = std::max(opacity, .5f);
        if (control == TouchControl::Stick)
            draw_stick(k);
        else
            draw_button(circle(control), icon_of(control, PlaySituation::Moves::Ground), k, control == moved_,
                        control == TouchControl::Shoot ? kWarmRim : kRim);
    }
    draw_button(fixed_circle(kDonePlace), icon_of(TouchSign::Done), 1.f, false, {.5f, 1.f, .5f, 1.f});
    draw_button(fixed_circle(kResetPlace), icon_of(TouchSign::Reset), 1.f, false, kRim);
    sh::draw2d::TextStyle style;
    style.size = .042f * area_.h;
    style.align = sh::draw2d::Align::Center;
    style.color = {1.f, 1.f, 1.f, .95f};
    style.wrap = .5f * area_.w;
    style.shadow = {0.f, 0.f, 0.f, .8f};
    style.shadow_offset = std::max(1.f, .002f * area_.h);
    canvas.text(s_.renderer.ui_font(), area_.x + .5f * area_.w, area_.y + .24f * area_.h, s_.strings("touch.arrange"),
                style);
}

void TouchControls::draw() {
    const bool menu = mode_ == Mode::Menu && facts_.back && s_.input.uses_touch();
    const bool movie = mode_ == Mode::Movie && time_ < skip_until_;
    const bool play = mode_ == Mode::Play;
    if (!arranging_ && !menu && !movie && !play) return;
    if (area_.w <= 0.f || area_.h <= 0.f) return;
    auto& canvas = s_.renderer.canvas();
    const auto w = static_cast<float>(s_.renderer.window_width()), h = static_cast<float>(s_.renderer.window_height());
    canvas.set_picture({0.f, 0.f, w, h});
    canvas.set_units_centered(w, h);
    const float opacity = opacity_.get();
    if (arranging_) {
        draw_arranging(opacity);
        if (ends_arranging_) finish_arranging();
    } else if (menu) {
        draw_button(fixed_circle(kBackPlace), icon_of(TouchSign::Back), opacity, false, kRim);
    } else if (movie) {
        const auto left = static_cast<float>(skip_until_ - time_);
        draw_button(fixed_circle(kSkipPlace), icon_of(TouchSign::Skip), std::min(left / .4f, 1.f), false, kRim);
    } else {
        for (std::size_t i = 0; i < kTouchControls; ++i) {
            const auto control = static_cast<TouchControl>(i);
            const float k = visibility_.opacity(i) * opacity;
            if (k <= .01f) continue;
            if (control == TouchControl::Stick) {
                draw_stick(k);
                continue;
            }
            const bool lit = holders(control) > 0 || (control == TouchControl::Camera && camera_stays_);
            draw_button(
                circle(control), icon_of(control, facts_.play.moves), k, lit,
                control == TouchControl::Shoot || control == TouchControl::Special || control == TouchControl::Press
                    ? kWarmRim
                    : kRim);
        }
    }
    s_.renderer.set_canvas_part();
}

}  // namespace blasto::app
