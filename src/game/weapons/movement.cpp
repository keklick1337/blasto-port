#include "game/weapons/movement.h"

#include "engine/log/sh_log.h"
#include "game/actors/actors.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/math/fixed.h"
#include "game/script/script_commands.h"
#include "game/script/script_system.h"

#include <cstdlib>

namespace blasto {
namespace {

bool is_long(const Vec3i& v) {
    const auto outside = [](s32 value) { return static_cast<u32>(value) + 0x8000 > 0x10000; };
    return outside(v.x) || outside(v.y) || outside(v.z);
}

}  // namespace

s32 move_to(Actor& actor, const Vec3i& target, s32 speed) {
    const Vec3i way{wrap_sub(target.x, actor.pos.x), wrap_sub(target.y, actor.pos.y), wrap_sub(target.z, actor.pos.z)};
    const Vec3i unit = is_long(way) ? vector_normal({way.x >> 12, way.y >> 12, way.z >> 12}) : vector_normal(way);
    actor.vel = {fixed_mul(unit.x, speed), fixed_mul(unit.y, speed), fixed_mul(unit.z, speed)};
    const s32 x = std::abs(actor.vel.x), y = std::abs(actor.vel.y), z = std::abs(actor.vel.z);
    // Counted along the longest axis.
    s32 distance = 0;
    s32 step = 0;
    if (x >= y && x >= z) {
        distance = way.x, step = actor.vel.x;
    } else if (y >= x && y >= z) {
        distance = way.y, step = actor.vel.y;
    } else {
        distance = way.z, step = actor.vel.z;
    }
    const s32 frames = step != 0 ? std::abs(distance / step) : 0;
    if (frames == 0) {
        actor.vel = {};
        actor.pos = target;
    }
    return frames;
}

s32 move_to_mark(World& world, Actor& actor, s32 mark, s32 speed) {
    actor.vel = {};
    const fmt::LevelObject* object = blasto::actors(world).data(actor).object;
    const LevelData* level = levels(world).data(actor.level);
    if (object == nullptr || level == nullptr) return 0;
    if (mark < 0 || mark >= object->mark_count) {
        SH_LOG_WARN(GAME, "%s: there is no mark %d", object->name.c_str(), mark);
        return 0;
    }
    const auto index = static_cast<std::size_t>(object->first_mark + mark);
    return index < level->marks.size() ? move_to(actor, level->marks[index], speed) : 0;
}

void apply_floor_force(World& world, Actor& actor) {
    actor.clip_at_height = 0;
    if ((actor.contact_flags & 0x400) == 0) return;
    CollisionSystem& contacts = collision(world);
    const TriangleRef floor = contacts.contact_triangle(actor, CollisionSystem::Contact::Ground);
    if (!floor || (floor.triangle->flags & 0x200) == 0) return;
    const int slot = world.player_slot_of(actor.self);
    const s32 level_id = shared_level_id(contacts.motion(slot >= 0 ? slot : 0).level_id);
    const auto shared = [&](Name8 name) -> const SharedValue* {
        for (const SharedValue& value : world.scripts().shared_values()) {
            if (value.name == name && value.number == floor.triangle->id && value.level_id == level_id) return &value;
        }
        return nullptr;
    };
    const SharedValue* x = shared("CONDIRX");
    const SharedValue* y = shared("CONDIRY");
    const SharedValue* z = shared("CONDIRZ");
    if (x == nullptr || y == nullptr || z == nullptr) return;
    constexpr s32 kWaterStream = 0xB;
    if (floor.triangle->surface() == kWaterStream) {
        if ((world.game().frame & 3) == 0) {
            world.scripts().start(actor.self, "splosh", "OBJ", {x->value / 128, y->value / 128, z->value / 128});
        }
        actor.vel.x += x->value / 192;
        actor.vel.y += y->value / 192;
        actor.vel.z += z->value / 192;
    } else {
        actor.vel.x += x->value >> 6;
        actor.vel.y += y->value >> 6;
        actor.vel.z += z->value >> 6;
    }
}

}  // namespace blasto
