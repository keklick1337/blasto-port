#include "game/actors/actors.h"
#include "game/actors/anim.h"
#include "game/math/angles.h"
#include "game/math/fixed.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <cstdlib>
#include <optional>

// The update every actor has that is not a player or a camera: senses, turning, looking, animation.
// [8004BB00, 8004BBC8, 8004BE14, 8004BE64, 8004BE8C]
namespace blasto {
namespace {

// Actor::sense_flags: what to look after.
enum Sense : s32 {
    kSight = 1,
    kNear = 2,
    kReach = 4,
    kGround = 8,
    kTurn = 0x10,            // yaw towards turn_target
    kLook = 0x20,            // look_bone towards look_target
    kSecondLook = 0x40,      // second_look_bone
    kWater = 0x80,           // keeps in the water
    kAnimate = 0x10000,      // advances the animation, shoots and makes sounds at its frames
    kStays = 0x20000,        // is not removed when it is far away
    kKeepsGround = 0x40000,  // is put back when it leaves its floor or its water; as a result: it was put back
    kHover = 0x100000,       // rises or sinks to the height script_int_a
    kTurnBoth = 0x400000,    // yaw and pitch towards turn_target
    kNearPlayers = 0x800000,
};
// Actor::sense_results has the same bits for "yes" and these for "no"; each has its event.
struct Outcome {
    s32 bit;
    s32 event;
};
constexpr Outcome kSeen{1, 0xB}, kNotSeen{0x100, 0x14};
constexpr Outcome kNearYes{2, 0xC}, kNearNo{0x200, 0x15};
constexpr Outcome kReached{4, 0xD}, kNotReached{0x400, 0x16};
constexpr Outcome kEdge{8, 0xE}, kGroundOk{0x800, 0x17};
constexpr Outcome kTurned{0x10, 0xF}, kTurning{0x1000, 0x18};
constexpr Outcome kLooks{0x20, 0x10}, kLooking{0x2000, 0x19};
constexpr Outcome kSecondLooks{0x40, 0x11}, kSecondLooking{0x4000, 0x1A};
constexpr Outcome kInWater{0x80, 0x12}, kOutOfWater{0x8000, 0x1B};
constexpr s32 kFarAwayEvent = 0x1D;

constexpr s32 kNoHome = 1234567890;  // home_pos.y before a script or a placement sets it
constexpr s32 kDefaultRange = 7000;
constexpr s32 kMaxRange = 0x7FBC;
constexpr s32 kFallHeight = 200;
constexpr s32 kSteepNormal = 0xC4E;
constexpr s32 kRunAnim = 0xE;  // blended in at once

constexpr s16 low12(s32 value) { return static_cast<s16>(value & 0xFFF); }
constexpr s32 divisor_or_default(s32 divisor) { return divisor != 0 ? divisor : 8; }

struct Contacts {
    s32 flags, ground, wall, ledge;
};

struct Direction {
    s32 pitch = 0;
    s32 yaw = 0;
};

class GenericUpdate {
public:
    GenericUpdate(World& world, Actor& actor)
        : world_(world),
          system_(actors(world)),
          self_(actor),
          player_(world.player(world.nearest_player(actor.pos))),
          target_(world.actor(player_.actor)),
          character_(system_.character(actor)),
          before_(actor.sense_results),
          contacts_{actor.contact_flags, actor.ground_triangle, actor.wall_triangle, actor.ledge_triangle} {}

