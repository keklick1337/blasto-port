#include "game/player/player_system.h"

#include "game/actors/actors.h"
#include "game/actors/anim.h"
#include "game/camera/camera.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/player_controller.h"
#include "game/player/player_links.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iterator>
#include <type_traits>

namespace blasto {
namespace {

constexpr s32 kFrameWithFloor = 5;  // the cells of a level are read from its third frame on
constexpr s32 kFirstFrameWithInput = 20;
constexpr std::string_view kPlayerModel = "BLASTO";
constexpr s32 kGalleryLevel = 3;  // BABES
constexpr s16 kFirstLives = 5;

// Every slot with an actor and a camera.
template <class F>
void each_player(World& world, F&& f) {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& state = world.player(slot);
        if (state.connected != 0 && world.actor(state.actor) != nullptr && world.actor(state.camera) != nullptr)
            f(slot);
    }
}

void read_input(World& world) {
    GameState& game = world.game();
    if (const TickInput& input = world.input(); (input.join | input.leave) != 0) {
        auto& players = world.system<PlayerSystem>();
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            if ((input.leave >> slot & 1) != 0) players.leave(slot);
            if ((input.join >> slot & 1) != 0) players.join(slot);
        }
    }
    // The level is being left: nobody moves any more.
    if (game.frame > kFirstFrameWithInput && game.next_level != kNextLevelNone && game.seamless_level_change == 0) {
        for (PlayerState& player : world.players()) player.controls_locked = 1;
    }
    if (game.frame < kFirstFrameWithInput) return;
    each_player(world, [&](int slot) {
        PlayerController player(world, slot);
        player.read_buttons(world.input().players[static_cast<std::size_t>(slot)]);
        player.raise_button_events();
    });
}

// While everything waits for a player who was set back, his camera hurries behind him.  // [8006B7A0]
void hurry_cameras(World& world) {
    const GameState& game = world.game();
    if (game.reloading == 0 || (game.next_level != kNextLevelNone && game.seamless_level_change == 0)) return;
    each_player(world, [&](int slot) {
        PlayerState& state = world.player(slot);
        Actor* camera = world.actor(state.camera);
        if (camera == nullptr) return;
        const s32 locked = std::exchange(state.controls_locked, 0);
        camera->script_short_a = static_cast<s16>(CameraMode::Follow);
        for (int i = 0; i < 10; ++i) update_camera(world, slot);
        state.controls_locked = locked;
    });
}

// Until the picture is shown the camera begins every frame above and behind the player.  // [8006B7A0]
void place_first_views(World& world) {
    if (world.game().frame >= kFirstFrameWithInput) return;
    const LevelInstance* level = world.level(world.first_level());
    const Vec3i offset = level != nullptr ? level->offset : Vec3i{};
    each_player(world, [&](int slot) {
        PlayerState& state = world.player(slot);
        const Vec3i& pos = world.actor(state.actor)->pos;
        state.camera_pos = {pos.x + offset.x, pos.y + offset.y - 900, pos.z + offset.z - 1500};
    });
}

}  // namespace

s32* PlayerBody::find(std::string_view name) {
#define BL_BODY(address, type, field, meaning) \
    if constexpr (std::is_same_v<type, s32>) { \
        if (name == #field) return reinterpret_cast<s32*>(&this->field); \
    }
#include "game/player/body_fields.def"
    return nullptr;
}

PlayerSystem::PlayerSystem(World& world) : world_(world), links_(make_player_links(world)) {
    // The movement writes some of the players' variables. A stored state brings players nobody creates here.
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerBody& own = body(slot);
        collision(world_).links(slot) = {&own.wanted_yaw,      &own.view_yaw, &own.hazard,
                                         &own.quicksand_depth, &own.death,    &own.in_air};
    }
    for (PlayerBody& body : bodies_) {
        body.previous_movement_mode = -1;
        body.lost_ledge_anim = -1;
        body.respawn_height = kNoRespawnHeight;
    }
}

PlayerSystem::~PlayerSystem() = default;

void PlayerSystem::set_links(std::unique_ptr<PlayerLinks> links) { links_ = std::move(links); }

