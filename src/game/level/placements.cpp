#include "game/actors/actors.h"
#include "game/level/level_system.h"
#include "game/math/fixed.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

// What stands in a level: from the entry of a file to the actor.
namespace blasto {
namespace {

namespace parameter = fmt::placement_parameter;

constexpr s32 kDefaultRange = 7000;
constexpr s32 kNearPlayer = 999999;  // squared: nothing appears closer
constexpr s32 kFirstFrames = 20;     // of a level: everything is tried at once

bool starts_with_letter(std::string_view name) { return !name.empty() && name[0] >= 'A' && name[0] <= 'Z'; }

bool is_babe(std::string_view model) { return model.starts_with("BABE") || model.starts_with("CAGE"); }

s32 squared(const Vec3i& v) { return wrap_add(wrap_add(wrap_mul(v.x, v.x), wrap_mul(v.y, v.y)), wrap_mul(v.z, v.z)); }

}  // namespace

s32 PlacementState::babe_number() const {
    if (!is_babe(model.view())) return 0;
    return parameters[model.view().starts_with("BABE") ? 6 : 0x10];
}

void PlacementState::sync(StateIo& io) {
    io.sync(model);
    io.sync(script);
    io.sync(kind);
    io.sync(removed);
    io.sync(is_level_object);
    io.sync(live_count);
    io.sync(activation_distance);
    io.sync(respawn_time);
    io.sync(actor);
    io.sync(parameters);
}

s32 LevelSystem::asset_kind(std::string_view name) {
    ModelFiles& models = actors(world_).files();
    const Name8 key = model_key(name);
    if (is_rigid_by_name(key.view())) return 1;
    if (models.skin(key) != nullptr) return 0;
    if (models.rigid(key) != nullptr) return 1;
    for (const LevelData& level : levels_) {
        for (const fmt::LevelObject& object : level.geometry->file.objects) {
            if (object.name == name && starts_with_letter(name)) return 1;
        }
    }
    return -1;
}

void LevelSystem::set_activation_distance(PlacementState& placement) {
    ActorSystem& system = actors(world_);
    const CharacterDef* character = system.character(system.find_character(placement.model.view()));
    s32 range = character != nullptr ? character->active_range : kDefaultRange;
    if (placement.parameters[parameter::kActivationRadius] != 0)
        range = placement.parameters[parameter::kActivationRadius];
    placement.activation_distance = static_cast<u16>(range);
}

void LevelSystem::add_placement(LevelInstance& level, LevelData& data, const fmt::Placement& source) {
    const std::string_view here = world_.level_table().name(level.level_id);
    if (here == "FORT7" && source.object.starts_with("BABE16")) return;
    if (!starts_with_letter(source.object) || asset_kind(source.object) < 0) return;
    if (here == "DESRTANT") {
        // Five things of the file that the game leaves out.
        constexpr std::array<Vec3i, 5> kLeftOut = {Vec3i{0xAE91, -0x288, 0x87B}, Vec3i{0x9C81, -0x2C2, 0x1E25},
                                                   Vec3i{0x9941, -0x24F, 0x1CA5}, Vec3i{0x8D5D, -0x2EB, 0x1683},
                                                   Vec3i{0x8BC2, -0x2EB, 0x1CE8}};
        if (std::find(kLeftOut.begin(), kLeftOut.end(), source.position()) != kLeftOut.end()) return;
    }
    PlacementState placement;
    placement.model = Name8(source.object);
    placement.script = Name8(source.script);
    for (std::size_t i = 0; i < placement.parameters.size(); ++i) placement.parameters[i] = source.parameters[i];
    placement.parameters[parameter::kX] -= level.offset.x;
    placement.parameters[parameter::kY] -= level.offset.y;
    placement.parameters[parameter::kZ] -= level.offset.z;
    set_activation_distance(placement);

    const std::string_view name = placement.model.view();
    if (is_babe(name)) {
        placement.kind = placement.babe_number() != 0 ? PlacementKind::Babe : PlacementKind::Other;
    } else if (name.starts_with("TRIG") || name == "KFC" || name.starts_with("OXYGEN") || name.starts_with("MINE") ||
               name.starts_with("SAVEPNT") || name == "BABCHKN" || placement.script.view().starts_with("FLTMINE")) {
        placement.kind = PlacementKind::Other;
    } else if (name.starts_with("PU")) {
        placement.kind = PlacementKind::Powerup;
    }
    data.placements.push_back(placement);
}

void LevelSystem::add_level_objects(LevelInstance& level, LevelData& data) {
    for (const fmt::LevelObject& object : data.geometry->file.objects) {
        if (!starts_with_letter(object.name)) continue;
        const auto found = std::find_if(data.placements.rbegin(), data.placements.rend(),
                                        [&](const PlacementState& p) { return p.model == Name8(object.name); });
        PlacementState& placement = found != data.placements.rend() ? *found : data.placements.emplace_back();
        placement.model = Name8(object.name);
        placement.script = Name8(object.script);
        placement.actor = {};
        placement.live_count = 0;
        placement.kind = placement.babe_number() != 0 ? PlacementKind::Babe : PlacementKind::Other;
        const s32 range = object.activation_distance > 20000 ? world_.game().draw_distance + 0x5520
                                                             : level.view_distance + 0x600 + object.activation_distance;
        const s32 given = placement.parameters[parameter::kActivationRadius];
        placement.activation_distance = static_cast<u16>(given != 0 ? given : range);
        placement.parameters[parameter::kX] = object.position.x - level.offset.x;
        placement.parameters[parameter::kY] = object.position.y - level.offset.y;
        placement.parameters[parameter::kZ] = object.position.z - level.offset.z;
        placement.parameters[parameter::kYaw] = 0;
        placement.is_level_object = 1;
        placement.respawn_time = 0;
    }
}

// Boxes that stand on a box wait until that one is there.
bool LevelSystem::box_below_is_missing(const LevelData& data, std::size_t index) const {
    const Vec3i pos = data.placements[index].pos();
    for (auto it = data.placements.rbegin(); it != data.placements.rend(); ++it) {
        if (it->is_level_object == 0 || !it->model.view().starts_with("BOX")) continue;
        const Vec3i other = it->pos();
        if (it->respawn_time != kNeverRespawns && std::abs(other.x - pos.x) < 0x32 &&
            std::abs(other.z - pos.z) < 0x32 && pos.y < other.y && other.y < pos.y + 2000) {
            return !it->actor;
        }
    }
    return false;
}

bool LevelSystem::wants_to_appear(const LevelInstance& level, const LevelData& data, std::size_t index) {
    const GameState& game = world_.game();
    const PlacementState& placement = data.placements[index];
    const std::string_view name = placement.model.view();
    if (!starts_with_letter(name) || placement.live_count != 0 || placement.respawn_time > game.game_time) return false;
    const s32 group = placement.parameters[parameter::kVisibilityGroup];
    if (group != 0 && level.flags[group & 0x1FF] == 0 && game.ignore_required_flags == 0) return false;

    const Vec3i pos = placement.pos();
    const bool rigid = placement.is_level_object != 0;
    bool wanted = false;
    for (const PlayerState& player : world_.players()) {
        const Actor* actor = world_.actor(player.actor);
        if (player.connected == 0 || actor == nullptr) continue;
        const Vec3i& at = actor->pos;
        const Vec3i way{std::abs(wrap_sub(pos.x, at.x)), std::abs(wrap_sub(pos.y, at.y)),
                        std::abs(wrap_sub(pos.z, at.z))};
        // Nothing appears in front of a player's eyes.
        if (game.spawn_all_test == 0 && squared({way.x, 0, way.z}) <= kNearPlayer && at.y - 2500 < pos.y &&
            pos.y + 500 < at.y) {
            return false;
        }
        const s32 range = placement.activation_distance;
        const s32 reach = range - (rigid ? 400 : 1000);
        if (range >= way.x && range >= way.y && range >= way.z && squared(way) < wrap_mul(reach, reach)) wanted = true;
    }
    if (!wanted) return false;

    const fmt::Level& file = data.geometry->file;
    const s32 x = (pos.x + level.offset.x - file.origin.x) / file.cell_width;
    const s32 z = (pos.z + level.offset.z - file.origin.z) / file.cell_depth;
    if (x < 0 || z < 0 || x > file.columns || z > file.rows) return false;
    const LoadedCell* cell = data.cell(x, z);
    if (!rigid && (cell == nullptr || !cell->solid) && !data.cell_is_empty(x, z)) return false;
    return !(rigid && name.starts_with("BOX") && box_below_is_missing(data, index));
}

void LevelSystem::stream_placements(LevelInstance& level, LevelData& data) {
    GameState& game = world_.game();
    const LevelInstance* first = world_.level(world_.first_level());
    if (level.self != first->self && level.self != first->next) return;
    if (level.state != static_cast<s32>(LevelLoadState::Active) || game.next_level != kNextLevelNone) return;
    const s32 age = game.frame - level.load_frame;
    if (age < 2) return;
    const s32 count = static_cast<s32>(data.placements.size());

    // Placements are looked through from the last to the first; the cursor is the number of the next one, 0 = a round
    // is over, and with it the count of the enemies that are left.
    if (level.stream_cursor == 0 && level.level_id < 25) {
        if (level.has_start != 0 && level.enemy_count > 0 && level.enemy_scan == 0) {
            world_.scripts().start(game.self, "newcont", "GLOBAL", {level.level_id});
            level.enemy_scan = -1;
        } else if (level.enemy_scan != -1) {
            level.enemy_scan = 0;
        }
    }
    s32 limit = count / 15 + 1;
    if (age < kFirstFrames) {
        limit = 2000;
        level.stream_cursor = count;
        level.enemy_scan = 0;
    }
    if (count == 0) return;
    if (level.stream_cursor == 0) level.stream_cursor = count;
    for (s32 n = 0; level.stream_cursor > 0 && n < limit; ++n) {
        const std::size_t index = static_cast<std::size_t>(--level.stream_cursor);
        const PlacementState& placement = data.placements[index];
        const std::string_view name = placement.model.view();
        if (level.enemy_scan >= 0 && placement.respawn_time != kNeverRespawns &&
            placement.kind == PlacementKind::Enemy) {
            ++level.enemy_scan;
        }
        if (name.starts_with("LSTEM") || name.starts_with("LAMP")) continue;
        if (wants_to_appear(level, data, index)) try_spawn(level, data, index);
    }
}

void LevelSystem::try_spawn(LevelInstance& level, LevelData& data, std::size_t index) {
    PlacementState& placement = data.placements[index];
    const std::string_view name = placement.model.view();
    const s32 kind = asset_kind(name);
    if (placement.actor || kind < 0) return;
    if (!model_is_ready(name)) {
        if (plan_) return;
        // An object of the level is in the level's file: it appears at once and does not look who is near. All others
        // appear when the stream comes past them again.
        const auto& objects = data.geometry->file.objects;
        const bool is_object = std::any_of(objects.begin(), objects.end(),
                                           [&](const fmt::LevelObject& object) { return object.name == name; });
        if (is_object && !name.starts_with("BOXFAL")) spawn(level, placement, index, kind == 1);
        return;
    }
    if (!name.starts_with("PU") && world_.game().spawn_all_test == 0) {
        const Vec3i pos = placement.pos();
        for (const PlayerState& player : world_.players()) {
            const Actor* actor = world_.actor(player.actor);
            if (player.connected == 0 || actor == nullptr) continue;
            const Vec3i way{wrap_sub(pos.x, actor->pos.x), wrap_sub(pos.y, actor->pos.y),
                            wrap_sub(pos.z, actor->pos.z)};
            if (squared(way) <= kNearPlayer) return;
        }
    }
    spawn(level, placement, index, kind == 1);
}

void LevelSystem::spawn(LevelInstance& level, PlacementState& placement, std::size_t index, bool rigid) {
    ActorSystem& system = actors(world_);
    placement.respawn_time = 0;
    ++placement.live_count;
    if (system.find_model(placement.model.view()) == nullptr) return;
    if (placement.is_level_object == 0) set_activation_distance(placement);
    placement.actor = {};
    if (placement.script == Name8("DONTADD") || placement.script == Name8("dontadd")) return;

    ScriptSystem& scripts = world_.scripts();
    if (const LevelData* data = this->data(level.self); data != nullptr && data->of_mod)
        scripts.mutable_library().provide_script(placement.script, "OBJ");
    Actor& actor = system.create(placement.model.view());
    placement.actor = actor.self;
    actor.level = level.self;
    actor.placement = static_cast<s32>(index) + 1;
    if (rigid) scripts.start(actor.self, "zoomup", "OBJ");
    const auto& p = placement.parameters;
    const auto low = [](s32 value) { return static_cast<s16>(value); };
    actor.pos = actor.home_pos = placement.pos();
    actor.script_int_a = p[16];
    actor.script_int_b = p[17];
    actor.script_int_c = p[18];
    actor.script_int_d = p[19];
    actor.level_flag = low(p[20]);
    actor.removed_flag = low(p[21]);
    actor.rot.x = 0;
    actor.rot.y = low(p[3]);
    actor.update_kind = static_cast<s32>(ActorUpdate::Generic);
    actor.param_a = p[4];
    actor.param_b = p[5];
    actor.param_c = p[6];
    // Four waypoint numbers in each parameter, the first in the lowest byte.
    for (std::size_t i = 0; i < 8; ++i) {
        actor.waypoint_ids[i] = static_cast<u8>(p[7 + i / 4] >> (i % 4 * 8));
        actor.waypoint_actions[i] = static_cast<u8>(p[9 + i / 4] >> (i % 4 * 8));
    }
    actor.required_flag = low(p[11]);
    actor.extra_param = low(p[12]);
    actor.water_y = 0xFFFFFF;

    const auto run = [&](Name8 script) {
        ScriptInstance* running = scripts.scripts().find(scripts.start(actor.self, script, "OBJ"));
        if (running == nullptr) return false;
        if (const Model* model = world_.model(actor.model)) running->name = model->name;
        return true;
    };
    if (run(world_.game().spawn_all_test != 0 ? Name8("SPNTEST") : placement.script)) return;
    if (placement.is_level_object != 0) {
        actor.update_kind = static_cast<s32>(ActorUpdate::None);
        run("blonull");
    }
    actor.move_speed = 0x100;
}

void LevelSystem::remove_placements(LevelInstance& level, LevelData& data) {
    store_level(level);
    for (auto it = data.placements.rbegin(); it != data.placements.rend(); ++it) {
        Actor* actor = world_.actor(it->actor);
        if (actor == nullptr) continue;
        for (PlayerState& player : world_.players()) {
            Actor* body = world_.actor(player.actor);
            if (player.connected == 0 || body == nullptr) continue;
            if (body->mount == actor->self) {
                body->mount = {};
                player.movement_mode = static_cast<s32>(MovementMode::Ground);
            }
            if (body->jetpack == actor->self) {
                body->jetpack_bone = 0;
                player.movement_mode = static_cast<s32>(MovementMode::Ground);
            }
        }
        actor->placement = 0;
        if (actor->being_removed == 0) world_.remove_actor(*actor);
    }
    data.placements.clear();
}

PlacementState* LevelSystem::placement(const Actor& actor) {
    LevelData* data = this->data(actor.level);
    if (data == nullptr || actor.placement <= 0 || actor.placement > static_cast<s32>(data->placements.size()))
        return nullptr;
    return &data->placements[static_cast<std::size_t>(actor.placement - 1)];
}

void LevelSystem::placement_actor_freed(Actor& actor) {
    PlacementState* placement = this->placement(actor);
    if (placement == nullptr) return;
    if (actor.removed_flag != 0 && world_.game().game_time < placement->respawn_time) {
        world_.level(actor.level)->flags[actor.removed_flag & 0x1FF] = 1;
    }
    if (placement->respawn_time == kNeverRespawns && !is_babe(placement->model.view())) placement->clear_parameters();
    placement->actor = {};
    --placement->live_count;
}

void LevelSystem::set_respawn_time(Actor& actor, s32 time) {
    if (PlacementState* placement = this->placement(actor)) placement->respawn_time = time;
}

void LevelSystem::remove_with_respawn(Actor& actor, s32 frames) {
    set_respawn_time(actor, frames < 0 ? kNeverRespawns : world_.game().game_time + frames);
    world_.remove_actor(actor);
}

LevelSystem::Objectives LevelSystem::objectives() const {
    const GameState& game = world_.game();
    Objectives count;
    for (const LevelInstance* level = world_.level(world_.first_level()); level; level = world_.level(level->next)) {
        const LevelData* data = this->data(level->self);
        if (level->state != static_cast<s32>(LevelLoadState::Active) || level->visible != 1 || level->level_id == 0x30)
            continue;
        for (const PlacementState& placement : data->placements) {
            if (placement.kind == PlacementKind::Babe) {
                const s32 number = placement.babe_number();
                if (number <= 0 || number >= 64) continue;
                if (game.babe_states[number] == 0) ++count.babes_remaining;
                if (game.babe_states[number] == 1) ++count.babes_saved;
            } else if (placement.is_level_object == 0 && placement.kind == PlacementKind::Enemy) {
                ++(placement.respawn_time == kNeverRespawns ? count.enemies_killed : count.enemies_remaining);
            }
        }
    }
    const LevelInstance* first = world_.level(world_.first_level());
    if (first != nullptr && world_.level_table().name(first->level_id) == "FORT5") {
        // Its one enemy is made by a script.
        count.enemies_remaining = 1;
        count.enemies_killed = 0;
    }
    return count;
}

void LevelSystem::count_objectives() {
    GameState& game = world_.game();
    const Objectives count = objectives();
    game.babes_saved = count.babes_saved;
    game.babes_remaining = count.babes_remaining;
    game.enemies_killed = count.enemies_killed;
    game.enemies_remaining = count.enemies_remaining;
}

}  // namespace blasto
