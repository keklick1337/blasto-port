#include "session/smoother.h"

#include <algorithm>
#include <cstdlib>

namespace blasto::session {
namespace {

constexpr s32 kJump = 2500;  // further than this it was a teleport: no sliding through the level

template <class F>
void each_root(const World& world, F&& f) {
    for (const Actor* actor = world.actor(world.game().all_actors); actor != nullptr;
         actor = world.actor(actor->next_actor))
        if (!actor->parent) f(*actor);
}

s32 longest(const Vec3i& v) { return std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)}); }

}  // namespace

void Smoother::shown(const World& world) {
    shown_.clear();
    each_root(world, [&](const Actor& actor) { shown_.emplace(actor.self.id, actor.pos); });
}

void Smoother::corrected(const World& world) {
    each_root(world, [&](const Actor& actor) {
        const auto before = shown_.find(actor.self.id);
        if (before == shown_.end()) return;
        const Vec3i old = offset(actor.self);
        const Vec3i now{before->second.x + old.x - actor.pos.x, before->second.y + old.y - actor.pos.y,
                        before->second.z + old.z - actor.pos.z};
        if (longest(now) == 0 || longest(now) > kJump) {
            offsets_.erase(actor.self.id);
        } else {
            offsets_[actor.self.id] = now;
        }
    });
}

void Smoother::fade() {
    for (auto& [id, offset] : offsets_) offset = {offset.x * 3 / 4, offset.y * 3 / 4, offset.z * 3 / 4};
    std::erase_if(offsets_,
                  [&](const auto& entry) { return entry.second == Vec3i{} || !shown_.contains(entry.first); });
}

Vec3i Smoother::offset(EntityRef actor) const {
    const auto found = offsets_.find(actor.id);
    return found == offsets_.end() ? Vec3i{} : found->second;
}

}  // namespace blasto::session
