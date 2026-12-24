#include "game/level/level_system.h"

#include "game/hud/menus.h"

#include "engine/log/sh_log.h"
#include "game/actors/actors.h"
#include "game/level/collision.h"
#include "game/math/fixed.h"
#include "game/player/player_system.h"
#include "game/script/script_events.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace blasto {
namespace {

constexpr s32 kDefaultView = 3500;
constexpr s32 kCellMargin = 7000;  // cells are kept this much farther than the picture reaches
constexpr s32 kExitFrames = 18;
constexpr s32 kSelectButton = 0x100;
// [D_800BFB2C] GameState::sky_id is the index.
constexpr std::array<std::string_view, 8> kSkies = {"BLACK",  "SPORT1", "SPORT2", "SPORT3",
                                                    "DESERT", "SPIRE",  "CITY",   "NULL"};
// [800A2760] Levels whose title is shown when they begin.
constexpr std::array<s32, 14> kTitledLevels = {0, 1, 2, 6, 7, 8, 9, 12, 14, 15, 17, 21, 23, 24};
constexpr s32 kFramesBeforeUnload = 10;

s32 sky_from_name(std::string_view name) {  // [80067388]
    const auto it = std::find(kSkies.begin(), kSkies.end(), name);
    return it == kSkies.end() ? -1 : static_cast<s32>(it - kSkies.begin());
}

s32 square(s32 value) { return wrap_mul(value, value); }
s32 length_squared(const Vec3i& v) { return wrap_add(wrap_add(square(v.x), square(v.y)), square(v.z)); }
Vec3i difference(const Vec3i& a, const Vec3i& b) {
    return {wrap_sub(a.x, b.x), wrap_sub(a.y, b.y), wrap_sub(a.z, b.z)};
}

std::size_t map_bytes(const LevelData& data) {
    return static_cast<std::size_t>((data.columns() * data.rows() + 7) / 8);
}

}  // namespace

void SavedLevel::sync(StateIo& io) {
    io.sync(placement_count);
    io.sync(flags);
    io.sync(killed);
    io.sync(map_cells);
}

void StoryState::sync(StateIo& io) {
    io.sync(hints_given);
    io.sync(epod_seen);
    io.sync(save_requested);
}

LevelSystem::LevelSystem(World& world) : world_(world), files_(world.data(), world.level_table()), parts_(world) {}

void LevelSystem::sync(StateIo& io) {
    parts_.sync(io);
    u32 count = static_cast<u32>(levels_.size());
    io.sync(count);
    if (io.is_loading()) levels_ = std::vector<LevelData>(std::min<u32>(count, 64));
    u32 number = 0;  // of a part: level << 20 | list << 16 | element
    for (LevelData& data : levels_) {
        const u32 parts = ++number << 20;
        io.part(parts);
        io.sync(data.level);
        if (io.is_loading()) {
            const LevelInstance* level = world_.level(data.level);
            data.geometry = level != nullptr ? files_.level(level->level_id) : nullptr;
            if (data.geometry == nullptr) {
                io.fail();
                return;
            }
            data.file = files_.placement(level->level_id);
            data.of_mod = files_.of_mod(level->level_id);
            data.cells.clear();
            data.cells.resize(data.geometry->cells.size());
        }
        // A cell is stored as what differs from the file.
        for (std::size_t i = 0; i < data.cells.size(); ++i) {
            io.part(parts | 1 << 16 | static_cast<u32>(i));
            const std::vector<CollisionTriangle>& file = data.geometry->cells[i].triangles;
            u8 loaded = data.cells[i] != nullptr;
            io.sync(loaded);
            if (loaded == 0) continue;
            if (io.is_loading()) data.cells[i] = std::make_unique<LoadedCell>(LoadedCell{file});
            std::vector<CollisionTriangle>& now = data.cells[i]->triangles;
            std::vector<s32> changed;
            for (std::size_t n = 0; n < now.size(); ++n) {
                if (!(now[n] == file[n])) changed.push_back(static_cast<s32>(n));
            }
            io.sync(changed);
            for (const s32 n : changed) {
                if (n < 0 || n >= static_cast<s32>(now.size())) return io.fail();
                CollisionTriangle& triangle = now[static_cast<std::size_t>(n)];
                io.sync(triangle.flags);
                io.sync(triangle.vertices);
            }
        }
        io.sync_parts(data.placements, parts | 2 << 16);
        io.sync(data.link_points);
        io.sync(data.marks);
        u32 waypoints = static_cast<u32>(data.waypoints.size());
        io.sync(waypoints);
        if (io.is_loading()) data.waypoints.resize(std::min<u32>(waypoints, 256));
        for (fmt::Waypoint& point : data.waypoints) {
            io.sync(point.position);
            io.sync(point.yaw);
        }
        for (fmt::StartPoint& start : data.starts) {
            io.sync(start.position);
            io.sync(start.yaw);
        }
        io.sync(data.map_cells);
    }
    io.sync_parts(saved_, 1 << 16);
    story_.sync(io);
    io.sync(loading_);
    io.sync(arrived_);
    io.sync(next_serial_);
    io.sync(last_unload_frame_);
    io.sync(exit_frames_);
    io.sync(start_index_);
    io.sync(finished_);
    io.sync(started_);
}

const LevelData* LevelSystem::data_of(s32 level_id) const {
    for (const LevelData& data : levels_)
        if (const LevelInstance* level = world_.level(data.level); level != nullptr && level->level_id == level_id) return &data;
    return nullptr;
}

LevelData* LevelSystem::data(EntityRef level) {
    if (!level) return nullptr;
    for (LevelData& data : levels_) {
        if (data.level == level) return &data;
    }
    return nullptr;
}

LevelInstance* LevelSystem::find_level(std::string_view name) {
    for (LevelInstance* level = world_.level(world_.first_level()); level; level = world_.level(level->next)) {
        if (world_.level_table().name(level->level_id) == name) return level;
    }
    return nullptr;
}

bool LevelSystem::contains(const LevelInstance& level, const Vec3i& pos) const {
    const LevelData* data = this->data(level.self);
    if (data == nullptr) return false;
    const fmt::Level& file = data->geometry->file;
    const Actor* player = world_.actor(world_.player(world_.nearest_player(pos)).actor);
    const Actor* jetpack = player != nullptr ? world_.actor(player->jetpack) : nullptr;
    if (jetpack != nullptr && jetpack->script_short_b <= 0) return true;
    // The original takes the number of cells along y, which is 1 in every file.
    const s32 top = file.origin.y - level.offset.y;
    if (top + file.cell_height + 10000 < pos.y || pos.y < top - 2000) return false;
    const s32 left = file.origin.x - level.offset.x;
    const s32 front = file.origin.z - level.offset.z;
    return pos.x >= left - 5000 && pos.z >= front - 5000 && left + file.columns * file.cell_width + 5000 >= pos.x &&
           front + file.rows * file.cell_depth + 5000 >= pos.z;
}

