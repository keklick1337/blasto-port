#include "view/world/eye_track.h"

#include "game/player/free_view.h"
#include "game/player/player_system.h"
#include "game/world.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace blasto::view {
namespace {

constexpr float kTurn = 2.f * std::numbers::pi_v<float> / 4096.f;
constexpr float kLookZoom = 1.5f;
constexpr double kZoomTime = 0.06;                        // seconds to go two thirds of the way
constexpr float kPullSpeed = 45.f, kReleaseSpeed = 12.f;  // of a spring that does not swing, 1/s

Vec3 whole(const Vec3i& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }
Vec3 whole(const Vec3s& v) { return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)}; }

sh::gfx::Mat4 matrix(const Vec3& angles) {
    return sh::gfx::rotation_y(angles.y * kTurn) * sh::gfx::rotation_x(angles.x * kTurn) *
           sh::gfx::rotation_z(angles.z * kTurn);
}
Vec3 turned_back(const sh::gfx::Mat4& m, const Vec3& v) {
    return {m.at(0, 0) * v.x + m.at(1, 0) * v.y + m.at(2, 0) * v.z,
            m.at(0, 1) * v.x + m.at(1, 1) * v.y + m.at(2, 1) * v.z,
            m.at(0, 2) * v.x + m.at(1, 2) * v.y + m.at(2, 2) * v.z};
}
Vec3 lerp_angles(const Vec3& a, const Vec3& b, float t) {
    return {lerp_angle(a.x, b.x, t), lerp_angle(a.y, b.y, t), lerp_angle(a.z, b.z, t)};
}
float toward(float value, float wanted, double seconds, double time) {
    return wanted + (value - wanted) * static_cast<float>(std::exp(-seconds / time));
}

Camera simulated_camera(const PlayerState& p) {
    Camera c;
    c.pos = whole(p.camera_pos);
    c.angles = whole(p.camera_rot);
    const auto scale = [](s32 v) { return v != 0 ? static_cast<float>(v) / 4096.f : 1.f; };
    c.scale = {scale(p.view_scale.x), scale(p.view_scale.y), scale(p.view_scale.z)};
    if (p.projection_distance > 0) c.projection = static_cast<float>(p.projection_distance);
    return c;
}

// The crosshair keeps its place on the screen when the picture's angle is another one than the simulation takes aim
// with: the eye looks higher or lower instead.
float crosshair_lift(const Camera& camera, float narrow) {
    const float rise = static_cast<float>(120 - kCrosshairY) / camera.projection * camera.scale.z / camera.scale.y;
    return (std::atan(rise) - std::atan(rise / narrow)) / kTurn;
}

}  // namespace

void EyeTrack::reset() {
    fresh_ = true;
    cut_ = false;
    before_ = now_ = last_ = {};
    reach_ = zoom_ = 1.f;
    reach_speed_ = 0.f;
}

void EyeTrack::settle(Moment& m) {
    if (!m.turns) return;
    m.camera.pos = m.focus + matrix(m.arm).direction(m.held);
    m.camera.angles = m.look;
}

void EyeTrack::turn(Moment& m, Look by) {
    if (!m.turns) return;
    const float pitch =
        std::clamp(m.pitch + by.pitch, static_cast<float>(kLowestView), static_cast<float>(kHighestView));
    m.look.x += pitch - m.pitch;
    m.look.y += by.yaw;
    m.arm.x += std::min(pitch, m.highest_arm) - std::min(m.pitch, m.highest_arm);
    m.arm.y += by.yaw;
    m.pitch = pitch;
    settle(m);
}

