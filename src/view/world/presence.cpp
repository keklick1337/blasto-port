#include "view/world/presence.h"

#include "game/level/level_system.h"
#include "game/math/fixed.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>

namespace blasto::view {

namespace {

constexpr float kNear = 3000.f;       // nothing nearer is softened
constexpr float kRim = 1500.f;        // what comes that much further in than its range came for another reason
constexpr float kFree = 6900.f;       // where actors without a place in the level are taken away
constexpr float kRimOfFade = 7000.f;  // from here on a stand-in may be fading with its level, which an actor never does
constexpr float kSlack = 500.f;       // what is gone that much nearer than the end of its range was not too far away
constexpr int kGrowing = 12;          // ticks: "zoomup" of the scripts takes 8
constexpr int kLatest = 45;           // ticks until an object in range must have become an actor

// The scripts whose objects wait where the level file has them until somebody touches, shoots or steps on them. The
// others move, turn or hide from the first tick on: a stand-in would jump.
constexpr std::array<std::string_view, 21> kWaiting = {"",        "DROPBLK", "JMPLAT",  "SNKLOG",  "SWDOR",   "SCRTDOR",
                                                       "SWROTY",  "SPINROK", "PSHCRAT", "BOXNULL", "SWGPLAT", "CRYOPOD",
                                                       "FINDOOR", "GOPLAT",  "PSPLATT", "EDOORSW", "EDOOR",   "SHDOOR",
                                                       "BABEDOR", "ARABDOR", "BIGROCK"};

float way_between(const Vec3i& a, const Vec3i& b) {
    const auto way = [](s32 x, s32 y) { return static_cast<float>(x) - static_cast<float>(y); };
    return std::sqrt(way(a.x, b.x) * way(a.x, b.x) + way(a.y, b.y) * way(a.y, b.y) + way(a.z, b.z) * way(a.z, b.z));
}
Vec3i place_of(const Transform& t) {
    return {static_cast<s32>(t.translation[0]), static_cast<s32>(t.translation[1]), static_cast<s32>(t.translation[2])};
}

// Where the placement comes to life.  // [80054390, 80055698]
float reach(const PlacementState& p) {
    return static_cast<float>(p.activation_distance) - (p.is_level_object != 0 ? 400.f : 1000.f);
}
bool may_come(const World& world, const LevelInstance& level, const PlacementState& p) {
    const std::string_view name = p.model.view();
    if (name.empty() || name[0] < 'A' || name[0] > 'Z' || p.respawn_time > world.game().game_time) return false;
    const s32 group = p.parameters[fmt::placement_parameter::kVisibilityGroup];
    return group == 0 || level.flags[group & 0x1FF] != 0;
}
const PlacementState* placement_of(const World& world, EntityRef level, s32 index) {
    const LevelData* data = world.system<LevelSystem>().data(level);
    if (data == nullptr || index < 0 || index >= static_cast<s32>(data->placements.size())) return nullptr;
    return &data->placements[static_cast<std::size_t>(index)];
}

Transform turn_of(const Actor& actor) {
    Transform out;
    const Matrix turn = actor.rotation_order_xyz != 0 ? rot_matrix(actor.rot) : rot_matrix_yxz(actor.rot);
    for (std::size_t r = 0; r < 3; ++r)
        for (std::size_t c = 0; c < 3; ++c) out.rotation[r][c] = static_cast<float>(turn.m[r][c]) / 4096.f;
    out.translation = {static_cast<float>(actor.pos.x), static_cast<float>(actor.pos.y),
                       static_cast<float>(actor.pos.z)};
    return out;
}

bool alike(const Transform& a, const Transform& b) {
    for (std::size_t r = 0; r < 3; ++r) {
        if (std::abs(a.translation[r] - b.translation[r]) > 40.f) return false;
        for (std::size_t c = 0; c < 3; ++c) {
            // Of a growing one only the directions tell.
            const auto length = [c](const Transform& t) {
                return std::max(std::hypot(t.rotation[0][c], t.rotation[1][c], t.rotation[2][c]), 0.001f);
            };
            if (std::abs(a.rotation[r][c] / length(a) - b.rotation[r][c] / length(b)) > 0.1f) return false;
        }
    }
    return true;
}

}  // namespace

void Presence::reset() { *this = {}; }

Share Presence::of(EntityRef actor) const {
    auto it = known_.find(actor.id);
    for (int depth = 0; it != known_.end() && it->second.root && depth < 8; ++depth) {
        const auto root = known_.find(it->second.root.id);
        if (root == known_.end()) break;
        it = root;
    }
    return it == known_.end() ? Share{} : it->second.share;
}

std::optional<Transform> Presence::full_size(EntityRef actor) const {
    const auto it = known_.find(actor.id);
    if (it == known_.end() || !it->second.placed_object || it->second.age >= kGrowing) return std::nullopt;
    return it->second.turn;
}

const Presence::Extra* Presence::leaving(EntityRef actor) const {
    const auto it = std::ranges::find(leaving_, actor, [](const Extra& e) { return e.body.actor; });
    return it == leaving_.end() ? nullptr : &*it;
}

float Presence::distance(const Vec3i& at) const { return std::min(way_between(at, player_), way_between(at, camera_)); }

void Presence::tick(const World& world, int slot, const ActorDrawList& bodies, std::span<const DrawnActor> last,
                    bool sudden) {
    const Actor* body = world.actor(world.player(slot).actor);
    if (body == nullptr) return reset();
    const Actor* camera = world.actor(world.player(slot).camera);
    player_ = body->pos;
    camera_ = camera != nullptr ? camera->pos : body->pos;
    if (sudden) leaving_.clear();
    look_at_actors(world, bodies, sudden);
    keep_the_leaving(world, last, sudden);
    look_at_places(world, bodies, sudden);
}

void Presence::look_at_actors(const World& world, const ActorDrawList& bodies, bool sudden) {
    known_before_ = std::move(known_);
    known_.clear();
    for (const Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
        if (a->being_removed != 0) continue;
        const auto old = known_before_.find(a->self.id);
        const bool fresh = old == known_before_.end();
        Known& k = known_[a->self.id];
        // What another one holds may be listed before it.
        const EntityRef root = k.root;
        if (!fresh) k = old->second;
        k.root = a->parent ? a->parent : root;
        for (const EntityRef held : {a->gun, a->jetpack}) {
            const Actor* other = world.actor(held);
            if (other != nullptr && other != a && other->being_removed == 0) known_[held.id].root = a->self;
        }
        k.share.before = k.share.now;
        const PlacementState* placement = a->placement > 0 ? placement_of(world, a->level, a->placement - 1) : nullptr;
        k.returns = placement != nullptr ? placement->respawn_time <= world.game().game_time : !k.root;
        const DrawnActor* body = bodies.find(a->self);
        if (fresh && placement != nullptr) {
            k.placement = {a->level.id, a->placement - 1};
            if (placement->is_level_object != 0) k.geometry = world.system<LevelSystem>().data(a->level)->geometry;
            k.waiting = !sudden;
        }
        if (k.waiting) {
            // In its first tick the original does not draw it yet, and its model may still be on the way. What stays
            // hidden is a script's affair.
            if (body == nullptr ? ++k.hidden < 3 : body->kind == DrawnActor::Kind::None) continue;
            k.waiting = false;
            k.coming = body != nullptr && placement != nullptr &&
                       distance(a->pos) >= std::max(kNear, reach(*placement) - kRim);
            k.placed_object = k.coming && placement->is_level_object != 0;
            if (k.coming) k.share = {0.f, 0.f};
        }
        ++k.age;
        if (k.coming) {
            k.share.now = next(k.share.now, true);
            if (sudden || (body == nullptr && k.age < 4)) k.share = {}, k.placed_object = false;
            k.coming = k.share.now < 1.f;
        }
        if (k.placed_object && k.age < kGrowing) k.turn = turn_of(*a);
    }
}

void Presence::keep_the_leaving(const World& world, std::span<const DrawnActor> last, bool sudden) {
    for (Extra& e : leaving_) e.share = {e.share.now, next(e.share.now, false)};
    std::erase_if(leaving_, [&](const Extra& e) { return e.share.before <= 0.f || known_.contains(e.body.actor.id); });
    if (sudden) return;
    for (const DrawnActor& body : last) {
        const auto old = known_before_.find(body.actor.id);
        if (old == known_before_.end() || known_.contains(body.actor.id)) continue;
        const Known* k = &old->second;
        for (int depth = 0; k->root && depth < 8; ++depth) {
            const auto root = known_before_.find(k->root.id);
            if (root == known_before_.end()) break;
            k = &root->second;
        }
        const bool placed = k->placement.first != 0;
        float least = kFree;
        bool stays = false;
        if (placed) {
            const PlacementState* p = placement_of(world, EntityRef{k->placement.first}, k->placement.second);
            if (p != nullptr && p->respawn_time > world.game().game_time) continue;  // killed
            least = p == nullptr ? kNear : std::max(static_cast<float>(p->activation_distance) - kSlack, kNear);
            stays = p != nullptr;
        }
        // Its own mesh has been freed.
        if (!k->returns || body.screen_space || body.kind == DrawnActor::Kind::Own) continue;
        if (distance(place_of(body.now)) < least) continue;
        Extra e{body, {k->share.now, next(k->share.now, false)}, k->geometry};
        e.body.before = body.now;
        e.body.anchor_before = body.anchor_now;
        e.body.bones_before = body.bones_now;
        e.body.silhouette = false;
        if (k == &old->second && stays && body.kind == DrawnActor::Kind::Rigid && body.level) {
            // It stays where it was left.
            StandIn& s = stand_ins_[k->placement];
            s.place = body.now;
            s.kind = StandIn::Place::Left;
            s.missed = 0;
            const bool seamless = distance(place_of(body.now)) < kRimOfFade;
            s.share = seamless ? Share{k->share.now, k->share.now} : Share{0.f, 0.f};
            if (seamless) continue;
        }
        leaving_.push_back(std::move(e));
    }
    // A stand-in for an object that was last hidden or was taken away near by would be wrong.
    for (const auto& [id, k] : known_before_) {
        if (known_.contains(id) || k.placement.first == 0) continue;
        const auto it = stand_ins_.find(k.placement);
        const bool left = it != stand_ins_.end() && it->second.kind == StandIn::Place::Left && it->second.missed == 0;
        if (!left) stand_ins_[k.placement].kind = StandIn::Place::Unknown;
    }
}

void Presence::look_at_places(const World& world, const ActorDrawList& bodies, bool sudden) {
    extras_ = leaving_;
    const LevelSystem& system = world.system<LevelSystem>();
    for (auto& [key, s] : stand_ins_) s.seen = false;
    for (const LevelInstance* level = world.level(world.first_level()); level != nullptr;
         level = world.level(level->next)) {
        const LevelData* data = system.data(level->self);
        if (data == nullptr || !data->geometry || level->state != static_cast<s32>(LevelLoadState::Active) ||
            level->visible == 0)
            continue;
        for (std::size_t i = 0; i < data->placements.size(); ++i) {
            const PlacementState& p = data->placements[i];
            if (p.is_level_object == 0) continue;
            const auto [it, fresh] = stand_ins_.try_emplace({level->self.id, static_cast<s32>(i)});
            StandIn& s = it->second;
            s.seen = true;
            if (!s.looked_up) {
                s.looked_up = true;
                s.geometry = data->geometry;
                for (const fmt::LevelObject& o : data->geometry->file.objects)
                    if (Name8(o.name) == p.model) s.object = &o;
                const std::string_view name = p.model.view(), script = p.script.view();
                if (s.kind == StandIn::Place::File) {
                    const Vec3i at = p.pos();
                    s.place = {{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},
                               {static_cast<float>(at.x), static_cast<float>(at.y), static_cast<float>(at.z)}};
                    if (std::ranges::find(kWaiting, script) == kWaiting.end() || name.starts_with("BOX") ||
                        name.starts_with("LSTEM") || name.starts_with("LAMP") || p.babe_number() != 0)
                        s.kind = StandIn::Place::Unknown;
                }
            }
            if (s.object == nullptr) continue;
            if (const Actor* actor = world.actor(p.actor); actor != nullptr && actor->being_removed == 0) {
                // It is there itself: what the stand-in was, the actor is from now on; elsewhere they change over.
                const auto known = known_.find(actor->self.id);
                constexpr int kSettling = 4;  // ticks in which its script may still put it elsewhere or hide it
                if (s.handed_over && known != known_.end() && known->second.age <= kSettling &&
                    (bodies.find(actor->self) == nullptr || !alike(turn_of(*actor), s.place))) {
                    s.share = {1.f, 1.f};
                    s.handed_over = false;
                    s.kind = StandIn::Place::Unknown;
                    known->second.share = {0.f, next(0.f, true)};
                    known->second.coming = true;
                }
                const bool waiting = known != known_.end() && known->second.waiting;
                if (known != known_.end() && known->second.age == 1 && s.share.now > 0.f && !sudden) {
                    const Transform now = turn_of(*actor);
                    if (bodies.find(actor->self) == nullptr) {
                        s.kind = StandIn::Place::Unknown;
                    } else if (alike(now, s.place) && distance(actor->pos) < kRimOfFade) {
                        known->second.placed_object = true;
                        known->second.turn = now;
                        known->second.share = {s.share.now, next(s.share.now, true)};
                        known->second.coming = known->second.share.now < 1.f;
                        s.share = {0.f, 0.f};
                        s.handed_over = true;
                    }
                }
                s.share = {s.share.now, waiting ? s.share.now : next(s.share.now, false)};
                s.missed = 0;
                if (sudden) s.share = {0.f, 0.f};
            } else {
                s.handed_over = false;
                const bool in_reach = way_between(p.pos(), player_) < reach(p) - 600.f;
                s.missed = in_reach ? s.missed + 1 : 0;
                const bool wanted = s.kind != StandIn::Place::Unknown && s.missed < (sudden ? 1 : kLatest) &&
                                    p.live_count == 0 && may_come(world, *level, p);
                s.share = {s.share.now, next(s.share.now, wanted)};
                if (sudden) s.share = wanted ? Share{} : Share{0.f, 0.f};
            }
            show(level->self.id, s);
        }
    }
    // They go with their level.
    for (auto& [key, s] : stand_ins_) {
        if (s.seen) continue;
        s.share = sudden ? Share{0.f, 0.f} : Share{s.share.now, next(s.share.now, false)};
        show(key.first, s);
    }
    std::erase_if(stand_ins_, [](const auto& entry) { return !entry.second.seen && entry.second.share.now <= 0.f; });
}

void Presence::show(s32 level, const StandIn& s) {
    if (s.object == nullptr || (s.share.before <= 0.f && s.share.now <= 0.f)) return;
    Extra e;
    e.body.kind = DrawnActor::Kind::Rigid;
    e.body.model = Name8(s.object->name);
    e.body.level = EntityRef{level};
    e.body.rigid = &s.object->model;
    e.body.before = e.body.now = s.place;
    e.share = s.share;
    e.geometry = s.geometry;
    e.stand_in = true;
    extras_.push_back(std::move(e));
}

}  // namespace blasto::view