void LevelSystem::run_moment(Moment moment) {
    for (const auto& callback : moments_[static_cast<std::size_t>(moment)]) callback(world_);
}

// ---- Course of the game ---------------------------------------------------------------------------------------------

void LevelSystem::start_game() {
    started_ = 1;
    GameState& game = world_.game();
    game.draw_distance = kDefaultView;
    game.far_distance = kDefaultView + kCellMargin;
    game.draw_distance_step = 10;
    game.level_to_unload = -1;
    ScriptSystem& scripts = world_.scripts();
    scripts.start(game.self, "GLOBAL", "GLOBAL");
    scripts.start(game.self, "chardef", "GLOBAL");
    scripts.run();
    run_moment(Moment::NewGame);
    bool anybody = false;
    for (const PlayerState& player : world_.players()) anybody = anybody || player.connected != 0;
    if (!anybody) create_default_player();
}

// A body and a camera without the code of a player: for tools and tests that only need somebody to be there.
void LevelSystem::create_default_player() {
    Actor& camera = actors(world_).create("");
    camera.update_kind = static_cast<s32>(ActorUpdate::Camera);
    const EntityRef camera_ref = camera.self;
    Actor& body = actors(world_).create("BLASTO");
    body.collision_kind = 1;
    body.update_kind = static_cast<s32>(ActorUpdate::Player);
    PlayerState& player = world_.player(0);
    player.connected = 1;
    player.actor = body.self;
    player.camera = camera_ref;
    player.lives = 5;
    player.view_scale = {4096, 2457, 3072};
}

void LevelSystem::begin_level(s32 level_id, s32 start) {
    world_.game().next_level = level_id;  // before the start: the player is another one among the babes
    if (started_ == 0) start_game();
    start_index_ = start;
    enter_level();
}

void LevelSystem::enter_level() {
    GameState& game = world_.game();
    game.frame = 0;
    game.level_id = game.next_level;
    exit_frames_ = 0;
    finished_ = 0;
    last_unload_frame_ = 0;
    if (load_level(game.level_id) == nullptr) {
        SH_LOG_ERROR(MAP, "level %d: %s", static_cast<int>(game.level_id), files_.error().c_str());
        finished_ = kLevelUnreadable;
        return;
    }
    LevelInstance& level = *world_.level(world_.first_level());
    apply_start_info(level);
    game.level_to_unload = -1;
    game.level_streaming_enabled = 1;
    game.keep_levels_loaded = 0;
    run_moment(Moment::Loaded);
    game.level_ending = 0;
    game.paused = 0;
    game.next_level = kNextLevelNone;
}

void LevelSystem::finish_level() {
    GameState& game = world_.game();
    while (LevelInstance* level = world_.level(world_.first_level())) {
        level->state = static_cast<s32>(LevelLoadState::Unloading);
        level->unload_frame = game.frame - kFramesBeforeUnload;
        unload_level(*level);
    }
    for (PlayerState& player : world_.players()) {
        player.invulnerable = 0;
        player.controls_locked = 0;
        Actor* actor = world_.actor(player.actor);
        if (player.connected == 0 || actor == nullptr) continue;
        if (ScriptInstance* ripples = world_.scripts().find_running(actor->self, "ripples")) ripples->flags |= 1;
        actor->gun = {};
        actor->gun_bone = 0;
        actor->anim_frame = actor->anim_next_frame = 0;
        actor->upper_anim_frame = actor->upper_anim_next_frame = 0;
    }
    actors(world_).free_unused_models(-1);
    start_index_ = game.next_level >= 0 ? game.next_level >> 6 : 0;
    if (game.next_level > 0) game.next_level &= 0x3F;
    run_moment(Moment::Leave);
    if (game.next_level == kNextLevelRestart) game.next_level = game.level_id;
}

void LevelSystem::update_level_change() {
    GameState& game = world_.game();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& player = world_.player(slot);
        const LevelInstance* level = world_.level(player.level);
        const PlayerSystem* players = world_.find_system<PlayerSystem>();
        if (players == nullptr || player.connected == 0 || player.controls_locked != 0 || level == nullptr) continue;
        const PlayerBody& body = players->body(slot);
        if ((body.held & ~body.held_before & kSelectButton) != 0)
            game.map_level = static_cast<s16>(level->level_id + 1);
    }
    if (game.level_to_unload != -1) {
        bool found = false;
        for (LevelInstance* level = world_.level(world_.first_level()); level != nullptr;) {
            LevelInstance* next = world_.level(level->next);
            if (level->level_id == game.level_to_unload && level->state > 0) {
                found = true;
                if (PlayerSystem* players = world_.find_system<PlayerSystem>()) players->fetch_from(level->self);
                unload_level(*level);
            }
            level = next;
        }
        if (!found) game.level_to_unload = -1;
    }
    if (game.frame <= 100 || game.next_level == kNextLevelNone || finished_ != 0) return;

    if (game.seamless_level_change != 0) {
        if (last_unload_frame_ + 30 >= game.frame) return;
        load_level(game.next_level);
        game.next_level = kNextLevelNone;
        return;
    }
    if (game.next_level == game.level_id) {
        game.next_level = kNextLevelNone;
        return;
    }
    // Everybody's death has to be over, except for the last one.
    bool dying = false;
    bool last_life = game.continues == 0;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& player = world_.player(slot);
        if (player.connected == 0) continue;
        dying = dying || *collision(world_).links(slot).death != 0;
        last_life = last_life && player.lives < 0;
    }
    if (!dying) game.level_ending = 1;
    if (dying && !last_life) return;
    if (exit_frames_ == 0) {
        for (s32 number = game.first_script; ScriptInstance* script = world_.scripts().scripts().find(number);
             number = script->next_sibling) {
            script->flags |= 1;
        }
    }
    if (exit_frames_ >= 5) remove_everything();
    if (++exit_frames_ < kExitFrames) return;
    finish_level();
    if (game.next_level == kNextLevelMenu || game.next_level == kNextLevelWon) {
        finished_ = game.next_level;
        return;
    }
    enter_level();
    game.frame = -1;  // the tick that ends now adds one: the level's first frame is 0
}

void LevelSystem::remove_everything() {
    const auto kept = [&](const Actor& actor) {
        for (const PlayerState& player : world_.players()) {
            if (player.connected == 0) continue;
            if (actor.self == player.actor || actor.self == player.camera) return true;
            const Actor* body = world_.actor(player.actor);
            if (body == nullptr) continue;
            if (actor.self == body->mount) return true;
            const std::string_view name = actors(world_).model_name(actor);
            if (name == "BLASNUD" && player.lives > 0) return true;
            if (name == "JETPACK" && body->jetpack == actor.self && player.lives > 0) return true;
        }
        return false;
    };
    for (Actor* actor = world_.actor(world_.game().all_actors); actor != nullptr;) {
        Actor* next = world_.actor(actor->next_actor);
        if (!kept(*actor)) {
            for (PlayerState& player : world_.players()) {
                Actor* body = world_.actor(player.actor);
                if (body == nullptr || body->jetpack != actor->self) continue;
                body->jetpack = {};
                body->jetpack_bone = 0;
            }
            if (actor->being_removed == 0) world_.remove_actor(*actor);
        }
        actor = next;
    }
    for (LevelInstance* level = world_.level(world_.first_level()); level != nullptr;) {
        LevelInstance* next = world_.level(level->next);
        if (level->state > 0) unload_level(*level);
        level = next;
    }
}

