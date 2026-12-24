#include "game/effects/effects.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {

namespace {

// Drawn within these limits of Sight::depth.
constexpr s32 kNearest = 33;
constexpr s32 kFarthest = 0x7CF + 32;
constexpr s32 kTextureWait = 0x3D;

// -n .. n, without a number of the generator when n is 0.
s32 spread(Random& random, s32 n) { return n != 0 ? random.next() % (n * 2 + 1) - n : 0; }

s16 to_short(s32 value) { return static_cast<s16>(value); }

// A colour a little brighter or darker.  // [80083C00]
s16 vary(s32 color, s32 shade) { return to_short(std::clamp(((color * shade * 40) >> 12) + color, 0, 0xFF)); }

s32 start_speed(Random& random, const EmitterDef& def) {
    const s32 speed = def.vel_y_start;
    if (speed == 0) return 0;
    if ((def.flags & kEmitterRises) != 0) return -speed - random.next() % ((speed >> 1) + 1);
    if ((def.flags & kEmitterRisesABit) != 0) return -(random.next() % speed);
    return spread(random, speed);
}

void start_moving(Random& random, Particle& particle, const EmitterDef& def) {
    particle.offset_x = to_short(spread(random, def.offset_x_spread));
    particle.offset_y = to_short(spread(random, def.offset_y_spread));
    particle.vel_x = to_short(spread(random, def.vel_x_spread));
    particle.vel_y = to_short(start_speed(random, def));
}

void set_color(Random& random, Particle& particle, const EmitterDef& def, s32 red, s32 green, s32 blue) {
    const s32 shade = spread(random, def.shade_spread);
    particle.red = vary(red, shade);
    particle.green = vary(green, shade);
    particle.blue = vary(blue, shade);
}

// [800837D0]
s16 faded(s16 value, s32 step) {
    if (step > 0) return to_short(step >= value ? 0 : value - step);
    return to_short(step < value - 0xFF ? value : value - step);
}

}  // namespace

Emitter* Effects::emitter(s32 handle) {
    if (handle < 1 || handle > kMaxEmitters) return nullptr;
    Emitter& found = emitters_[static_cast<std::size_t>(handle - 1)];
    return found.used != 0 ? &found : nullptr;
}

s32 Effects::create_emitter(s32 type, const Vec3i& pos, s32 count, s32 scale) {
    const EmitterDef* def = emitter_def(type);
    if (def == nullptr) return 0;
    const auto slot = std::ranges::find(emitters_, u8{0}, &Emitter::used);
    if (slot == emitters_.end()) return 0;
    const bool under_water = sight_of(pos, kMaxViewDistance).under_water;
    if ((def->flags & kEmitterAboveWaterOnly) != 0 && under_water) return 0;
    if ((def->flags & kEmitterUnderWaterOnly) != 0 && !under_water) return 0;

    Random& random = world_.random();
    *slot = {};
    slot->used = 1;
    slot->serial = ++serial_;
    slot->type = to_short(type);
    slot->pos = pos;
    slot->view_distance = kMaxViewDistance;
    slot->flags = static_cast<u16>(kEmitterWaitsForTexture | (under_water ? kEmitterMadeUnderWater : 0) |
                                   ((def->flags & kEmitterScalesWithDistance) == 0 ? kEmitterSizeNotFixed : 0));
    slot->frames_left = def->duration;
    slot->particle_count = to_short(std::clamp(count, 0, kMaxParticles));

    const s32 scaled_width = (def->width * scale * 40) >> 12;
    const s32 scaled_height = def->height != 0 ? (def->height * scale * 40) >> 12 : scaled_width;
    for (int i = 0; i < slot->particle_count; ++i) {
        Particle& particle = slot->particles[static_cast<std::size_t>(i)];
        start_moving(random, particle, *def);
        const s32 period = def->respawn_period;
        particle.respawn_period = to_short(period != 0 ? (period >> 1) + ((random.next() % period) >> 1) : 0);
        particle.next_respawn = particle.respawn_period;
        particle.start_delay = to_short(random.below(def->start_delay));
        set_color(random, particle, *def, def->red, def->green, def->blue);
        particle.width = to_short(random.next() % (scaled_width != 0 ? scaled_width : def->width) + 1);
        particle.height = particle.width;
        if (def->height != 0) {
            particle.height = to_short(random.next() % (scaled_height != 0 ? scaled_height : def->height) + 1);
        }
        if ((def->flags & kEmitterSpins) != 0) {
            particle.angle_step = to_short(random.next() % 64 - 32);
            random.next();  // for a value nobody reads
        }
    }
    return static_cast<s32>(slot - emitters_.begin()) + 1;
}

void Effects::set_emitter_pos(s32 handle, const Vec3i& pos) {
    if (Emitter* found = emitter(handle)) found->pos = pos;
}

void Effects::set_emitter_frames_left(s32 handle, s32 frames) {
    if (Emitter* found = emitter(handle)) found->frames_left = to_short(frames);
}

void Effects::set_emitter_color(s32 handle, s32 r, s32 g, s32 b) {
    Emitter* found = emitter(handle);
    if (found == nullptr) return;
    const EmitterDef& def = *emitter_def(found->type);
    for (int i = 0; i < found->particle_count; ++i) {
        set_color(world_.random(), found->particles[static_cast<std::size_t>(i)], def, r, g, b);
    }
}

void Effects::set_emitter_view_distance(s32 handle, s32 distance) {
    if (Emitter* found = emitter(handle)) found->view_distance = to_short(distance);
}

void Effects::clear_emitters() { emitters_ = {}; }