    void run() {
        self_.sense_results = 0;
        if (target_ != nullptr && leaves()) return;
        if (self_.forward_speed != 0) add_rotated_forward(self_.vel, self_.rot, self_.forward_speed);
        if (senses(kAnimate) && character_ != nullptr) animate();
        if (target_ != nullptr) {
            if (senses(kSight)) sight();
            if (senses(kNear | kNearPlayers)) near();
            if (senses(kReach)) report(self_.player_distance_squared < reach_squared() ? kReached : kNotReached);
        }
        if (senses(kGround)) ground();
        if (senses(kWater)) water();
        if (senses(kTurn)) turn();
        if (senses(kTurnBoth)) turn_both();
        if (senses(kLook)) look();
        if (senses(kSecondLook)) second_look();
        if (senses(kHover)) hover();
    }

private:
    bool senses(s32 flags) const { return (self_.sense_flags & flags) != 0; }
    bool aim_is_off() const { return player_.invisible != 0 && self_.damage != 0; }

    // Sets the bit; the event comes when it was not set in the last tick.  // [800407BC]
    void report(Outcome outcome) {
        if ((before_ & outcome.bit) == 0) world_.scripts().raise_event(self_.self, outcome.event);
        self_.sense_results |= outcome.bit;
    }

    // Is it too far away to live on?
    bool leaves() {
        const bool placed = self_.placement != 0;
        const bool part_of_level =
            placed && system_.data(self_).rigid != nullptr && system_.links().placement_is_object(self_);
        s32 range = character_ != nullptr ? character_->active_range : kDefaultRange;
        if (part_of_level) {
            const LevelInstance* level = world_.level(self_.level);
            range = (level != nullptr ? level->view_distance : 0) + self_.radius + 0xB00;
        }
        if (placed && system_.links().placement_range(self_) != 0) range = system_.links().placement_range(self_);
        range = std::clamp(range, -kMaxRange, kMaxRange);

        if (self_.screen_space != 0 || self_.parent || self_.home_pos.y == kNoHome) return false;
        if (part_of_level && system_.links().player_in_air(world_.nearest_player(self_.pos))) return false;
        const Actor* camera = world_.actor(player_.camera);
        const bool filmed = camera != nullptr && camera->creator == self_.self;
        ScriptSystem& scripts = world_.scripts();
        if (std::abs(wrap_sub(self_.pos.y, self_.home_pos.y)) > 0x4000) {  // it fell out of the world
            if (!senses(kStays)) {
                if (placed) system_.links().placement_gone(self_);
                if (!filmed) world_.remove_actor(self_);
                scripts.raise_event(self_.self, kFarAwayEvent, 1);
                return true;
            }
            scripts.raise_event(self_.self, kFarAwayEvent, 1);
        }
        if (range * range < self_.player_distance_squared &&
            range * range < distance_squared(self_.home_pos, target_->pos)) {
            scripts.raise_event(self_.self, kFarAwayEvent, 0);
            if (!senses(kStays) && !filmed) {
                world_.remove_actor(self_);
                return true;
            }
        }
        return false;
    }

    void animate() {
        const s32 blend = self_.anim_id == kRunAnim ? 0x100 : character_->blend_speed;
        (self_.anim_once == 1 ? anim_once : anim_loop)(world_, self_, self_.anim_id, character_->anim_speed, blend);
        constexpr s32 kOtherWeapon = 1000 * 0x100;
        for (const s16 entry : character_->attack_frames) {
            const s32 frame = entry * 0x100;
            if (frame <= 0) break;
            if (self_.anim_frame != frame && self_.anim_frame != frame - kOtherWeapon) continue;
            const CharacterWeapon& weapon = character_->weapons[self_.anim_frame == frame ? 0 : 1];
            system_.links().shoot(self_, weapon.kind,
                                  {static_cast<s16>(weapon.muzzle.x), static_cast<s16>(weapon.muzzle.y),
                                   static_cast<s16>(weapon.muzzle.z)});
        }
        for (const AnimSound& sound : character_->sounds) {
            if (sound.frame == 0) break;
            if (self_.anim_frame != sound.frame * 0x100) continue;
            if (sound.sound >= 0x100) {
                system_.links().footstep(self_, sound.sound | floor_surface());
            } else {
                system_.links().play_sound(self_, sound.sound);
            }
        }
    }