// ---- Loading --------------------------------------------------------------------------------------------------------

LevelInstance* LevelSystem::load_level(s32 level_id, s32 entry) {
    if (files_.level(level_id) == nullptr) return nullptr;
    GameState& game = world_.game();
    const bool first = !world_.first_level();
    LevelInstance& level = world_.create_level(level_id);
    level.serial = next_serial_++;
    if (level_id < static_cast<s32>(saved_.size())) {
        const SavedLevel& saved = saved_[static_cast<std::size_t>(level_id)];
        if (saved.placement_count != 0) std::copy(saved.flags.begin(), saved.flags.end(), level.flags);
    }
    // A script's name has room for seven letters.
    const std::string_view name = world_.level_table().name(level_id);
    world_.scripts().start(level.self, Name8(name.size() < 8 ? name : name.substr(1)), "LEVEL");
    const open::LevelEntry* known = world_.level_table().find(level_id);
    const bool of_the_disc = level_name(level_id) == name;
    if (of_the_disc ? std::find(kTitledLevels.begin(), kTitledLevels.end(), level_id) != kTitledLevels.end()
                    : known != nullptr && !known->title.empty() && level_id + 1 < kTitleGameOver) {
        game.title_state = static_cast<s16>(level_id + 1);
    }

    if (first) {
        run_moment(Moment::Clear);
    }

    const bool seamless = game.seamless_level_change != 0;
    game.level_change_ready = 0;
    if (audio_) {
        // The parts between the levels go on with the music and the sounds of a neighbour.  // [part of 80067FC4]
        const std::string_view from = world_.level_table().name(world_.level(world_.first_level())->level_id);
        LevelAudio audio{name, name, true};
        if (name == "FORT5") {
            audio = {name, name, false};
        } else if (from == "SP3TOSWP") {
            audio = {{}, name, false};
        } else if (seamless && name == "CITY1") {
            audio = {"VORTCITY", name, false};
        } else if (from == "DES2ANT1" || from == "DES2SWM1" || from == "DES2SWM2" || from == "DES2SWM3") {
            audio = {name, name, false};
        }
        if (known != nullptr && !known->sounds.empty()) audio.sounds = audio.music = known->sounds;
        audio_(world_, level, audio);
    }
    if (plan_ && !first) {
        plan_->arriving.emplace_back(level_id, entry);
    } else {
        finish_loading(level, entry, first);
    }
    return &level;
}

void LevelSystem::finish_loading(LevelInstance& level, s32 entry, bool first) {
    GameState& game = world_.game();
    place_level(level, entry);
    LevelData& data = *this->data(level.self);
    data.file = files_.placement(level.level_id);
    if (data.file != nullptr) {
        apply_placement_file(level, data);
    } else {
        game.seamless_level_change = 0;
        add_level_objects(level, data);
    }
    game.level_change_ready = 1;
    level.state = static_cast<s32>(LevelLoadState::Active);
    if (first && data.file == nullptr) {
        // A connecting part has no start of its own: the corner of its last cell with polygons.  // [80054904]
        const Vec3i at = game.grid_start_pos;
        set_players_to(at, 0);
        for (PlayerState& player : world_.players()) {
            for (SafePosition& place : player.safe_positions) place = {};
            player.safe_position_index = 0;
        }
        game.start_pos = level.start_pos = at;
    }
}

void LevelSystem::place_level(LevelInstance& level, s32 entry) {
    LevelData& data = levels_.emplace_back();
    data.level = level.self;
    data.geometry = files_.level(level.level_id);
    data.of_mod = files_.of_mod(level.level_id);
    const fmt::Level& file = data.geometry->file;
    data.cells.resize(data.geometry->cells.size());
    data.map_cells.assign(map_bytes(data), 0);
    if (level.level_id < static_cast<s32>(saved_.size())) {
        const SavedLevel& saved = saved_[static_cast<std::size_t>(level.level_id)];
        if (saved.map_cells.size() == data.map_cells.size()) data.map_cells = saved.map_cells;
    }
    for (s32 z = 0; z < data.rows(); ++z) {
        for (s32 x = 0; x < data.columns(); ++x) {
            if (data.cell_is_empty(x, z)) continue;
            world_.game().grid_start_pos = {file.origin.x + x * file.cell_width, 0,
                                            file.origin.z + z * file.cell_depth};
        }
    }

    const LevelData* first = this->data(world_.first_level());
    if (entry >= 0 && first != nullptr) {
        for (const fmt::LinkPoint& point : file.links) {
            if (point.id != entry) continue;
            level.offset = difference(point.position, first->link_points[static_cast<std::size_t>(entry)]);
            break;
        }
    }
    for (const fmt::LinkPoint& point : file.links) {
        if ((point.position.x == 0 && point.position.z == 0) || point.id < 0 ||
            point.id >= static_cast<s32>(data.link_points.size())) {
            continue;
        }
        data.link_points[static_cast<std::size_t>(point.id)] = difference(point.position, level.offset);
    }
    data.marks = file.marks;
    for (Vec3i& mark : data.marks) {
        if (mark.x != 0 || mark.z != 0) mark = difference(mark, level.offset);
    }
}

