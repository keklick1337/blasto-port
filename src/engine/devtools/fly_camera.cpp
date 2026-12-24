#include "engine/devtools/fly_camera.h"

#include <algorithm>
#include <cmath>

namespace sh::devtools {

void FlyCamera::start(gfx::Vec3 position, float yaw, float pitch, float speed) {
    position_ = position;
    velocity_ = {};
    yaw_ = yaw;
    pitch_ = pitch;
    speed_ = speed;
}

gfx::Vec3 FlyCamera::direction() const {
    return {std::sin(yaw_) * std::cos(pitch_), std::sin(pitch_), -std::cos(yaw_) * std::cos(pitch_)};
}

void FlyCamera::update(const FlyInput& in, float seconds) {
    yaw_ = std::remainder(yaw_ + in.turn_x, 6.28318531f);
    pitch_ = std::clamp(pitch_ + in.turn_y, -1.55f, 1.55f);
    speed_ = std::clamp(speed_ * std::pow(1.25f, static_cast<float>(in.speed_steps)), 1e-3f, 1e6f);
    const gfx::Vec3 ahead = direction();
    const gfx::Vec3 side{std::cos(yaw_), 0.f, std::sin(yaw_)};
    const float speed = speed_ * (in.fast ? 4.f : 1.f) * (in.slow ? 0.2f : 1.f);
    const gfx::Vec3 wanted{(ahead.x * in.forward + side.x * in.right) * speed,
                           (ahead.y * in.forward + in.up) * speed,
                           (ahead.z * in.forward + side.z * in.right) * speed};
    // Starts and stops softly; the same at every frame rate.
    const float k = 1.f - std::exp(-12.f * seconds);
    velocity_.x += (wanted.x - velocity_.x) * k;
    velocity_.y += (wanted.y - velocity_.y) * k;
    velocity_.z += (wanted.z - velocity_.z) * k;
    position_.x += velocity_.x * seconds;
    position_.y += velocity_.y * seconds;
    position_.z += velocity_.z * seconds;
}

gfx::Mat4 FlyCamera::view() const {
    const gfx::Vec3 d = direction();
    return gfx::look_at(position_, {position_.x + d.x, position_.y + d.y, position_.z + d.z}, {0.f, 1.f, 0.f});
}

}  // namespace sh::devtools