void PlayerSystem::create_player(int slot) {
    PlayerState& state = world_.player(slot);
    state.connected = 1;
    // The camera first: the list of all actors begins with the newest, and the player is updated before his camera.
    Actor& camera = actors(world_).create("");
    camera.update_kind = static_cast<s32>(ActorUpdate::Camera);
    state.camera = camera.self;
    // Among the babes he is only the place the camera looks at, as in BABES.EXE.
    const bool gallery = world_.game().next_level == kGalleryLevel;
    Actor& player = actors(world_).create(gallery ? "" : kPlayerModel);
    player.collision_kind = 1;
    player.update_kind = static_cast<s32>(gallery ? ActorUpdate::None : ActorUpdate::Player);
    player.hidden = gallery ? 1 : 0;
    state.actor = player.self;
    anim_sets_reset(world_, slot);
    world_.scripts().start(player.self, gallery ? "BABVIEW" : "TESTPAT", "OBJ");
}

bool PlayerSystem::join(int slot) {
    if (slot < 0 || slot >= kMaxPlayers || world_.player(slot).connected != 0) return false;
    int host = -1;
    each_player(world_, [&](int other) {
        if (host < 0 || (body(host).death != 0 && body(other).death == 0)) host = other;
    });
    if (host < 0) return false;
    PlayerState& state = world_.player(slot);
    state = {};
    body(slot) = {};
    body(slot).previous_movement_mode = -1;
    body(slot).lost_ledge_anim = -1;
    body(slot).respawn_height = kNoRespawnHeight;
    create_player(slot);

    const PlayerState& other = world_.player(host);
    const Actor& beside = *world_.actor(other.actor);
    Actor& player = *world_.actor(state.actor);
    // What the scripts of the game and of the level set for whoever plays.
    state.view_scale = other.view_scale;
    state.projection_distance = other.projection_distance;
    state.edge_guard_mode = other.edge_guard_mode;
    state.edge_guard_disabled = other.edge_guard_disabled;
    state.camera_above_water = other.camera_above_water;
    state.level = other.level;
    state.lives = kFirstLives;
    player.level = beside.level;
    const bool flies = beside.jetpack && static_cast<MovementMode>(other.movement_mode) == MovementMode::Jetpack;
    Vec3i pos = beside.pos;
    if (body(host).death != 0) {  // where he fell is no place to be
        constexpr int kPlaces = static_cast<int>(std::extent_v<decltype(PlayerState::safe_positions)>);
        const SafePosition& safe = other.safe_positions[(other.safe_position_index + kPlaces - 1) % kPlaces];
        if (safe.valid != 0) pos = safe.pos;
    }
    player.rot = beside.rot;
    body(slot).wanted_yaw = body(slot).view_yaw = body(host).wanted_yaw;
    player.pos = player.prev_pos = flies ? pos : place_beside(player, pos, slot);

    body(slot).fall_start_y = player.pos.y;
    world_.scripts().start(player.self, "surface", "OBJ");
    if (flies) world_.scripts().start(player.self, "jetpac", "OBJ");
    PlayerController controller(world_, slot);
    controller.reset_safe_positions();
    links_->reset_weapons(player);
    reset_camera_offsets(world_, slot);
    reset_camera_speeds(world_, slot);
    state.camera_pos = other.camera_pos;
    return true;
}

bool PlayerSystem::leave(int slot) {
    if (slot < 0 || slot >= kMaxPlayers || world_.player(slot).connected == 0) return false;
    if (std::ranges::count_if(world_.players(), [](const PlayerState& p) { return p.connected != 0; }) < 2)
        return false;
    PlayerState& state = world_.player(slot);
    for (const EntityRef ref : {state.actor, state.camera}) {
        Actor* actor = world_.actor(ref);
        if (actor == nullptr) continue;
        actor->update_kind = static_cast<s32>(ActorUpdate::None);
        actor->hidden = 1;
        world_.remove_actor(*actor);
    }
    state = {};
    return true;
}

void PlayerSystem::fetch_from(EntityRef level) {
    int ahead = -1;
    each_player(world_, [&](int slot) {
        if (world_.player(slot).level && world_.player(slot).level != level && (ahead < 0 || body(slot).death == 0))
            ahead = slot;
    });
    if (ahead < 0) return;
    const Vec3i pos = world_.actor(world_.player(ahead).actor)->pos;
    each_player(world_, [&](int slot) {
        PlayerState& state = world_.player(slot);
        Actor& player = *world_.actor(state.actor);
        if (state.level && state.level != level) return;  // null: he swims since the level began
        player.pos = player.prev_pos = place_beside(player, pos, slot);
        player.vel = {};
        player.floor_found = 0;
        state.level = world_.player(ahead).level;
        body(slot).fall_start_y = player.pos.y;
        PlayerController(world_, slot).reset_safe_positions();
        world_.actor(state.camera)->pos = world_.actor(world_.player(ahead).camera)->pos;
    });
}