void LevelSystem::apply_placement_file(LevelInstance& level, LevelData& data) {
    GameState& game = world_.game();
    const fmt::LevelPlacement& file = *data.file;
    const bool first = world_.first_level() == level.self;
    game.seamless_level_change = 0;
    level.has_start = 1;

    const fmt::HorizonPlane& plane = file.horizon;
    const auto low = [](s32 value) { return static_cast<s16>(value); };
    game.level_tag12 = low(plane.y);
    game.water_red = plane.colour.r;
    game.water_green = plane.colour.g;
    game.water_blue = plane.colour.b;
    game.water_semi_transparent = plane.translucent;
    game.water_blend_mode = static_cast<s16>(plane.blend);
    game.water_anim_shift = low(plane.scroll_shift);
    game.water_enabled = plane.enabled;
    game.water_tint_red = file.underwater.colour.r;
    game.water_tint_green = file.underwater.colour.g;
    game.water_tint_blue = file.underwater.colour.b;
    game.water_tint_blend_mode = static_cast<s16>(file.underwater.blend);
    game.level_tag20 = low(file.unused_environment[0]);
    game.level_tag21 = low(file.unused_environment[1]);

    level.view_distance = file.draw_distance != 0 ? file.draw_distance : kDefaultView;
    if (first && !level.next) {
        game.draw_distance_target = game.draw_distance = level.view_distance;
        game.far_distance = game.draw_distance + kCellMargin;
    }
    for (const s16 group : file.visible_groups) {
        if (group > 0 && group < 512) level.flags[group] = 1;
    }
    std::copy(file.values.begin(), file.values.end(), level.shared_values);
    level.sky_id = sky_from_name(file.background);
    level.background_red = file.background_colour.x;
    level.background_green = file.background_colour.y;
    level.background_blue = file.background_colour.z;

    data.starts = file.starts;
    for (std::size_t i = 0; i < data.starts.size(); ++i) {
        data.starts[i].position = difference(data.starts[i].position, level.offset);
        game.start_yaws[i] = data.starts[i].yaw;
    }
    game.start_pos = data.starts[0].position;
    game.start_pos_1 = data.starts[1].position;
    game.start_pos_2 = data.starts[2].position;
    const LevelInstance* first_level = world_.level(world_.first_level());
    if (first || first_level->state == static_cast<s32>(LevelLoadState::Unloading)) {
        const fmt::StartPoint& start = data.starts[static_cast<std::size_t>(std::clamp(start_index_, 0, 2))];
        game.start_pos = start.position;
        game.start_yaws[0] = start.yaw;
        set_players_to(start.position, start.yaw);
    }
    start_index_ = 0;
    level.start_pos = game.start_pos;

    data.waypoints = file.waypoints;
    for (fmt::Waypoint& point : data.waypoints) {
        if (point.position.x != 0 || point.position.z != 0) point.position = difference(point.position, level.offset);
    }

    for (const fmt::Placement& source : file.placements) add_placement(level, data, source);
    add_level_objects(level, data);
    level.enemy_count = static_cast<s32>(std::count_if(data.placements.begin(), data.placements.end(),
                                                       [](const auto& p) { return p.kind == PlacementKind::Enemy; }));
    if (level.level_id >= static_cast<s32>(saved_.size())) return;
    const SavedLevel& saved = saved_[static_cast<std::size_t>(level.level_id)];
    if (saved.placement_count != static_cast<s32>(data.placements.size())) return;
    for (std::size_t i = 0; i < saved.killed.size() && i < data.placements.size(); ++i) {
        if (saved.killed[i] != 0) data.placements[data.placements.size() - 1 - i].respawn_time = kNeverRespawns;
    }
}

void LevelSystem::set_players_to(const Vec3i& pos, s32 yaw) {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState& player = world_.player(slot);
        Actor* actor = world_.actor(player.actor);
        if (player.connected == 0 || actor == nullptr) continue;
        actor->pos = pos;
        const auto& links = collision(world_).links(slot);
        *links.wanted_yaw = *links.view_yaw = yaw;
        reset_safe_positions(player, *actor);
    }
}

void LevelSystem::unload_level(LevelInstance& level) {
    if (level.state == static_cast<s32>(LevelLoadState::Loading)) return;
    GameState& game = world_.game();
    LevelData* data = this->data(level.self);
    if (data == nullptr) return;
    level.visible = 0;
    if (game.title_state != 0 && game.title_state == level.level_id + 1) game.title_state = 0;
    LevelInstance* first = world_.level(world_.first_level());
    for (PlayerState& player : world_.players()) {
        if (player.level == level.self) player.level = &level == first ? first->next : first->self;
    }
    if (level.unload_frame == -1) {
        remove_placements(level, *data);
        level.state = static_cast<s32>(LevelLoadState::Unloading);
        level.unload_frame = game.frame;
        return;
    }
    if (game.frame < level.unload_frame + kFramesBeforeUnload) return;

    for (s32 z = 0; z < data->rows(); ++z) {
        for (s32 x = 0; x < data->columns(); ++x) unload_cell(*data, x, z);
    }
    last_unload_frame_ = game.frame;
    for (Actor* actor = world_.actor(game.all_actors); actor != nullptr; actor = world_.actor(actor->next_actor)) {
        if (actor->level != level.self || actor->being_removed != 0 || world_.player_slot_of(actor->creator) >= 0)
            continue;
        if (world_.player_slot_of(actor->self) >= 0) continue;
        world_.remove_actor(*actor);
    }
    actors(world_).free_level_models(level);
    std::erase_if(levels_, [&](const LevelData& entry) { return entry.level == level.self; });
    world_.free_level(level);
    if (const LevelInstance* left = world_.level(world_.first_level())) game.level_id = left->level_id;
}

void LevelSystem::store_level(const LevelInstance& level) {
    const LevelData* data = this->data(level.self);
    if (data == nullptr || data->placements.empty() || level.level_id >= static_cast<s32>(saved_.size())) return;
    SavedLevel& saved = saved_[static_cast<std::size_t>(level.level_id)];
    if (saved.placement_count == 0) saved.placement_count = static_cast<s32>(data->placements.size());
    std::copy(std::begin(level.flags), std::end(level.flags), saved.flags.begin());
    saved.map_cells = data->map_cells;
    count_objectives();
    saved.killed.clear();
    for (auto it = data->placements.rbegin(); it != data->placements.rend(); ++it) {
        saved.killed.push_back(it->respawn_time == kNeverRespawns);
    }
}

// ---- Atmosphere -----------------------------------------------------------------------------------------------------

void LevelSystem::apply_start_info(const LevelInstance& level) {
    if (level.has_start == 0) return;
    GameState& game = world_.game();
    game.target_background_red = level.background_red;
    game.target_background_green = level.background_green;
    game.target_background_blue = level.background_blue;
    game.background_red = static_cast<s16>(level.background_red);
    game.background_green = static_cast<s16>(level.background_green);
    game.background_blue = static_cast<s16>(level.background_blue);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (Actor* actor = world_.actor(world_.player(slot).actor)) actor->pos = level.start_pos;
    }
    game.draw_distance_target = game.draw_distance = level.view_distance;
    game.far_distance = level.view_distance + kCellMargin;
    game.sky_brightness = game.sky_brightness_target = 0x80;
    game.prev_sky_id = game.sky_id;
    game.sky_id = level.sky_id;
}