// [80084794]
void Effects::update_emitters() {
    for (Emitter& emitter : emitters_) {
        if (emitter.used != 0) update_emitter(emitter);
    }
}

void Effects::update_emitter(Emitter& emitter) {
    const EmitterDef& def = *emitter_def(emitter.type);
    Random& random = world_.random();
    // [80083890] The original waits here until the texture has come from the disc; the port has it at once.
    if ((emitter.flags & kEmitterWaitsForTexture) != 0) {
        if ((without_textures_ >> (&emitter - emitters_.data()) & 1) != 0) {
            if (emitter.age++ >= kTextureWait) emitter = {};
            return;
        }
        for (int i = 0; i < emitter.particle_count; ++i) {
            Particle& particle = emitter.particles[static_cast<std::size_t>(i)];
            particle.column = static_cast<u8>(def.texture_columns >= 2 ? random.next() % def.texture_columns : 0);
            particle.row = static_cast<u8>(def.texture_rows >= 2 ? random.next() % def.texture_rows : 0);
        }
        emitter.age = 0;
        emitter.flags = static_cast<u16>(emitter.flags & ~kEmitterWaitsForTexture);
    }
    emitter.flags = static_cast<u16>(emitter.flags ^ kEmitterOddFrame);
    ++emitter.age;
    --emitter.frames_left;

    const Sight sight = sight_of(emitter.pos, emitter.view_distance);
    const bool made_under_water = (emitter.flags & kEmitterMadeUnderWater) != 0;
    if (emitter.frames_left == -1 || made_under_water != sight.under_water ||
        ((def.flags & kEmitterUnderWaterOnly) != 0 && !sight.under_water) ||
        ((def.flags & kEmitterAboveWaterOnly) != 0 && sight.under_water) || !sight.near || sight.depth == 0) {
        emitter = {};
        return;
    }

    const s32 scale = 0x3C000 / sight.depth;
    if ((emitter.flags & kEmitterSizeNotFixed) != 0 && sight.depth > 400) {
        emitter.flags = static_cast<u16>(emitter.flags & ~kEmitterSizeNotFixed);
        for (int i = 0; i < emitter.particle_count; ++i) {
            Particle& particle = emitter.particles[static_cast<std::size_t>(i)];
            particle.width = to_short(((scale * particle.width) >> 12) + 2);
            particle.height = to_short(((scale * particle.height) >> 12) + 2);
        }
    }

    // In the water everything that is no bubble glows, fades and slows down.
    const bool dim = sight.under_water && (def.flags & kEmitterUnderWaterOnly) == 0;
    const bool slow = dim && (world_.game().frame & 3) == 0;
    const bool in_range = sight.depth >= kNearest && sight.depth <= kFarthest;
    emitter.shown = in_range ? 1 : 0;
    emitter.shown_additive = dim ? 1 : 0;
    for (int i = 0; i < emitter.particle_count; ++i) {
        Particle& particle = emitter.particles[static_cast<std::size_t>(i)];
        particle.shown = 0;
        if (particle.start_delay != 0) {
            --particle.start_delay;
            continue;
        }
        if (in_range) show_particle(particle, def, dim);
        if (particle.next_respawn != 0 && emitter.age >= particle.next_respawn) {
            particle.next_respawn = to_short(emitter.age + particle.respawn_period);
            start_moving(random, particle, def);
            if ((def.flags & kEmitterFades) != 0) {
                set_color(random, particle, def, def.red, def.green, def.blue);
            }
            ++particle.lives;
        } else {
            move_particle(particle, def, sight.under_water, slow);
        }
    }
}

void Effects::show_particle(Particle& particle, const EmitterDef& def, bool dim) {
    if ((def.flags & kEmitterFades) != 0 || dim) {
        particle.red = faded(particle.red, def.fade_step);
        particle.green = faded(particle.green, def.fade_step);
        particle.blue = faded(particle.blue, def.fade_step);
    }
    if ((def.flags & kEmitterSpins) != 0) particle.angle = to_short(particle.angle + particle.angle_step);
    particle.shown = 1;
    particle.shown_life = particle.lives;
    particle.shown_color = {static_cast<u8>(particle.red), static_cast<u8>(particle.green),
                            static_cast<u8>(particle.blue)};
    particle.shown_x = particle.offset_x;
    particle.shown_y = particle.offset_y;
    particle.shown_angle = particle.angle;
}

void Effects::move_particle(Particle& particle, const EmitterDef& def, bool under_water, bool slow) {
    if (std::abs(s32{particle.vel_y}) < def.max_vel_y && (!under_water || (def.flags & kEmitterUnderWaterOnly) != 0)) {
        particle.vel_y = to_short(particle.vel_y + def.gravity);
    }
    if (slow) {
        particle.vel_y = to_short(particle.vel_y >> 1);
        particle.vel_x = to_short(particle.vel_x >> 1);
    }
    particle.offset_y = to_short(particle.offset_y + particle.vel_y);
    if ((def.flags & kEmitterWanders) != 0) {
        const s32 chance = world_.random().next();
        if ((chance & 1) == 0) {
            particle.offset_x = to_short(particle.offset_x + ((chance & 2) != 0 ? -particle.vel_x : particle.vel_x));
        }
    } else {
        particle.offset_x = to_short(particle.offset_x + particle.vel_x);
    }
    if (particle.vel_x != 0 && def.drag != 0) {
        if (std::abs(s32{particle.vel_x}) < def.drag) {
            particle.vel_x = 0;
        } else {
            particle.vel_x = to_short(particle.vel_x + (def.drag < particle.vel_x ? -def.drag : def.drag));
        }
    }
}

}  // namespace blasto
