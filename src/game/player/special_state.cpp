#include "game/player/player_controller.h"

#include <array>
#include <span>

namespace blasto {
namespace {

constexpr s32 kKindMud = 3;      // of body_effects
constexpr s32 kSoundYoyo = 0xC;  // while the idle performance 2 runs
constexpr s32 kLeft = 0x100;
constexpr s32 kRight = 0x200;

struct Step {
    s32 frame;
    s32 step;
};
// Steps of the idle performances.
constexpr Step kSteps5[] = {{0x32D, kLeft}, {0x34F, kRight}, {0x352, kLeft}};
constexpr Step kSteps6[] = {{0x32B, kRight}, {0x332, kRight}, {0x339, kRight}, {0x33F, kRight},
                            {0x346, kRight}, {0x34D, kRight}, {0x353, kRight}};
constexpr Step kSteps7[] = {{0x32C, kLeft}, {0x332, kRight}, {0x338, kLeft}, {0x33E, kRight},
                            {0x344, kLeft}, {0x34A, kRight}, {0x350, kLeft}, {0x352, kRight}};
constexpr Step kSteps8[] = {{0x32C, kRight}, {0x336, kRight}, {0x33A, kRight}};

}  // namespace

void PlayerController::perform_idle() {
    const s32 status = self.anim_status;
    const s32 before = self.anim_frame;
    body.can_act = 1;
    once(self.anim_id, 0x80, 0x40);
    if (self.move_speed != 0 || body.held != 0 || self.anim_status == kAnimFinished ||
        camera_mode() != CameraMode::Follow || (status == kAnimStarted && body.idle_frames != 0) ||
        status == kAnimFinished) {
        restart_base_anim(anim::kIdle);
    }
    stop_at_edge();
    if (body.idle_frames == 0) body.idle_frames = 1;

    std::span<const Step> steps;
    switch (self.anim_id) {
        case 2:
            for (const s32 frame : {0x32A, 0x32E, 0x332, 0x336}) {
                links.anim_sound(self, false, before, self.anim_frame, frame, kBankEffects, kSoundYoyo);
            }
            break;
        case 5:
            steps = kSteps5;
            break;
        case 6:
            steps = kSteps6;
            break;
        case 7:
            steps = kSteps7;
            break;
        case 8:
            steps = kSteps8;
            break;
        default:
            break;
    }
    for (const Step& step : steps) links.anim_step(self, false, before, self.anim_frame, step.frame, step.step);
}

void PlayerController::sink_dead() {
    state.controls_locked = 1;
    self.forward_speed = 0;
    self.move_speed = 0;
    self.pos.y = self.prev_pos.y;
    if (self.anim_id != 0) {
        // The surface is put at his feet, so that only the ripples are seen.
        if (self.water_y != self.pos.y) body.water_before_death = self.water_y;
        self.water_y = self.pos.y;
    }
    body.wanted_yaw = self.rot.y;
    if (self.anim_id == 1) links.body_effects(self, kKindMud);
    if (once(self.anim_id, 0x80, 0x40) == kAnimFinished) {
        if (self.anim_id != 2) {
            self.scale.y = 0;
            self.hidden = 1;
        }
        self.water_y = body.water_before_death;
        request_game_exit(world, slot, kExitDied);
    }
}

void PlayerController::update_special_anim() {
    switch (static_cast<u16>(self.requested_anim_set)) {
        case 11:
            perform_idle();
            break;
        case 13:
            sink_dead();
            break;
        case 4:
        case 10: {
            self.move_speed = 0;
            body.wanted_yaw = self.rot.y;
            const s32 speed = links.anim_speed(self);
            const s32 blend = links.anim_blend_speed(self);
            if (self.anim_once == 1) {
                once(self.anim_id, speed, blend);
            } else {
                loop(self.anim_id, speed, blend);
            }
            break;
        }
        default:
            once(self.anim_id, 0x80, 0x40);
            break;
    }
}

}  // namespace blasto
