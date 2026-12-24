#include "game/debug/debug_tools.h"

#include "game/actors/actors.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/math/fixed.h"
#include "game/player/player_controller.h"
#include "game/script/script_system.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/weapons.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

namespace blasto::debug {
namespace {

namespace parameter = fmt::placement_parameter;

constexpr std::size_t kLevelFlagParameter = 20, kRemovedFlagParameter = 21;
constexpr s32 kEventLetGo = 30;   // "deflected": it lets go, shrinks and is gone
constexpr s32 kGalleryLevel = 3;  // BABES: no game in it

Actor* body_of(World& world, int slot) { return world.actor(world.player(slot).actor); }

template <class F>
void each_actor(const World& world, F&& f) {
    for (const Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) f(*a);
}

// What it is; nothing for the parts of a level.
std::optional<ThingKind> kind_of(std::string_view model, std::string_view script) {
    if (model.empty() || model[0] < 'A' || model[0] > 'Z' || model.starts_with("TRIG")) return std::nullopt;
    if (script.empty() || script == "DONTADD" || script == "dontadd") return std::nullopt;
    if (model.starts_with("BABE")) return ThingKind::Babe;
    if (model.starts_with("PU") || model.starts_with("SAVEPNT") || model.starts_with("OXYGEN") || model == "KFC" ||
        model == "BABCHKN")
        return ThingKind::Pickup;
    if (model.starts_with("MINE") || script.starts_with("FLTMINE")) return ThingKind::Trap;
    return ThingKind::Enemy;
}

// Those with a file of their own: the others are made of polygons of one level.
std::set<std::string> models_with_files(const World& world) {
    std::set<std::string> names;
    if (!world.data().list) return names;
    for (const std::string& file : world.data().list("convert/models"))
        if (const auto dot = file.find('.'); dot != std::string::npos)
            names.insert(std::string(model_key(file.substr(0, dot)).view()));
    return names;
}

const LevelInstance* played_level(const World& world) {
    const LevelInstance* first = world.level(world.first_level());
    for (const LevelInstance* level = first; level != nullptr; level = world.level(level->next))
        if (level->level_id == world.game().level_id) return level;
    return first;
}

s64 squared(const Vec3i& a, const Vec3i& b) {
    const s64 x = static_cast<s64>(a.x) - b.x, y = static_cast<s64>(a.y) - b.y, z = static_cast<s64>(a.z) - b.z;
    return x * x + y * y + z * z;
}

s64 squared_to_player(const World& world, int slot, const Actor& actor) {
    const Actor* body = world.actor(world.player(slot).actor);
    return body != nullptr ? squared(body->pos, actor.pos) : 0;
}

// The script whose code runs, which may be another one than the one that was started (a sibling at("control")), and the
// part of it. As ScriptSystem::push_code() finds them.
const ScriptEntry* code_of(const ScriptLibrary& library, const ScriptInstance& running, std::string& part) {
    s32 item = running.module, pc = running.pc;
    if (item == 0) return nullptr;
    if (pc >= kCommonCode) {
        item = library.item(item).common;
        pc -= kCommonCode;
    }
    const int number = item != 0 ? library.item(item).entry_at(pc) : -1;
    if (number < 0) return nullptr;
    const ScriptEntry& entry = library.item(item).entries[static_cast<std::size_t>(number)];
    const int function = entry.function_at(entry.hand_written ? pc - entry.start : pc);
    for (const auto& [name, address] : entry.parts)
        if (function != 0 && function != entry.function && entry.function_at(address) == function) part = name;
    return &entry;
}

void add_scripts(const World& world, ScriptSystem& system, s32 number, int depth, std::vector<RunningScript>& list) {
    constexpr std::size_t kMost = 200;
    for (const ScriptInstance* s = system.scripts().find(number); s != nullptr && list.size() < kMost;
         s = system.scripts().find(s->next_sibling)) {
        RunningScript shown;
        if (const ScriptEntry* entry = code_of(system.library(), *s, shown.part)) {
            shown.script = entry->name.str();
            shown.file = entry->file;
        }
        shown.name = s->name.empty() ? shown.script : s->name.str();
        shown.address = s->pc;
        shown.wait_frames = (s->flags & kScriptWaiting) != 0 ? s->wait_frames : 0;
        shown.paused = s->pause_count != 0;
        shown.depth = depth;
        list.push_back(std::move(shown));
        add_scripts(world, system, s->first_child, depth + 1, list);
    }
}

// In any item, loaded or not: some placements name a script that is not on the disc.
bool script_exists(const ScriptLibrary& library, Name8 name) {
    for (s32 i = 1; i <= library.item_count(); ++i)
        for (const ScriptEntry& entry : library.item(i).entries)
            if (entry.name == name && entry.kind == Name8("OBJ")) return true;
    return false;
}

// The pools hand out their records only to those who may change them; nobody does here.
ScriptSystem& readable_scripts(const World& world) { return const_cast<World&>(world).scripts(); }

}  // namespace

// ---- Things ---------------------------------------------------------------------------------------------------------

std::vector<Thing> known_things(World& world) {
    const std::set<std::string> models = models_with_files(world);
    const s32 here = world.game().level_id;
    std::map<std::tuple<ThingKind, std::string, std::string>, Thing> found;
    for (const open::LevelEntry& level : world.level_table().levels()) {
        const auto file = levels(world).files().placement(level.number);
        if (file == nullptr) continue;
        for (const fmt::Placement& placement : file->placements) {
            const auto kind = kind_of(placement.object, placement.script);
            if (!kind || !models.contains(std::string(model_key(placement.object).view()))) continue;
            if (!script_exists(world.scripts().library(), Name8(placement.script))) continue;
            const auto [it, fresh] = found.try_emplace({*kind, placement.object, placement.script});
            Thing& thing = it->second;
            if (!fresh && (level.number != here || thing.level_id == here)) continue;
            thing = {.model = Name8(placement.object),
                     .script = Name8(placement.script),
                     .kind = *kind,
                     .level_id = level.number,
                     .parameters = placement.parameters};
        }
    }
    std::vector<Thing> things;
    for (auto& [key, thing] : found) things.push_back(thing);
    return things;
}

Actor* make_thing(World& world, int slot, const Thing& thing, s32 distance) {
    Actor* body = body_of(world, slot);
    ActorSystem& system = actors(world);
    if (body == nullptr || system.find_model(thing.model.view()) == nullptr) return nullptr;
    const s32 yaw = world.player(slot).camera_rot.y;
    constexpr s32 kFromWall = 300, kDown = 6000, kAboveFloor = 300;
    Vec3i way{rsin(yaw) * distance / 4096, 0, rsin(yaw + 1024) * distance / 4096};
    if (collision(world).sight(body->pos, way, body)) {
        const s32 free = static_cast<s32>(std::hypot(static_cast<double>(way.x), static_cast<double>(way.z)));
        const s32 length = std::max(free - kFromWall, 0);
        way = {rsin(yaw) * length / 4096, 0, rsin(yaw + 1024) * length / 4096};
    }
    Vec3i pos{body->pos.x + way.x, body->pos.y, body->pos.z + way.z};
    Vec3i down{0, kDown, 0};
    if (collision(world).sight(pos, down, body))
        pos.y += down.y;
    else
        pos.y += body->bottom_offset;
    pos.y -= kAboveFloor;

    ScriptSystem& scripts = world.scripts();
    scripts.mutable_library().provide_script(thing.script, "OBJ");
    // Its script starts another one that only the script of its own level loads.
    if (thing.script == Name8("ARABKFC")) scripts.mutable_library().provide_script("KFCMAIN", "OBJ");
    Actor& actor = system.create(thing.model.view());
    const LevelInstance* level = played_level(world);
    actor.level = world.player(slot).level ? world.player(slot).level : level != nullptr ? level->self : EntityRef{};
    actor.pos = actor.prev_pos = actor.home_pos = pos;
    actor.rot.y = static_cast<s16>(yaw & 0xFFF);
    actor.update_kind = static_cast<s32>(ActorUpdate::Generic);
    actor.water_y = 0xFFFFFF;
    // As LevelSystem::spawn() does; what names places and flags of a level means nothing in another one.
    const auto& p = thing.parameters;
    const bool at_home = level != nullptr && thing.level_id == level->level_id;
    actor.param_a = p[4];
    actor.param_b = p[5];
    actor.param_c = p[6];
    for (std::size_t i = 0; at_home && i < 8; ++i) {
        actor.waypoint_ids[i] = static_cast<u8>(p[7 + i / 4] >> (i % 4 * 8));
        actor.waypoint_actions[i] = static_cast<u8>(p[9 + i / 4] >> (i % 4 * 8));
    }
    actor.extra_param = static_cast<s16>(p[12]);
    actor.script_int_a = p[16];
    actor.script_int_b = p[17];
    actor.script_int_c = p[18];
    actor.script_int_d = p[19];
    actor.player_distance_squared = player_distance_squared(world, actor);
    ScriptInstance* running = scripts.scripts().find(scripts.start(actor.self, thing.script, "OBJ"));
    if (running == nullptr) {
        world.remove_actor(actor);
        return nullptr;
    }
    if (const Model* model = world.model(actor.model)) running->name = model->name;
    return &actor;
}

// ---- Actors ---------------------------------------------------------------------------------------------------------

bool is_enemy(const Actor& actor) {
    return (actor.collision_kind & (weapons::kKindEnemy | weapons::kKindTarget)) != 0 && actor.health > 0 &&
           actor.being_removed == 0 && !actor.parent;
}

std::string_view model_name(const World& world, const Actor& actor) {
    const Model* model = world.model(actor.model);
    return model != nullptr ? model->name.view() : std::string_view{};
}

s32 distance(const World& world, int slot, const Actor& actor) {
    return static_cast<s32>(std::sqrt(static_cast<double>(squared_to_player(world, slot, actor))));
}

std::vector<EntityRef> actors_by_distance(const World& world, int slot) {
    std::vector<std::pair<s64, EntityRef>> found;
    each_actor(world, [&](const Actor& a) {
        const bool apart = !a.parent && a.being_removed == 0 && a.model;
        const bool player = std::ranges::any_of(
            world.players(), [&](const PlayerState& p) { return a.self == p.actor || a.self == p.camera; });
        if (apart && !player) found.emplace_back(squared_to_player(world, slot, a), a.self);
    });
    std::ranges::stable_sort(found, {}, &std::pair<s64, EntityRef>::first);
    std::vector<EntityRef> list;
    for (const auto& [squared, actor] : found) list.push_back(actor);
    return list;
}

std::vector<EntityRef> enemies_near(const World& world, int slot, s32 radius) {
    std::vector<EntityRef> list;
    each_actor(world, [&](const Actor& a) {
        const s64 most = static_cast<s64>(radius) * radius;
        if (is_enemy(a) && (radius == 0 || squared_to_player(world, slot, a) <= most)) list.push_back(a.self);
    });
    return list;
}

void kill(World& world, int slot, Actor& actor) {
    if (actor.health <= 0 || actor.being_removed != 0) return;
    damage_actor(world, actor, world.player(slot).actor, actor.health);
}

void remove(World& world, Actor& actor) {
    if (actor.being_removed != 0) return;
    for (PlayerState& player : world.players()) {
        Actor* body = world.actor(player.actor);
        if (player.connected == 0 || body == nullptr || body->mount != actor.self) continue;
        body->mount = {};
        player.movement_mode = static_cast<s32>(MovementMode::Ground);
    }
    levels(world).remove_with_respawn(actor, -1);
}

// ---- The player -----------------------------------------------------------------------------------------------------

void refill(World& world, int slot) {
    constexpr s16 kFullAir = 2000;
    PlayerState& player = world.player(slot);
    // With it on, he would only be promised the health.
    const s16 shield = std::exchange(player.invulnerable, s16{0});
    world.system<Weapons>().refill(slot);
    player.air = kFullAir;
    player.invulnerable = shield;
}

void place_player(World& world, int slot, const Vec3i& pos) {
    Actor* body = body_of(world, slot);
    if (body == nullptr) return;
    body->pos = body->prev_pos = pos;
    body->vel = {};
    body->local_vel = {};
    body->forward_speed = 0;
    world.system<PlayerSystem>().body(slot).fall_start_y = pos.y;
    world.player(slot).no_fall_damage = 1;
    reset_camera_offsets(world, slot);
}

void to_checkpoint(World& world, int slot) {
    if (body_of(world, slot) == nullptr) return;
    place_player(world, slot, world.game().start_pos);
    const auto& links = collision(world).links(slot);
    *links.wanted_yaw = *links.view_yaw = world.game().start_yaws[0];
}

bool has_jetpack(const World& world, int slot) {
    const Actor* body = world.actor(world.player(slot).actor);
    return body != nullptr && world.actor(body->jetpack) != nullptr;
}

void give_jetpack(World& world, int slot) {
    if (body_of(world, slot) != nullptr) world.scripts().start_for(slot, world.player(slot).actor, "jetpac", "OBJ");
}

void take_jetpack(World& world, int slot) {
    if (has_jetpack(world, slot)) world.scripts().raise_event(body_of(world, slot)->jetpack, kEventLetGo);
}

void drop_weapon(World& world, int slot) {
    if (body_of(world, slot) != nullptr) world.system<Weapons>().remove_special_weapon(slot, 0);
}

// ---- Levels ---------------------------------------------------------------------------------------------------------

std::vector<LevelStart> playable_levels(World& world) {
    std::vector<LevelStart> list;
    for (const open::LevelEntry& level : world.level_table().levels()) {
        const auto file = level.number != kGalleryLevel ? levels(world).files().placement(level.number) : nullptr;
        if (file == nullptr) continue;
        LevelStart& entry = list.emplace_back(LevelStart{.level_id = level.number, .name = level.name});
        for (std::size_t i = 1; i < file->starts.size() && file->starts[i] != fmt::StartPoint{}; ++i) ++entry.starts;
    }
    return list;
}

std::vector<LevelFlag> level_flags(const World& world) {
    const LevelInstance* level = played_level(world);
    const LevelData* data = level != nullptr ? world.system<LevelSystem>().data(level->self) : nullptr;
    if (data == nullptr) return {};
    std::map<s32, std::vector<std::string>> found;
    if (data->file != nullptr) {
        for (const fmt::Placement& placement : data->file->placements) {
            for (const std::size_t which : {parameter::kVisibilityGroup, kLevelFlagParameter, kRemovedFlagParameter}) {
                const s32 number = placement.parameters[which];
                if (number <= 0 || number >= static_cast<s32>(std::size(level->flags))) continue;
                auto& names = found[number];
                if (std::ranges::find(names, placement.object) == names.end()) names.push_back(placement.object);
            }
        }
    }
    for (s32 n = 0; n < static_cast<s32>(std::size(level->flags)); ++n)
        if (level->flags[n] != 0) (void)found[n];
    std::vector<LevelFlag> list;
    for (const auto& [number, names] : found) {
        LevelFlag& flag = list.emplace_back(LevelFlag{.number = number, .things = {}});
        for (const std::string& name : names) flag.things += (flag.things.empty() ? "" : ", ") + name;
    }
    return list;
}

bool flag_is_set(const World& world, s32 number) {
    const LevelInstance* level = played_level(world);
    return level != nullptr && number >= 0 && number < static_cast<s32>(std::size(level->flags)) &&
           level->flags[number] != 0;
}

void set_flag(World& world, s32 number, bool on) {
    const LevelInstance* level = played_level(world);
    if (level == nullptr || number < 0 || number >= static_cast<s32>(std::size(level->flags))) return;
    world.level(level->self)->flags[number] = on ? 1 : 0;
}

// ---- Scripts --------------------------------------------------------------------------------------------------------

std::vector<RunningScript> scripts_of(const World& world, EntityRef owner) {
    std::vector<RunningScript> list;
    if (const auto lists = const_cast<World&>(world).script_lists(owner))
        add_scripts(world, readable_scripts(world), lists->first_script, 0, list);
    return list;
}

s32 running_scripts(const World& world) { return static_cast<s32>(readable_scripts(world).scripts().count()); }

}  // namespace blasto::debug