EyeTrack::Moment EyeTrack::between(const Moment& a, const Moment& b, float t) {
    Moment m = b;
    m.camera.scale = lerp(a.camera.scale, b.camera.scale, t);
    m.camera.projection = lerp(a.camera.projection, b.camera.projection, t);
    if (a.turns && b.turns) {
        m.focus = lerp(a.focus, b.focus, t);
        m.held = lerp(a.held, b.held, t);
        m.arm = lerp_angles(a.arm, b.arm, t);
        m.look = lerp_angles(a.look, b.look, t);
        m.pitch = lerp(a.pitch, b.pitch, t);
        m.highest_arm = lerp(a.highest_arm, b.highest_arm, t);
        settle(m);
        return m;
    }
    m.camera.pos = lerp(a.camera.pos, b.camera.pos, t);
    m.camera.angles = lerp_angles(a.camera.angles, b.camera.angles, t);
    if (!b.turns) return m;
    // It is only just becoming one that turns: from the place in between it goes round what it will go round.
    m.look = m.camera.angles;
    m.held = turned_back(matrix(m.arm), m.camera.pos - m.focus);
    return m;
}

void EyeTrack::tick(const World& world, int slot) {
    const PlayerState& state = world.player(slot);
    Moment next;
    next.camera = simulated_camera(state);
    if (const auto view = free_view(world, slot)) {
        next.turns = true;
        next.looks = state.camera && world.actor(state.camera)->script_short_a == static_cast<s16>(CameraMode::Look);
        next.focus = whole(view->focus);
        next.place = whole(view->place);
        next.arm = whole(view->arm);
        next.look = whole(view->look);
        next.held = turned_back(matrix(next.arm), whole(view->eye) - next.focus);
        next.pitch = static_cast<float>(view->pitch);
        next.highest_arm = static_cast<float>(view->highest_arm);
        // The camera is a tick old, what the player did since is in the world already.
        turn(next, {static_cast<float>(view->turned_yaw), static_cast<float>(view->turned_pitch)});
    }

    // The pictures so far have shown the turn this tick was given.
    const PlayerInput& input = world.input().players[static_cast<std::size_t>(slot)];
    const Look given{static_cast<float>(input.view_yaw), static_cast<float>(input.view_pitch)};
    Moment older = last_;
    last_ = now_;
    before_ = now_;
    turn(older, given);
    turn(before_, given);
    turn(last_, given);
    now_ = next;
    cut_ = !fresh_ && is_cut(older.camera, before_.camera, now_.camera, cut_);
    if (fresh_ || cut_) before_ = now_;
    if (fresh_) last_ = now_;
    fresh_ = false;
}

Camera EyeTrack::at(const Picture& picture, const Walls& walls) {
    const float a = picture.alpha;
    Moment m = between(before_, now_, a);
    const float share = before_.turns ? 1.f : a;
    turn(m, {picture.since_tick.yaw * share, picture.since_tick.pitch * share});
    Camera camera = m.camera;

    zoom_ = cut_ && !now_.looks ? 1.f
                                : toward(zoom_, now_.turns && now_.looks ? kLookZoom : 1.f, picture.seconds, kZoomTime);
    if (m.turns && walls) {
        // The simulation keeps its camera before the walls but goes there slowly, and does not know of the last turn.
        // What it lets the camera pass through the picture does as well.
        const float free = walls(now_.focus, now_.place) < 1.f ? 1.f : walls(m.focus, m.camera.pos);
        // Not at once: what comes between for a moment (a pillar the view sweeps over) shall not throw the eye about.
        const float spring = free < reach_ ? kPullSpeed : kReleaseSpeed, t = static_cast<float>(picture.seconds);
        const float away = reach_ - free, pace = reach_speed_ + spring * away, rest = std::exp(-spring * t);
        reach_ = std::clamp(free + (away + pace * t) * rest, 0.f, 1.f);
        reach_speed_ = (reach_speed_ - spring * pace * t) * rest;
        if (reach_ < 0.999f) camera.pos = lerp(m.focus, m.camera.pos, reach_);
    } else {
        reach_ = 1.f;
        reach_speed_ = 0.f;
    }
    const float narrow = picture.narrow * zoom_;
    const float turning = lerp(before_.turns ? 1.f : 0.f, now_.turns ? 1.f : 0.f, a);
    camera.angles.x += crosshair_lift(camera, narrow) * turning;
    camera.projection *= narrow;
    camera.enlarged = narrow;
    return camera;
}

}  // namespace blasto::view