    // Kind of the floor below it, or of the last floor somebody stood on.  // [8004D378]
    s32 floor_surface() {
        if (self_.floor_triangle != 0) system_.last_floor_surface = system_.links().floor_below(self_).surface;
        return system_.last_floor_surface;
    }

    s32 reach_squared() const {
        const s32 range = character_ != nullptr ? character_->touch_range : 0;
        return self_.near_range_squared_bonus + range * range;
    }

    void sight() {
        const s32 range = character_ != nullptr ? character_->view_range : 0;
        const s32 cone = character_ != nullptr ? character_->view_angle : 0x400;
        const Vec3i d{wrap_sub(self_.pos.x, target_->pos.x), wrap_sub(self_.pos.y, target_->pos.y),
                      wrap_sub(self_.pos.z, target_->pos.z)};
        if (self_.player_distance_squared < range * range + self_.sight_range_squared_bonus &&
            std::abs(angle_difference(self_.rot.y, heading_of(d.x, d.z))) < cone) {
            // The original compares squares: only a target far above or below leaves the cone.
            const s32 slope = heading_of(wrap_add(wrap_mul(d.x, d.x), wrap_mul(d.z, d.z)), wrap_mul(d.y, d.y));
            const s32 pitch = self_.rot.x + self_.view_pitch_offset;
            if (std::abs(angle_difference((pitch - 0x400) & 0xFFF, slope)) < cone ||
                std::abs(angle_difference((pitch + 0x400) & 0xFFF, slope)) < cone) {
                report(kSeen);
            }
        }
        if ((self_.sense_results & kSeen.bit) == 0) report(kNotSeen);
    }

    // Is a living thing of these kinds near?  // [8005EFD4]
    bool anybody_near(s32 kinds, s32 range_squared) const {
        for (const Actor* other = world_.actor(world_.game().all_actors); other != nullptr;
             other = world_.actor(other->next_actor)) {
            if (other != &self_ && other->being_removed == 0 && (other->collision_kind & kinds) != 0 &&
                distance_squared(other->pos, self_.pos) < range_squared) {
                return true;
            }
        }
        return false;
    }

    void near() {
        const s32 range = reach_squared();
        const s32 kinds = senses(kNear) ? 5 : 7;  // the player and his shots; also enemies
        const bool found = anybody_near(kinds, range * 2) || self_.player_distance_squared < range;
        report(found ? kNearYes : kNearNo);
    }

    // Puts an actor that must not leave its floor back to where it was checked last.  // [8004BB00]
    void return_to_ground() {
        if (!senses(kKeepsGround)) return;
        const Vec3i back = self_.previous_checked_pos;
        if (back.x == 0 || back.y == 0 || back.z == 0) return;
        self_.sense_results |= kKeepsGround;
        self_.contact_flags = contacts_.flags;
        self_.ground_triangle = contacts_.ground;
        self_.wall_triangle = contacts_.wall;
        self_.ledge_triangle = contacts_.ledge;
        self_.pos = self_.last_checked_pos = back;
        self_.floor_y = back.y;
        self_.collision_wait = self_.collision_interval = 0;
        self_.vel.y = 0;
    }

    void ground() {
        bool bad = false;
        if (self_.floor_triangle != 0) {
            constexpr s32 kConveyor = 0xA, kLava = 7;
            const ActorLinks::Floor floor = system_.links().floor_below(self_);
            bad = floor.surface == kConveyor || floor.surface == kLava || floor.normal_y < kSteepNormal;
        }
        if (std::abs(self_.pos.y - self_.prev_pos.y) <= kFallHeight && !bad &&
            (std::abs(self_.pos.y - self_.floor_y) <= kFallHeight || self_.bottom_offset != 0)) {
            report(kGroundOk);
        } else {
            return_to_ground();
            report(kEdge);
        }
    }

    void water() {
        const s32 height = system_.links().water_height(self_.pos.x, self_.pos.z);
        if (height < 0xFFFFF) self_.water_y = height;
        if (self_.water_y >= self_.pos.y) {
            return_to_ground();
            report(kOutOfWater);
        } else {
            report(kInWater);
        }
    }