void LevelSystem::update_atmosphere() {
    GameState& game = world_.game();
    const LevelInstance* first = world_.level(world_.first_level());
    if (first == nullptr || first->state != static_cast<s32>(LevelLoadState::Active)) return;
    if (game.frame >= 0x79) {
        if (game.draw_distance_target - game.draw_distance_step >= game.draw_distance) {
            game.draw_distance += game.draw_distance_step;
        }
        if (game.draw_distance >= game.draw_distance_target + game.draw_distance_step) {
            game.draw_distance -= game.draw_distance_step;
        }
        // A real level sets the mood, also for the parts that lead to it.
        const LevelInstance* next = world_.level(first->next);
        const LevelInstance& level = next == nullptr || first->has_start != 0 ? *first : *next;
        if (level.has_start != 0) {
            game.target_background_red = level.background_red;
            game.target_background_green = level.background_green;
            game.target_background_blue = level.background_blue;
            game.draw_distance_target = level.view_distance;
            if (&level == first) game.sky_brightness_target = 0x80;
            game.prev_sky_id = game.sky_id;
            game.sky_id = level.sky_id;
        } else {
            if (level.level_id == 26) game.sky_brightness = 0;
            game.target_background_red = game.target_background_green = game.target_background_blue = 0;
            game.sky_brightness_target = 0;
            game.draw_distance_target = kDefaultView;
        }
        const auto step = [](auto& value, s32 target) {
            if (value < target) {
                ++value;
            } else if (target < value) {
                --value;
            }
        };
        step(game.sky_brightness, game.sky_brightness_target);
        if (find_level("SP3TOSWP") != nullptr && find_level("DESERT1") != nullptr) game.sky_brightness = 0;
        step(game.background_red, game.target_background_red);
        step(game.background_green, game.target_background_green);
        step(game.background_blue, game.target_background_blue);
    }
    game.far_distance = game.draw_distance + kCellMargin;
}

// ---- Models that scripts ask for ------------------------------------------------------------------------------------

bool LevelSystem::model_is_ready(std::string_view name) {
    const Name8 key = model_key(name);
    if (plan_) return std::find(plan_->usable.begin(), plan_->usable.end(), key) != plan_->usable.end();
    bool present = false;
    world_.each_model([&](const Model& model) { present = present || model.name == key; });
    if (!present && actors(world_).find_model(name) != nullptr) {
        // What PRELOAD/FILELIST names is in memory from the start.
        constexpr std::array<std::string_view, 6> kPreloaded = {"SPEAR", "SKULL", "TRIGOBJ", "MINE", "GUN1", "NUKE2"};
        if (std::find(kPreloaded.begin(), kPreloaded.end(), key.view()) != kPreloaded.end()) return true;
        loading_.push_back(key);
    }
    return present && std::find(loading_.begin(), loading_.end(), key) == loading_.end();
}

void LevelSystem::request_model(EntityRef object, std::string_view name) {
    const Name8 key = model_key(name);
    bool ready = model_is_ready(name);
    // The original throws away what nobody uses and then has to load it again.
    if (plan_) ready = std::find(plan_->made.begin(), plan_->made.end(), key) != plan_->made.end();
    if (actors(world_).find_model(name) == nullptr) return;
    if (ready) {
        world_.scripts().raise_event(object, script_event::model_loaded);
    } else if (plan_ && plan_->answered == std::pair{plan_->tick, key}) {  // asked for later in the same tick
        plan_->answered = {};
        world_.scripts().raise_event(object, script_event::model_loaded);
    } else if (plan_) {
        plan_->asked.emplace_back(object, key);
    } else {
        arrived_.push_back(object);
    }
}

void LevelSystem::deliver_models() {
    loading_.clear();
    const std::vector<EntityRef> arrived = std::exchange(arrived_, {});
    for (const EntityRef object : arrived) world_.scripts().raise_event(object, script_event::model_loaded);
}

void LevelSystem::follow(LoadPlan plan) {
    plan_ = std::make_unique<Plan>();
    plan_->load = std::move(plan);
}

void LevelSystem::run_plan(Phase phase) {
    if (!plan_) return;
    if (phase == Phase::Portals) ++plan_->tick;
    const auto level_by_id = [&](s32 id) {
        LevelInstance* level = world_.level(world_.first_level());
        while (level != nullptr && level->level_id != id) level = world_.level(level->next);
        return level;
    };
    while (plan_->next < plan_->load.entries.size()) {
        const LoadPlan::Entry& entry = plan_->load.entries[plan_->next];
        if (entry.tick > plan_->tick || (entry.tick == plan_->tick && entry.phase > phase)) return;
        ++plan_->next;
        LevelInstance* level = level_by_id(entry.level);
        LevelData* data = level != nullptr ? this->data(level->self) : nullptr;
        switch (entry.what) {
            case LoadPlan::What::Model:
                plan_->usable.push_back(entry.name);
                break;
            case LoadPlan::What::Gone:
                std::erase(plan_->usable, entry.name);
                break;
            case LoadPlan::What::Made:
                plan_->made.push_back(entry.name);
                break;
            case LoadPlan::What::Unmade:
                std::erase(plan_->made, entry.name);
                break;
            case LoadPlan::What::Place:
                if (data != nullptr && entry.x >= 0 && entry.x < static_cast<s32>(data->placements.size())) {
                    const std::size_t index = static_cast<std::size_t>(entry.x);
                    if (data->placements[index].model != entry.name)
                        SH_LOG_ERROR(MAP, "load plan: placement %d is %s, not %s", static_cast<int>(entry.x),
                                     data->placements[index].model.str().c_str(), entry.name.str().c_str());
                    spawn(*level, data->placements[index], index, true);
                }
                break;
            case LoadPlan::What::Asked: {
                std::erase_if(plan_->asked, [&](const auto& asked) { return !world_.exists(asked.first); });
                const auto it = std::find_if(plan_->asked.begin(), plan_->asked.end(),
                                             [&](const auto& asked) { return asked.second == entry.name; });
                if (it == plan_->asked.end()) {
                    plan_->answered = {plan_->tick, entry.name};
                    break;
                }
                const EntityRef object = it->first;
                plan_->asked.erase(it);
                world_.scripts().raise_event(object, script_event::model_loaded);
                break;
            }
            case LoadPlan::What::Level:
                for (auto it = plan_->arriving.begin(); level != nullptr && it != plan_->arriving.end(); ++it) {
                    if (it->first != entry.level) continue;
                    const s32 from = it->second;
                    plan_->arriving.erase(it);
                    finish_loading(*level, from, false);
                    break;
                }
                break;
            case LoadPlan::What::Loaded: {
                const s32 index = data != nullptr ? data->cell_index(entry.x, entry.z) : -1;
                if (index < 0) break;
                const std::size_t i = static_cast<std::size_t>(index);
                data->cells[i] = std::make_unique<LoadedCell>(LoadedCell{data->geometry->cells[i].triangles, false});
                break;
            }
            case LoadPlan::What::Cell:
                if (data != nullptr && data->cell(entry.x, entry.z) != nullptr)
                    make_cell_parts(*level, *data, entry.x, entry.z);
                break;
            case LoadPlan::What::Wait:
                ++plan_->tick;
                break;
            case LoadPlan::What::Mute:
            case LoadPlan::What::Unsaid:
            case LoadPlan::What::Busy:
            case LoadPlan::What::Bare:
            case LoadPlan::What::Open:
            case LoadPlan::What::Late:
            case LoadPlan::What::Unread:
            case LoadPlan::What::Shut:
                break;
            case LoadPlan::What::Drawn:
                if (LoadedCell* cell = data != nullptr ? data->cell(entry.x, entry.z) : nullptr) cell->solid = true;
                break;
            case LoadPlan::What::NoCell:
                if (data != nullptr) unload_cell(*data, entry.x, entry.z);
                break;
        }
    }
}

