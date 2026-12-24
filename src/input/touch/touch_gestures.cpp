#include "input/touch/touch_gestures.h"

#include <algorithm>
#include <cmath>

namespace sh::input::touch {

Push stick_push(float dx, float dy, float radius, float dead) {
    const float length = std::hypot(dx, dy);
    if (radius <= 0.f || length <= radius * dead) return {};
    const float strength = std::min((length / radius - dead) / (1.f - dead), 1.f);
    return {dx / length * strength, dy / length * strength};
}

Point follow_finger(Point middle, Point finger, float reach) {
    const float dx = finger.x - middle.x, dy = finger.y - middle.y, length = std::hypot(dx, dy);
    if (length <= reach) return middle;
    const float part = (length - reach) / length;
    return {middle.x + dx * part, middle.y + dy * part};
}

void Visibility::update(std::uint32_t wanted, std::uint32_t lingers, float seconds) {
    visible_ = 0;
    for (std::size_t i = 0; i < states_.size(); ++i) {
        State& s = states_[i];
        const bool now = (wanted >> i & 1) != 0;
        s.wanted_for = now ? s.wanted_for + seconds : 0.f;
        s.unwanted_for = now ? 0.f : s.unwanted_for + seconds;
        const bool was = s.opacity > 0.f;
        const bool shows =
            now ? was || s.wanted_for >= kDelay : was && (lingers >> i & 1) != 0 && s.unwanted_for < kLinger;
        s.opacity = std::clamp(s.opacity + (shows ? seconds : -seconds) / kFade, 0.f, 1.f);
        if (shows) visible_ |= 1u << i;
    }
}

void Visibility::hide() {
    std::fill(states_.begin(), states_.end(), State{});
    visible_ = 0;
}

}  // namespace sh::input::touch