// A level begins with everybody in one place: they go a step apart once there is a floor to stand on.
void PlayerSystem::spread() {
    if (world_.game().frame != kFrameWithFloor) return;
    const Actor* first = nullptr;
    each_player(world_, [&](int slot) {
        Actor& player = *world_.actor(world_.player(slot).actor);
        if (first == nullptr) {
            first = &player;
            return;
        }
        player.pos = player.prev_pos = place_beside(player, first->pos, slot);
        PlayerController(world_, slot).reset_safe_positions();
    });
}

// A place near `pos` with the same floor and nothing between; `pos` itself when there is none.
Vec3i PlayerSystem::place_beside(const Actor& player, const Vec3i& pos, int slot) {
    constexpr s32 kStep = 450, kDeep = 20000, kEven = 200;
    CollisionSystem& level = collision(world_);
    const auto floor_under = [&](const Vec3i& from) {
        Vec3i down{0, kDeep, 0};
        return level.sight(from, down, &player) ? down.y : kDeep;
    };
    const s32 floor = floor_under(pos);
    if (floor == kDeep) return pos;
    static constexpr std::array<Vec3i, 8> kSides{{{kStep, 0, 0},
                                                  {-kStep, 0, 0},
                                                  {0, 0, kStep},
                                                  {0, 0, -kStep},
                                                  {kStep, 0, kStep},
                                                  {-kStep, 0, -kStep},
                                                  {kStep, 0, -kStep},
                                                  {-kStep, 0, kStep}}};
    int free = 0;
    for (const Vec3i& side : kSides) {
        Vec3i way = side;
        const Vec3i there{pos.x + side.x, pos.y, pos.z + side.z};
        if (level.sight(pos, way, &player) || std::abs(floor_under(there) - floor) > kEven) continue;
        if (++free == slot || (slot == 0 && free == 1)) return there;
    }
    return pos;
}

void PlayerSystem::begin_level() {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState& state = world_.player(slot);
        Actor* player = world_.actor(state.actor);
        if (player == nullptr) continue;
        body(slot).previous_movement_mode = -1;
        state.movement_mode = static_cast<s32>(MovementMode::Ground);
        player->mount = {};
        reset_camera_offsets(world_, slot);
        world_.scripts().start(player->self, "surface", "OBJ");
    }
}

void PlayerSystem::place_at_start() {
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        Actor* player = world_.actor(world_.player(slot).actor);
        if (player == nullptr) continue;
        player->vel = {};
        player->hidden = 0;
        player->water_y = kNoWater;
        reset_camera_offsets(world_, slot);
        reset_camera_speeds(world_, slot);
    }
}

void PlayerSystem::sync(StateIo& io) {
    for (PlayerBody& body : bodies_) {
#define BL_BODY(address, type, name, meaning) io.sync(body.name);
#include "game/player/body_fields.def"
        io.sync(body.used_level);
        for (s32* value : {&body.view_active, &body.view_yaw, &body.view_pitch, &body.view_exact_aim,
                           &body.view_turned_yaw, &body.view_aim_frames, &body.view_jump_frames, &body.camera_view,
                           &body.camera_view_pitch, &body.camera_turned_yaw})
            io.sync(*value);
    }
}

void register_player_commands(World& world);

void register_player(World& world) {
    auto& players = world.add_system<PlayerSystem>(world);
    LevelSystem& level = levels(world);
    level.on_moment(LevelSystem::Moment::NewGame, [&players](World& w) {
        if (w.player(0).connected == 0) players.create_player(0);
    });
    level.on_moment(LevelSystem::Moment::Clear, [&players](World&) { players.begin_level(); });
    level.on_moment(LevelSystem::Moment::Loaded, [&players](World&) { players.place_at_start(); });
    world.on_phase(Phase::Input, read_input);
    world.on_phase(Phase::Picture, hurry_cameras);
    world.on_phase(Phase::Picture, [&players](World&) { players.spread(); });
    world.on_phase(Phase::Picture, place_first_views);
    world.on_phase(Phase::Actors, update_actors);
    register_player_commands(world);
}

}  // namespace blasto