// ---- Neighbour levels -----------------------------------------------------------------------------------------------

// Numbers of LEVELS.LK, and where their places of approach start in link_points.
constexpr s32 kLinkCount = 50;
constexpr s32 kApproachPoints = 100;

void LevelSystem::update_portals() {
    const GameState& game = world_.game();
    LevelInstance* first = world_.level(world_.first_level());
    if (game.frame < 0x1E || first == nullptr || game.level_streaming_enabled == 0) return;
    if (first->state != static_cast<s32>(LevelLoadState::Active) && game.seamless_level_change != 0) return;
    for (LevelInstance* level = first; level != nullptr;) {
        LevelInstance* next = world_.level(level->next);
        if (level->state == static_cast<s32>(LevelLoadState::Unloading)) unload_level(*level);
        level = next;
    }
    first = world_.level(world_.first_level());
    if (first == nullptr) return;

    struct Visitor {
        Vec3i pos;
        bool in_air;
    };
    std::vector<Visitor> visitors;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& player = world_.player(slot);
        const Actor* actor = world_.actor(player.actor);
        if (player.connected == 0 || actor == nullptr) continue;
        const PlayerMotionLinks& links = collision(world_).links(slot);
        if (*links.death != 0) return;
        visitors.push_back({actor->pos, *links.in_air != 0});
    }
    const auto& lines = world_.level_table().links();
    LevelInstance* second = world_.level(first->next);
    const LevelData* first_data = data(first->self);
    if (first_data == nullptr || (second != nullptr && data(second->self) == nullptr)) return;
    const LevelData& here = *first_data;
    if (second == nullptr) {
        // Somebody comes near the place where another level begins.
        if (first->state != static_cast<s32>(LevelLoadState::Active)) return;
        const std::string_view name = world_.level_table().name(first->level_id);
        for (const fmt::LevelLink& line : lines) {
            if (line.number < 0 || line.number >= kLinkCount) continue;
            if ((line.link_id == 1 && line.from != name) || (line.link_id == 2 && line.to != name)) continue;
            if (line.from != name && line.to != name) continue;
            const Vec3i& point = here.link_points[static_cast<std::size_t>(line.number + kApproachPoints)];
            if (point.x == 0 && point.z == 0) continue;
            const bool near = std::any_of(visitors.begin(), visitors.end(), [&](const Visitor& visitor) {
                const Vec3i way = difference(point, visitor.pos);
                return std::abs(way.x) <= line.distance && std::abs(way.y) <= line.distance &&
                       std::abs(way.z) <= line.distance && length_squared(way) < square(line.distance);
            });
            if (!near) continue;
            const s32 other = world_.level_table().number(line.from == name ? line.to : line.from);
            if (other >= 0 && load_level(other, line.number) != nullptr) return;
        }
        return;
    }

    // Everybody is far from the place where they meet: the one behind them goes.
    if (second->state == static_cast<s32>(LevelLoadState::Loading) || game.keep_levels_loaded != 0) return;
    LevelInstance* gone = second;
    for (const fmt::LevelLink& line : lines) {
        if (line.number < 0 || line.number >= kLinkCount) continue;
        if (std::any_of(visitors.begin(), visitors.end(), [](const Visitor& visitor) { return visitor.in_air; }))
            return;
        const Vec3i& point = data(gone->self)->link_points[static_cast<std::size_t>(line.number + kApproachPoints)];
        if ((point.x == 0 && point.z == 0) || find_level(line.from) == nullptr || find_level(line.to) == nullptr)
            continue;
        const Vec3i& first_point = here.link_points[static_cast<std::size_t>(line.number + kApproachPoints)];
        const s32 limit = square(line.distance + 0x400);
        int in_first = 0;
        int in_second = 0;
        for (const Visitor& visitor : visitors) {
            const s32 to_first = length_squared(difference(first_point, visitor.pos));
            const s32 to_other = length_squared(difference(point, visitor.pos));
            if (to_other < limit || to_first < limit) {
                in_first = in_second = 1;
                break;
            }
            ++(to_other < to_first ? in_second : in_first);
        }
        if (in_first != 0 && in_second != 0) continue;
        if (in_second != 0) gone = first;
        // The distances are a guess that was good enough for one player: nobody loses the ground he stands on.
        const bool stood_on =
            visitors.size() > 1 && std::ranges::any_of(world_.players(), [&](const PlayerState& player) {
                return player.connected != 0 && player.level == gone->self;
            });
        if (gone->state > 0 && !stood_on) unload_level(*gone);
    }
}

void LevelSystem::wait_for_loading() {  // [80038E14]
    constexpr s32 kLongestWait = 451;
    GameState& game = world_.game();
    if (game.reloading == 0) return;
    const auto connected = std::count_if(world_.players().begin(), world_.players().end(),
                                         [](const PlayerState& player) { return player.connected != 0; });
    // Several players do not wait for the words of one.
    const bool speech = connected == 1 && world_.system<SoundSystem>().speech_playing();
    const bool loading = plan_ && plan_->load.loads(plan_->tick);
    if ((!speech && !loading) || game.reloading > kLongestWait)
        game.reloading = 0;
    else
        ++game.reloading;
}

// ---- Cells ----------------------------------------------------------------------------------------------------------

void LevelSystem::load_cell(LevelInstance& level, LevelData& data, s32 x, s32 z) {
    const std::size_t index = static_cast<std::size_t>(data.cell_index(x, z));
    data.cells[index] = std::make_unique<LoadedCell>(LoadedCell{data.geometry->cells[index].triangles});
    make_cell_parts(level, data, x, z);
}

void LevelSystem::make_cell_parts(LevelInstance& level, LevelData& data, s32 x, s32 z) {
    const std::size_t index = static_cast<std::size_t>(data.cell_index(x, z));
    const fmt::Level& file = data.geometry->file;
    const fmt::LevelCell& cell = file.cells[index];
    const Vec3i corner{file.origin.x + file.cell_width * x, 0, file.origin.z + file.cell_depth * z};
    const Vec3i origin{cell.origin_x - level.offset.x, -level.offset.y, cell.origin_z - level.offset.z};
    const s32 number = x | z << 16;
    for (const fmt::StaticPolygon& polygon : cell.polygons) {
        if (polygon.effect() == 0) continue;
        // Invisible polygons join only when they are marked for it, but any of them brings the object to life.
        const bool joins = polygon.visible || (polygon.flags & fmt::polygon_flags::kEffectMarker) != 0;
        TaggedObject* object = parts_.find(polygon.effect(), polygon.instance, {}, level.self);
        if (object == nullptr) {
            const Vec3s& vertex = polygon.vertices[0];
            const std::size_t name = static_cast<std::size_t>(polygon.effect()) - 1;
            object = &parts_.create(&level, nullptr, polygon.effect(), polygon.instance,
                                    name < file.effect_names.size() ? file.effect_names[name] : std::string{},
                                    {vertex.x + corner.x, vertex.y, vertex.z + corner.z}, number);
        } else if (object->active == 0 && joins) {
            world_.scripts().send_message(object->self, {}, 2, std::array<s32, 1>{0});
            object->active = 1;
        }
        if (joins) parts_.add_polygon(*object, polygon, number, origin);
    }
}

