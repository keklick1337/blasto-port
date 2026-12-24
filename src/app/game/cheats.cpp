#include "app/game/cheats.h"

#include "game/world.h"

namespace blasto::app {

void Cheats::after_tick(World& world, const PlayerInput& input) {
    PlayerState& player = world.player(0);
    if (god) player.invulnerable = 1;
    Actor* body = world.actor(player.actor);
    if (!noclip || body == nullptr || world.game().paused != 0) {
        flying_ = flying_ && noclip;
        return;
    }
    if (!flying_) place_ = body->pos;
    flying_ = true;
    constexpr s32 kSpeed = 160;
    const s32 yaw = player.camera_rot.y, along = input.left_y * kSpeed / 127, across = input.left_x * kSpeed / 127;
    place_.x += (rsin(yaw) * along + rsin(yaw + 1024) * across) / 4096;
    place_.z += (rsin(yaw + 1024) * along - rsin(yaw) * across) / 4096;
    if ((input.buttons & kButtonCross) != 0) place_.y -= kSpeed;
    if ((input.buttons & kButtonDown) != 0) place_.y += kSpeed;
    body->pos = place_;
    body->vel = {};
    body->local_vel = {};
}

}  // namespace blasto::app