    // A new error every 32 ticks while the player cannot be seen well.
    s32 aim_error(std::size_t which) {
        if ((world_.game().frame & 0x1F) == 0) system_.aim_errors[which] = world_.random().next() % 1024 - 0x200;
        return system_.aim_errors[which];
    }

    // Where the target of a turn lies. Without a target (it was freed) nothing turns.  // [8004BBC8]
    std::optional<Direction> direction_to(s32 target, const Vec3i& point, std::size_t which) {
        if (target == kTargetAngles) return Direction{-point.x & 0xFFF, point.y};
        Vec3i to = point;
        const Actor* other = nullptr;
        if (target != kTargetPoint) {
            other = world_.actor(EntityRef(target));
            if (other == nullptr) return std::nullopt;
            to = other->pos;
            to.y = other->pos.y - other->height / 2 + other->bottom_offset;
        }
        const s32 dx = wrap_sub(self_.pos.x, to.x), dz = wrap_sub(self_.pos.z, to.z);
        const s32 flat = csqrt(wrap_add(wrap_mul(dx, dx), wrap_mul(dz, dz)) >> 12);
        Direction out{heading_of(wrap_sub(self_.pos.y, to.y), -std::abs(flat)), heading_of(dx, dz)};
        if (other != nullptr && aim_is_off()) out.yaw = (out.yaw + aim_error(which)) & 0xFFF;
        return out;
    }

    // The target is being removed: keep the direction.  // [8004BE14]
    void keep_direction_of_lost_target() {
        if (self_.turn_target == kTargetPoint || self_.turn_target == kTargetAngles) return;
        const Actor* other = world_.actor(EntityRef(self_.turn_target));
        if (other != nullptr && other->being_removed == 0) return;
        self_.turn_target = kTargetAngles;
        self_.turn_point = {self_.rot.x, self_.rot.y, self_.rot.z};
    }

    void turn() {
        s32 wanted = self_.rot.y;
        if (self_.turn_target == kTargetPoint) {
            wanted = heading_of(self_.pos.x - self_.turn_point.x, self_.pos.z - self_.turn_point.z);
        } else if (self_.turn_target == kTargetAngles) {
            wanted = static_cast<s16>(self_.turn_point.y);
        } else if (const Actor* other = world_.actor(EntityRef(self_.turn_target))) {
            wanted = heading_of(self_.pos.x - other->pos.x, self_.pos.z - other->pos.z);
            if (aim_is_off()) wanted = (wanted + aim_error(0)) & 0xFFF;
        }
        const s32 difference = angle_difference(wanted, self_.rot.y);
        if (const s32 step = difference / divisor_or_default(self_.turn_divisor); step != 0) {
            self_.rot.y = low12(self_.rot.y + step);
            report(kTurning);
        } else {
            self_.rot.y = difference / 3 != 0 ? low12(self_.rot.y + difference / 3) : static_cast<s16>(wanted);
            report(kTurned);
        }
        keep_direction_of_lost_target();
    }

    void turn_both() {
        const auto wanted = direction_to(self_.turn_target, self_.turn_point, 1);
        if (wanted) {
            const s32 divisor = divisor_or_default(self_.turn_divisor);
            const s32 yaw = angle_difference(static_cast<s16>(wanted->yaw), self_.rot.y);
            const s32 pitch = angle_difference(-wanted->pitch & 0xFFF, self_.rot.x);
            if (const s32 step = yaw / divisor; step != 0) {
                self_.rot.y = low12(self_.rot.y + step);
                self_.rot.x = low12(self_.rot.x + pitch / divisor);
                report(kTurning);
            } else {
                self_.rot.y = yaw / 3 != 0 ? low12(self_.rot.y + yaw / 3) : low12(wanted->yaw);
                if (self_.rot.x != -wanted->pitch) {
                    if (pitch / divisor != 0) {
                        self_.rot.x = low12(self_.rot.x + pitch / divisor);
                    } else if (pitch / 3 != 0) {
                        self_.rot.x = low12(self_.rot.x + pitch / 3);
                    } else {
                        self_.rot.x = low12(-wanted->pitch);
                    }
                }
                report(kTurned);
            }
        }
        keep_direction_of_lost_target();
    }