void LevelSystem::unload_cell(LevelData& data, s32 x, s32 z) {
    const s32 index = data.cell_index(x, z);
    if (index < 0 || data.cells[static_cast<std::size_t>(index)] == nullptr) return;
    parts_.remove_cell(data.level, x | z << 16);
    data.cells[static_cast<std::size_t>(index)].reset();
}

void LevelSystem::update_cells() {
    const GameState& game = world_.game();
    if (game.frame < 2) return;
    const s32 far = game.far_distance;
    for (LevelInstance* level = world_.level(world_.first_level()); level != nullptr;
         level = world_.level(level->next)) {
        LevelData* loaded = this->data(level->self);
        if (level->state != static_cast<s32>(LevelLoadState::Active) || loaded == nullptr) continue;
        if (level->load_frame == game.frame) continue;  // the disc has only begun to turn for a new neighbour
        LevelData& data = *loaded;
        const fmt::Level& file = data.geometry->file;

        // Each player has a window of 10 x 10 cells.
        struct Window {
            s32 x, z;              // first cell
            s32 local_x, local_z;  // the player in level coordinates
        };
        std::vector<Window> windows;
        for (const PlayerState& player : world_.players()) {
            const Actor* actor = world_.actor(player.actor);
            if (player.connected == 0 || actor == nullptr) continue;
            const s32 local_x = actor->pos.x + level->offset.x;
            const s32 local_z = actor->pos.z + level->offset.z;
            windows.push_back({(local_x - file.origin.x) / file.cell_width - 5,
                               (local_z - file.origin.z) / file.cell_depth - 5, local_x, local_z});
        }
        const auto distance = [&](const Window& w, s32 x, s32 z) {
            return Vec3i{std::abs(file.origin.x + file.cell_width * x - w.local_x + file.cell_width / 2), 0,
                         std::abs(file.origin.z + file.cell_depth * z - w.local_z + file.cell_depth / 2)};
        };
        const auto inside = [](const Window& w, s32 x, s32 z) {
            return x >= w.x && x < w.x + 10 && z >= w.z && z < w.z + 10;
        };
        const auto keeps = [&](const Window& w, s32 x, s32 z) {
            if (plan_) return true;
            if (inside(w, x, z)) {
                if (game.frame < 0x15) return true;
                const Vec3i d = distance(w, x, z);
                const s32 dx = d.x - file.cell_width;
                const s32 dz = d.z - file.cell_depth;
                return dx < far && dz < far && wrap_add(square(dx), square(dz)) <= square(far);
            }
            // Outside of the window it goes when the cell that takes its place exists.
            const auto place = [](s32 cell, s32 start) { return start + ((cell - start) % 10 + 10) % 10; };
            return data.cell_index(place(x, w.x), place(z, w.z)) < 0;
        };
        const auto wants = [&](const Window& w, s32 x, s32 z) {
            if (plan_ || !inside(w, x, z)) return false;
            const Vec3i d = distance(w, x, z);
            return d.x < far && d.z < far && wrap_add(square(d.x), square(d.z)) <= square(far);
        };
        for (s32 z = 0; z < data.rows(); ++z) {
            for (s32 x = 0; x < data.columns(); ++x) {
                if (data.cell(x, z) == nullptr) continue;
                if (std::none_of(windows.begin(), windows.end(), [&](const Window& w) { return keeps(w, x, z); })) {
                    unload_cell(data, x, z);
                }
            }
        }
        for (s32 z = 0; z < data.rows(); ++z) {
            for (s32 x = 0; x < data.columns(); ++x) {
                if (data.cell(x, z) != nullptr || data.cell_is_empty(x, z)) continue;
                if (std::any_of(windows.begin(), windows.end(), [&](const Window& w) { return wants(w, x, z); })) {
                    load_cell(*level, data, x, z);
                }
            }
        }
        if (level->visible != 0 && game.frame >= 0x14 && level->load_frame < game.frame) mark_seen_cells(*level, data);
    }
}

// The cells that were near and in the picture appear on the map.  // [part of 8006B7A0]
void LevelSystem::mark_seen_cells(const LevelInstance& level, LevelData& data) {
    const GameState& game = world_.game();
    const fmt::Level& file = data.geometry->file;
    for (const PlayerState& player : world_.players()) {
        const Actor* actor = world_.actor(player.actor);
        if (player.connected == 0 || actor == nullptr) continue;
        Matrix eye = rot_matrix_yxz(player.camera_rot);
        scale_matrix(eye, player.view_scale);
        const Matrix view = transpose(eye);
        const s32 sine = rsin(player.camera_rot.y);
        const s32 cosine = rcos(player.camera_rot.y);
        for (s32 z = 0; z < data.rows(); ++z) {
            for (s32 x = 0; x < data.columns(); ++x) {
                if (data.cell(x, z) == nullptr) continue;
                const Vec3i centre{file.origin.x + file.cell_width * x + file.cell_width / 2 - level.offset.x, 0,
                                   file.origin.z + file.cell_depth * z + file.cell_depth / 2 - level.offset.z};
                const s32 dx = centre.x - actor->pos.x;
                const s32 dz = centre.z - actor->pos.z;
                if (wrap_add(wrap_mul(dx, sine), wrap_mul(dz, cosine)) >> 12 >= 0xD49) continue;
                const s32 cx = centre.x - player.camera_pos.x;
                const s32 cz = centre.z - player.camera_pos.z;
                if (std::abs(cx) >= 32000 || std::abs(cz) >= 32000) continue;
                const Vec3i seen = transform(view, {static_cast<s16>(cx), 0, static_cast<s16>(cz)});
                const s32 limit = game.sky_param_a * (seen.z + file.cell_depth) + 0x19000;
                if (seen.x * 256 >= limit || -limit >= seen.x * 256) continue;
                const s32 index = data.cell_index(x, z);
                data.map_cells[static_cast<std::size_t>(index / 8)] |= static_cast<u8>(1 << (index & 7));
            }
        }
    }
}

// ---- Places ---------------------------------------------------------------------------------------------------------

const fmt::Waypoint* LevelSystem::waypoint(EntityRef level, s32 number) const {
    const LevelData* data = this->data(level ? level : world_.first_level());
    if (data == nullptr || number < 0 || static_cast<std::size_t>(number) >= data->waypoints.size()) return nullptr;
    return &data->waypoints[static_cast<std::size_t>(number)];
}

