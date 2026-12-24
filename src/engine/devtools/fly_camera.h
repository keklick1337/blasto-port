// A camera that leaves the game and flies through the level: for screenshots and for finding where things are. World
// space as mesh3d has it: +Y up, yaw 0 looks along -Z, a positive pitch looks up.
#pragma once

#include "render/gfx/math.h"

namespace sh::devtools {

struct FlyInput {
    float forward = 0.f, right = 0.f, up = 0.f;  // -1..1
    float turn_x = 0.f, turn_y = 0.f;            // radians this frame: right, up
    bool fast = false, slow = false;
    int speed_steps = 0;                         // the wheel: each step changes the speed by a quarter
};

class FlyCamera {
public:
    // `speed` in world units a second.
    void start(gfx::Vec3 position, float yaw, float pitch, float speed);
    void update(const FlyInput& input, float seconds);

    gfx::Vec3 position() const { return position_; }
    gfx::Vec3 direction() const;
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    float speed() const { return speed_; }
    gfx::Mat4 view() const;

private:
    gfx::Vec3 position_, velocity_;
    float yaw_ = 0.f, pitch_ = 0.f, speed_ = 1.f;
};

}  // namespace sh::devtools
