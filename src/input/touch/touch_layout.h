// Controls on a touch screen as plain data: where each one is, what the player's own arrangement looks like as text,
// which of them a finger hits. Which controls there are is the game's table (src/app/touch/touch_controls.cpp).
//
// A place is a centre in shares of the safe area (the screen without its cutout and round corners) and a size in
// shares of its height, so a control stays round and keeps its size on any shape of screen.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sh::input::touch {

struct Point {
    float x = 0.f, y = 0.f;
};

struct Place {
    float x = 0.f, y = 0.f;
    float size = 0.f;  // diameter
    bool operator==(const Place&) const = default;
};

// Of the safe area, in pixels.
struct Area {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

struct Circle {
    float x = 0.f, y = 0.f, r = 0.f;
};

struct ControlInfo {
    std::string_view name;  // in the text
    Place place;            // where it is unless the player moved it
    bool zone = false;      // a finger does not have to hit it: it takes a part of the screen (the stick)
};

class Layout {
public:
    static constexpr float kMinSizeFactor = 0.5f, kMaxSizeFactor = 2.f;  // against the table's size

    explicit Layout(std::span<const ControlInfo> table) : table_(table) { reset(); }

    std::size_t count() const { return places_.size(); }
    const Place& operator[](std::size_t control) const { return places_[control]; }
    // Within the safe area and the limits of its size.
    void move(std::size_t control, Place place);
    void reset();

    // "shoot:.895,.7,.24;jump:..." with the controls that are not where the table has them.
    std::string text() const;
    // What the text does not name, or not readably, is where the table has it. False when something was not readable.
    bool read(std::string_view text);

    // `visible`: a bit for each control. The one whose edge is nearest, among those that hold the point when they are
    // `slop` pixels larger.
    std::optional<std::size_t> hit(const Area& area, float scale, std::uint32_t visible, Point at, float slop) const;

private:
    std::span<const ControlInfo> table_;
    std::vector<Place> places_;
};

// `scale` multiplies every size. On a screen that is less wide than a phone's, sizes follow the width, or the controls
// of one thumb would lie on each other.
Circle circle_of(const Place& place, const Area& area, float scale);

}  // namespace sh::input::touch