s32 LevelSystem::water_height(s32 x, s32 z) const {
    for (const LevelInstance* level = world_.level(world_.first_level()); level; level = world_.level(level->next)) {
        const LevelData* data = this->data(level->self);
        if (data == nullptr || level->state != static_cast<s32>(LevelLoadState::Active)) continue;
        const fmt::Level& file = data->geometry->file;
        const s32 cell_x = (x + level->offset.x - file.origin.x) / file.cell_width;
        const s32 cell_z = (z + level->offset.z - file.origin.z) / file.cell_depth;
        const LoadedCell* cell = data->cell(cell_x, cell_z);
        if (cell == nullptr) continue;
        // The water follows the triangles of the collision.
        const std::size_t water = static_cast<std::size_t>(
            data->geometry->cells[static_cast<std::size_t>(data->cell_index(cell_x, cell_z))].starts[4]);
        if (water < cell->triangles.size()) return cell->triangles[water].vertices[0].y - level->offset.y;
    }
    return 0xFFFFFF;
}

// ---- Map ------------------------------------------------------------------------------------------------------------

bool LevelSystem::map_point_to_cell(s32 x, s32 y, const LevelInstance& level, s32& cell_x, s32& cell_z) {
    const LevelData* data = this->data(level.self);
    const open::LevelEntry* entry = world_.level_table().find(level.level_id);
    if (data == nullptr || entry == nullptr || !entry->map) return false;
    const fmt::MapPlacement* map = &*entry->map;
    cell_x = (map->scale_x * x >> 12) + map->offset_x;
    cell_z = (map->scale_y * y >> 12) + map->offset_y;
    if ((map->quarter_turns & 1) != 0) std::swap(cell_x, cell_z);
    const fmt::Level& file = data->geometry->file;
    cell_x = (cell_x - file.origin.x) / file.cell_width;
    cell_z = (cell_z - file.origin.z) / file.cell_depth;
    return data->cell_index(cell_x, cell_z) >= 0;
}

void LevelSystem::reveal_map_section(LevelInstance& level, s32 section) {
    LevelData* data = this->data(level.self);
    if (data == nullptr || section < 0 || section >= 9) return;
    const s32 left = section % 3 * 0x80;
    const s32 top = section >= 3 && section < 6 ? 0x60 : 0;  // from 6 on: the whole height
    const s32 bottom = section < 3 ? 0x60 : 0xC0;
    for (s32 y = top; y < bottom; ++y) {
        for (s32 x = left; x < left + 0x80; ++x) {
            s32 cell_x = 0;
            s32 cell_z = 0;
            if (!map_point_to_cell(x, y, level, cell_x, cell_z)) continue;
            const s32 index = data->cell_index(cell_x, cell_z);
            data->map_cells[static_cast<std::size_t>(index / 8)] |= static_cast<u8>(1 << (index & 7));
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------

void LevelSystem::add_model_parts(Actor& actor, const fmt::StaticModel& model) {
    LevelInstance* level = nullptr;
    if (const Model* used = world_.model(actor.model)) level = world_.level(used->level);
    for (const fmt::StaticPolygon& polygon : model.polygons) {
        if (!polygon.visible || polygon.effect() == 0) continue;
        TaggedObject* object =
            parts_.find(polygon.effect(), polygon.instance, actor.self, level ? level->self : EntityRef{});
        if (object == nullptr) {
            const std::size_t name = static_cast<std::size_t>(polygon.effect()) - 1;
            object =
                &parts_.create(level, &actor, polygon.effect(), polygon.instance,
                               name < model.effect_names.size() ? model.effect_names[name] : std::string{}, {}, -1);
        }
        parts_.add_polygon(*object, polygon, -1, {});
    }
}

// The players' controls are taken away as soon as it is decided that the level ends.
void LevelSystem::lock_controls_when_leaving() {
    const GameState& game = world_.game();
    if (game.frame < 21 || game.next_level == kNextLevelNone || game.seamless_level_change != 0) return;
    for (PlayerState& player : world_.players()) {
        if (player.connected != 0) player.controls_locked = 1;
    }
}

void reset_safe_positions(PlayerState& player, const Actor& actor) {
    for (SafePosition& place : player.safe_positions) place = {};
    player.safe_positions[0].pos = actor.pos;
    player.safe_positions[0].valid = 1;
    player.safe_position_index = 1;
}

void register_level(World& world) {
    LevelSystem& system = world.add_system<LevelSystem>(world);
    world.add_system<CollisionSystem>(world);
    world.on_phase(Phase::Atmosphere, [&system](World&) { system.update_atmosphere(); });
    world.on_phase(Phase::Portals, [&system](World&) {
        system.update_portals();
        system.lock_controls_when_leaving();
        system.deliver_models();
        system.run_plan(Phase::Portals);
    });
    // After the speech of this tick, which is part of the previous phase.
    world.before_phase(Phase::Input, [&system](World&) { system.wait_for_loading(); });
    for (const Phase phase : {Phase::Placements, Phase::Animation, Phase::Effects, Phase::Picture, Phase::LevelChange})
        world.before_phase(phase, [&system, phase](World&) { system.run_plan(phase); });
    world.on_phase(Phase::Placements, [&system](World& w) {
        for (LevelInstance* level = w.level(w.first_level()); level != nullptr; level = w.level(level->next)) {
            if (LevelData* data = system.data(level->self)) system.stream_placements(*level, *data);
        }
    });
    world.on_phase(Phase::Effects, [&system](World& w) {
        const GameState& game = w.game();
        if (game.next_level == kNextLevelNone || game.seamless_level_change != 0) system.update_cells();
    });
    world.on_phase(Phase::Contacts, [](World& w) { collision(w).build_lists(); });
    world.on_phase(Phase::Moved, [](World& w) { collision(w).store_previous_positions(); });
    world.on_phase(Phase::LevelChange, [&system](World&) { system.update_level_change(); });
    world.on_actor_freed([&system](World& w, Actor& actor) {
        system.placement_actor_freed(actor);
        while (TaggedObject* object = w.tagged_object(actor.tagged_objects)) system.parts().destroy(*object);
    });
    world.set_comes_back([&system](World&, const Actor& actor) {
        const PlacementState* placement = system.placement(actor);
        return placement != nullptr && placement->respawn_time != kNeverRespawns;
    });
    actors(world).on_rigid_actor(
        [&system](World&, Actor& actor, const fmt::StaticModel& model) { system.add_model_parts(actor, model); });
    actors(world).set_level_objects(
        [](const World& w, const LevelInstance& level, std::string_view name) -> const fmt::LevelObject* {
            const LevelData* data = w.system<LevelSystem>().data(level.self);
            if (data == nullptr) return nullptr;
            for (const fmt::LevelObject& object : data->geometry->file.objects) {
                if (object.name == name) return &object;
            }
            return nullptr;
        });
    register_level_commands(world);
}

}  // namespace blasto