    std::optional<Direction> direction_from_eyes(s32 target, const Vec3i& point, std::size_t which) {
        self_.pos.y += self_.look_height_offset;
        const auto out = direction_to(target, point, which);
        self_.pos.y -= self_.look_height_offset;
        return out;
    }

    void look() {
        auto wanted = direction_from_eyes(self_.look_target, self_.look_point, 2);
        if (wanted) {
            if (aim_is_off()) wanted->yaw = (wanted->yaw + aim_error(2)) & 0xFFF;
            const s32 divisor = divisor_or_default(self_.look_divisor);
            const s32 yaw = angle_difference(-wanted->yaw & 0xFFF, (self_.look_rot.y - self_.rot.y) & 0xFFF) / divisor;
            if (yaw != 0) {
                const s32 pitch =
                    angle_difference(-wanted->pitch & 0xFFF, (self_.look_rot.x - self_.rot.x) & 0xFFF) / divisor;
                self_.look_rot.y = low12(self_.look_rot.y + yaw);
                self_.look_rot.x = low12(self_.look_rot.x + pitch);
                report(kLooking);
            } else {
                self_.look_rot.y = low12(self_.rot.y - wanted->yaw);
                self_.look_rot.x = low12(self_.rot.x - wanted->pitch);
                report(kLooks);
            }
        }
        keep_direction_of_lost_target();
    }

    void second_look() {
        const auto wanted = direction_from_eyes(self_.second_look_target, self_.second_look_point, 3);
        if (wanted) {
            const s32 divisor = divisor_or_default(self_.second_look_divisor);
            const s32 yaw =
                angle_difference(-wanted->yaw & 0xFFF, (self_.second_look_rot.y - self_.rot.y) & 0xFFF) / divisor;
            if (yaw != 0) {
                const s32 pitch =
                    angle_difference(-wanted->pitch & 0xFFF, (self_.second_look_rot.x - self_.rot.x) & 0xFFF) / divisor;
                // The original starts from the torso's rotation here.
                self_.second_look_rot.y = low12(self_.torso_rot.y + yaw);
                self_.second_look_rot.x = low12(self_.torso_rot.x + pitch);
                report(kSecondLooking);
            } else {
                self_.second_look_rot.y = low12(self_.rot.y - wanted->yaw);
                self_.second_look_rot.x = low12(self_.rot.x - wanted->pitch);
                report(kSecondLooks);
            }
        }
        keep_direction_of_lost_target();
    }

    void hover() {
        const s32 pull = wrap_mul(wrap_sub(self_.pos.y, self_.script_int_a), 2500) / 4096;
        if (std::abs(pull) > 50) {
            self_.vel.y = std::clamp(self_.vel.y - pull, -60, 60);
        } else {
            self_.vel.y = std::clamp(self_.vel.y + (pull >= 0 ? -1 : 1), -10, 10);
        }
    }

    World& world_;
    ActorSystem& system_;
    Actor& self_;
    const PlayerState& player_;  // the nearest
    const Actor* target_;        // his actor
    const CharacterDef* character_;
    s32 before_;  // sense_results of the last tick
    Contacts contacts_;
};

}  // namespace

void update_generic_actor(World& world, Actor& actor) {
    if (actor.update_kind == static_cast<s32>(ActorUpdate::Generic)) {
        actor.update_kind = static_cast<s32>(ActorUpdate::GenericRunning);
    }
    GenericUpdate(world, actor).run();
}

}  // namespace blasto
