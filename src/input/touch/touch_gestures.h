// The arithmetic of the touch controls: the stick that lies where the thumb does, controls that come and go.
#pragma once

#include "input/touch/touch_layout.h"

#include <cstdint>
#include <vector>

namespace sh::input::touch {

struct Push {
    float x = 0.f, y = 0.f;  // -1..1, +y down
};
// The finger `dx`, `dy` pixels from the middle of a stick of `radius`. Within `dead` (a share of the radius) it rests;
// from there on it grows from 0, in the direction of the finger.
Push stick_push(float dx, float dy, float radius, float dead);

// The middle of the stick follows a finger that is farther away than `reach` pixels, so that the way back is never
// longer than the way out.
Point follow_finger(Point middle, Point finger, float reach);

// Which controls show and how strongly. One comes back a moment after it is wanted again and stays a moment after it is
// not, so that nothing flickers while the reason for it wavers.
class Visibility {
public:
    static constexpr float kDelay = 0.1f, kFade = 0.15f, kLinger = 0.3f;  // seconds

    explicit Visibility(std::size_t controls) : states_(controls) {}

    // `wanted`: a bit for each control. `lingers`: those that stay for kLinger; the others go at once.
    void update(std::uint32_t wanted, std::uint32_t lingers, float seconds);
    void hide();
    std::uint32_t visible() const { return visible_; }  // those that take a finger
    float opacity(std::size_t control) const { return states_[control].opacity; }

private:
    struct State {
        float wanted_for = 0.f, unwanted_for = 1e9f, opacity = 0.f;
    };
    std::vector<State> states_;
    std::uint32_t visible_ = 0;
};

}  // namespace sh::input::touch
