#include "game/player/free_view.h"

#include "game/level/collision.h"
#include "game/math/angles.h"
#include "game/player/player_system.h"
#include "game/weapons/shot_rules.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kAngleMask = 0xFFF;
constexpr s32 kFar = 14000;         // of the line of sight
constexpr s32 kTooNear = 350;       // nearer to the gun than this the line of sight says nothing about the way
constexpr s32 kWidestTurn = 0x2AA;  // 60 degrees: a shot does not leave the gun sideways

s16 angle(s32 value) { return static_cast<s16>(value & kAngleMask); }
s32 signed_angle(s32 value) { return angle_difference(value & kAngleMask, 0); }

Vec3i minus(const Vec3i& a, const Vec3i& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3i plus(const Vec3i& a, const Vec3i& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3s small(const Vec3i& v) {
    const auto part = [](s32 value) { return static_cast<s16>(std::clamp(value, -32767, 32767)); };
    return {part(v.x), part(v.y), part(v.z)};
}
s64 dot(const Vec3i& a, const Vec3i& b) {
    return static_cast<s64>(a.x) * b.x + static_cast<s64>(a.y) * b.y + static_cast<s64>(a.z) * b.z;
}
s32 whole_root(s64 value) {
    s64 low = 0, high = 0x7FFFFFFF;
    while (low < high) {
        const s64 middle = (low + high + 1) / 2;
        if (middle * middle <= value)
            low = middle;
        else
            high = middle - 1;
    }
    return static_cast<s32>(low);
}
Vec3i with_length(const Vec3i& v, s32 length) {
    const s64 now = std::max(whole_root(dot(v, v)), 1);
    const auto part = [&](s32 value) { return static_cast<s32>(static_cast<s64>(value) * length / now); };
    return {part(v.x), part(v.y), part(v.z)};
}

// Where a line passes through an upright cylinder, 0..4096 of its length; -1 = not at all.
s32 meets_body(const Vec3i& eye, const Vec3i& way, const Actor& body) {
    const Vec3i to = minus(body.pos, eye);
    const s64 flat = static_cast<s64>(way.x) * way.x + static_cast<s64>(way.z) * way.z;
    if (flat == 0) return -1;
    const s64 t = (static_cast<s64>(to.x) * way.x + static_cast<s64>(to.z) * way.z) * 4096 / flat;
    if (t <= 0 || t > 4096) return -1;
    const s64 x = to.x - way.x * t / 4096, z = to.z - way.z * t / 4096;
    const s64 radius = std::max<s64>(std::max(body.width, body.depth) / 2, 90) + 40;
    if (x * x + z * z > radius * radius) return -1;
    const s64 y = way.y * t / 4096;
    // Some stand on their place, others have it in the middle.
    const s64 bottom = to.y + (body.bottom_offset == 0 ? 0 : body.height / 2) + 40;
    const s64 top = to.y - (body.bottom_offset == 0 ? body.height : body.height / 2) - 40;
    return y >= top && y <= bottom ? static_cast<s32>(t) : -1;
}

}  // namespace

std::optional<FreeView> free_view(const World& world, int slot) {
    const PlayerState& state = world.player(slot);
    const PlayerBody& body = world.system<PlayerSystem>().body(slot);
    const Actor* camera = world.actor(state.camera);
    if (body.view_active == 0 || camera == nullptr || body.camera_view == static_cast<s32>(CameraView::None))
        return std::nullopt;
    FreeView view;
    view.focus = body.camera_focus;
    view.eye = state.camera_pos;
    view.place = camera->pos;
    view.look = state.camera_rot;
    view.arm = camera->rot;
    view.pitch = body.camera_view_pitch;
    view.highest_arm = body.camera_view == static_cast<s32>(CameraView::Walking) ? kHighestArm : kHighestView;
    view.turned_yaw = signed_angle(body.view_turned_yaw - body.camera_turned_yaw);
    view.turned_pitch = body.view_pitch - body.camera_view_pitch;
    return view;
}

FreeView turned(const FreeView& view, s32 pitch, s32 yaw) {
    FreeView out = view;
    out.pitch = std::clamp(view.pitch + pitch, kLowestView, kHighestView);
    out.look.x = angle(view.look.x + out.pitch - view.pitch);
    out.look.y = angle(view.look.y + yaw);
    out.arm.x = angle(view.arm.x + std::min(out.pitch, view.highest_arm) - std::min(view.pitch, view.highest_arm));
    out.arm.y = angle(view.arm.y + yaw);
    const Vec3i held = apply_rotation(transpose(rot_matrix_yxz(view.arm)), small(minus(view.eye, view.focus)));
    out.eye = plus(view.focus, apply_rotation(rot_matrix_yxz(out.arm), small(held)));
    out.turned_yaw = view.turned_yaw - yaw;
    out.turned_pitch = view.turned_pitch - (out.pitch - view.pitch);
    return out;
}

s32 free_way(World& world, const Vec3i& from, const Vec3i& to) {
    Vec3i way = minus(to, from);
    const s64 length = dot(way, way);
    if (length == 0 || !collision(world).sight(from, way)) return 4096;
    return static_cast<s32>(static_cast<s64>(whole_root(dot(way, way))) * 4096 / whole_root(length));
}

std::optional<AimPoint> aim_point(World& world, int slot) {
    const auto since = free_view(world, slot);
    const PlayerState& state = world.player(slot);
    const Actor* player = world.actor(state.actor);
    if (!since || player == nullptr) return std::nullopt;
    const FreeView view = turned(*since, since->turned_pitch, since->turned_yaw);

    const s32 projection = state.projection_distance > 0 ? state.projection_distance : 240;
    const auto scale = [](s32 value) { return value != 0 ? value : 4096; };
    const Vec3i before_eye{(kCrosshairX - 256) * 4096 / scale(state.view_scale.x),
                           (kCrosshairY - 120) * 4096 / scale(state.view_scale.y),
                           projection * 4096 / scale(state.view_scale.z)};
    const Vec3i ahead = apply_rotation(rot_matrix_yxz(view.look), small(with_length(before_eye, 4096)));
    // What stands between the eye and Blasto is not meant.
    const s64 near = std::max<s64>(dot(minus(player->pos, view.eye), ahead) / 4096, 0) * 3 / 4;
    const auto along = [&](s64 distance) {
        return Vec3i{static_cast<s32>(ahead.x * distance / 4096), static_cast<s32>(ahead.y * distance / 4096),
                     static_cast<s32>(ahead.z * distance / 4096)};
    };
    AimPoint out;
    out.eye = plus(view.eye, along(near));
    const Vec3i whole = along(kFar);
    Vec3i way = whole;
    collision(world).sight(out.eye, way, player);
    s64 seen = dot(way, whole) * 4096 / std::max<s64>(dot(whole, whole), 1);
    for (Actor* other = world.actor(world.game().root_actors); other != nullptr;
         other = world.actor(other->next_sibling)) {
        if ((other->collision_kind & weapons::kShootable) == 0 || other->health <= 0 || other->being_removed != 0)
            continue;
        const s32 at = meets_body(out.eye, whole, *other);
        if (at < 0 || at > seen) continue;
        seen = at;
        out.target = other->self;
    }
    out.point = plus(out.eye, along(static_cast<s64>(kFar) * seen / 4096));
    return out;
}

std::optional<Vec3i> view_shot_direction(World& world, int slot, const Vec3i& from, s32 length) {
    if (world.player(slot).controls_locked != 0) return std::nullopt;
    const auto aim = aim_point(world, slot);
    if (!aim) return std::nullopt;
    const Vec3i to = minus(aim->point, from), looks = minus(aim->point, aim->eye);
    const s64 distance = whole_root(dot(to, to));
    const s64 cosine = dot(to, looks) / std::max<s64>(distance * whole_root(dot(looks, looks)) / 4096, 1);
    const bool sideways = distance < kTooNear || cosine < rcos(kWidestTurn);
    return with_length(sideways && dot(looks, looks) != 0 ? looks : to, length);
}

}  // namespace blasto
