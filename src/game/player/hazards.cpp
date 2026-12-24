#include "game/player/player_controller.h"

namespace blasto {
namespace {

constexpr s32 kDeathFrames = 120;
constexpr s32 kVoiceBurning = 12;
constexpr s32 kBurnedByFire = 2;  // kinds of body_effects
constexpr s32 kBurnedByLava = 7;

}  // namespace

s32 PlayerController::die(s32 anim_set, s32 anim) {
    if (game.level_ending != 0) return anim;
    if (body.death == 0) {
        self.upper_body_bone_limit = 0;
        self.move_speed = 0;
        self.forward_speed = 0;
        self.vel.x = 0;
        self.vel.z = 0;
        self.rot.x = 0;
        self.rot.z = 0;
        state.controls_locked = 1;
        self.script_short_a = 0;
        body.death = (anim_set << 8) | (anim & 0xFF);
        self.flags |= 0x20;
        if (anim < 0) {
            body.death_delay = anim;
            return 0;
        }
        return start_anim_set(carrying() ? 1 : anim_set, anim, anim::kDie);
    }
    if (anim < 0 && body.death_delay == -1) body.death_delay = anim;
    if (body.death_delay < -1) {
        ++body.death_delay;
        if (body.death_delay >= -1) {
            request_game_exit(world, slot, kExitDied);
            body.death_delay = 0;
        }
    }
    return anim;
}

void PlayerController::die_burning() {
    die(0, -0x50);
    world.scripts().start(self.self, "blashto", "OBJ");
}

void PlayerController::update_death() {
    s32 set = body.death >> 8;
    const s32 anim = body.death & 0xFF;
    if (body.death == 0) {
        body.death_frames_left = kDeathFrames;
    } else {
        --body.death_frames_left;
    }
    if (set == 0 && carrying()) set = 1;
    // Something else changed the animation: start the death again.
    if ((anim & 0x80) == 0 && body.death != 0 &&
        (set != static_cast<u16>(self.active_anim_set) || anim != self.anim_id)) {
        body.death = 0;
        die(set, anim);
    }
    if (body.death_frames_left <= 0) request_game_exit(world, slot, kExitDied);
}

void PlayerController::apply_hazard_damage(s32 anim_set, s32 anim) {
    if (self.health > 0 && body.hazard == 0 && (self.contact_flags & kContactLethal) == 0) return;
    if (state.invulnerable != 0 || body.death != 0) return;
    const auto hazard = static_cast<HazardType>(body.hazard);
    s32 damage = 0;
    if (hazard == HazardType::LavaWall) damage = 8000;
    if (hazard == HazardType::Fire || hazard == HazardType::Deadly) damage = 300;
    if (damage != 0 && --body.hazard_voice_timer < 0) {
        links.voice_hurt(self, kVoiceBurning, self.health - damage);
        body.hazard_voice_timer = 15;
    }
    if (game.level_ending == 0) self.health = static_cast<s16>(self.health - damage);
    if (Actor* pack = jetpack(); self.health <= 0 && pack != nullptr && pack->hidden == 0) {
        links.jetpack_breaks(self);
        pack->hidden = 1;
    }
    if ((self.contact_flags & kContactCrushed) == kContactCrushed) {
        if (mode() == MovementMode::Ground) {
            die(0, anim::kCrushed);
            links.sound(kBankBlasto, 0x27);
        } else {
            die(anim_set, anim);
        }
        return;
    }
    if (self.health > 0) {
        if (body.frames_since_hurt >= 11 && self.upper_anim_id != anim::kStumble && self.anim_id != anim::kHit) {
            links.upper_anim_set(self, anim::kStumble);
        }
        return;
    }
    if (hazard == HazardType::None || mode() != MovementMode::Ground) {
        die(anim_set, anim);
        return;
    }
    switch (hazard) {
        case HazardType::Fire:
            die_burning();
            links.body_effects(self, kBurnedByFire);
            break;
        case HazardType::LavaWall:
            die_burning();
            links.body_effects(self, kBurnedByLava);
            break;
        case HazardType::Deadly:
            die(0, anim::kDie);
            break;
        default:
            break;
    }
}

// An edge with a drop of 1500 or a slope too steep to stand on ahead: the step is taken back.
bool PlayerController::stop_at_edge() {
    Surface below;
    bool floor = contact(ContactSlot::Floor, below);
    if (self.floor_triangle > 0 && body.floor_normal.y < 0x2BC) floor = false;
    if (self.floor_y - self.pos.y < 0x5DD && floor) return false;
    self.vel = {0, self.gravity, 0};
    self.pos = self.prev_pos;
    self.floor_y = self.prev_pos.y;
    self.contact_flags |= kContactFloor;
    return true;
}

// Switches, doors and buttons are tagged polygons: a script waits for the message of its use.
void PlayerController::use_surface(const Surface& surface) {
    const EntityRef object = links.find_tagged(surface.tag(), surface.tag_id);
    if (!object) return;
    const s32 args[5] = {surface.tag_value, self.pos.x, self.pos.y, self.pos.z, self.self.id};
    world.scripts().send_message(object, {}, -1, args);
}

s32 kill_player(World& world, int slot, s32 anim_set, s32 anim) {
    return PlayerController(world, slot).die(anim_set, anim);
}

void respawn_player(World& world, int slot, s32 reason) { PlayerController(world, slot).respawn(reason); }

void request_game_exit(World& world, int slot, s32 reason) {
    PlayerBody& body = world.system<PlayerSystem>().body(slot);
    if (body.exit_reason != 0) return;
    body.exit_reason = reason;
    world.scripts().start(world.player(slot).actor, "makskul", "OBJ");
    world.scripts().start_for(slot, world.game().self, "drawmen", "GLOBAL");
}

void damage_actor(World& world, Actor& actor, EntityRef attacker, s32 amount) {
    actor.health = static_cast<s16>(actor.health - amount);
    if (world.player_slot_of(actor.self) >= 0) actor.contact_flags |= kContactHurt;
    world.scripts().raise_event(actor.self, actor.health > 0 ? 5 : 2, attacker.id);
}

}  // namespace blasto
