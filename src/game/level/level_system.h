#pragma once

#include "game/level/geometry.h"
#include "game/level/load_plan.h"
#include "game/level/parts.h"
#include "game/state_io.h"
#include "game/world.h"

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

// The levels of a world: loading and unloading, the cells around the players, what stands where, the start and the end
// of a level.
namespace blasto {

constexpr s32 kLevelUnreadable = -5;  // LevelSystem::finished()
constexpr s32 kNeverRespawns = 0x7FFFFFFF;

enum class PlacementKind : u8 {
    Enemy = 1,  // counts for "all enemies are gone"
    Babe = 2,   // a babe with a number
    Powerup = 3,
    Other = 4,  // moving objects of the level, traps, air bubbles
};

// Something that stands in a level: an entry of its placement file or one of its moving objects.
struct PlacementState {
    Name8 model{};
    Name8 script{};
    PlacementKind kind = PlacementKind::Enemy;
    u8 removed = 0;  // taken out of the list for good; the number stays free
    u8 is_level_object = 0;
    u8 live_count = 0;  // actors made from it that still exist
    u16 activation_distance = 0;
    s32 respawn_time = 0;  // game_time from which it may appear again
    EntityRef actor{};
    std::array<s32, fmt::kPlacementParameters> parameters{};  // 0 = not given. x, y, z in world coordinates

    s32 parameter(s32 number) const {
        return number >= 0 && number < static_cast<s32>(parameters.size())
                   ? parameters[static_cast<std::size_t>(number)]
                   : 0;
    }
    Vec3i pos() const { return {parameters[0], parameters[1], parameters[2]}; }
    // Of the babes that count: the number in GameState::babe_states, 0 = none.
    s32 babe_number() const;
    void sync(StateIo& io);
    void clear_parameters() { parameters = {}; }  // [80057FB4]
};

// A cell around a player. Only these exist for the collision, and only their tagged objects run.
struct LoadedCell {
    // As TriangleLists::triangles of the file, with the changes scripts made to flags and vertices.
    std::vector<CollisionTriangle> triangles;
    // false: only its water is there yet; never without a load plan.
    bool solid = true;
};

// What belongs to a LevelInstance besides its fields.
struct LevelData {
    EntityRef level{};
    std::shared_ptr<const LevelGeometry> geometry;
    std::shared_ptr<const fmt::LevelPlacement> file;  // null for a part between two levels
    bool of_mod = false;                              // the level or its placements: see provide_script
    std::vector<std::unique_ptr<LoadedCell>> cells;   // columns * rows, null = not loaded
    std::vector<PlacementState> placements;           // Actor::placement - 1 is the index
    // World coordinates from here on.
    // By the id in the file, x and z 0 = none: 0..49 is where the levels of a line in LEVELS.LK meet, the same id + 100
    // the place whose distance decides about loading and unloading the other one.
    std::array<Vec3i, 150> link_points{};
    std::vector<Vec3i> marks;
    std::vector<fmt::Waypoint> waypoints;  // 256, or none
    std::array<fmt::StartPoint, 3> starts{};
    std::vector<u8> map_cells;  // one bit for each cell the player has seen: x + z * columns

    s32 columns() const { return geometry->file.columns; }
    s32 rows() const { return geometry->file.rows; }
    // -1 outside of the grid.
    s32 cell_index(s32 x, s32 z) const {
        return x < 0 || z < 0 || x >= columns() || z >= rows() ? -1 : z * columns() + x;
    }
    bool cell_is_empty(s32 x, s32 z) const {  // [8006888C]
        const s32 index = cell_index(x, z);
        return index < 0 || geometry->cells[static_cast<std::size_t>(index)].triangles.empty();
    }
    LoadedCell* cell(s32 x, s32 z) const {
        const s32 index = cell_index(x, z);
        return index < 0 ? nullptr : cells[static_cast<std::size_t>(index)].get();
    }
};

// What the original remembers of the levels 0..31 while they are not loaded; part of a saved game.
struct SavedLevel {
    s32 placement_count = 0;  // 0 = never left
    std::array<u8, 512> flags{};
    std::vector<u8> killed;  // by placement, from the last to the first
    std::vector<u8> map_cells;

    void sync(StateIo& io);
};

// What the scripts note about the course of the whole game.
struct StoryState {
    s32 hints_given = 0;     // [800100BC] one bit for each hint that is said only once
    s32 epod_seen = 0;       // [800100B6]
    s32 save_requested = 0;  // [800CCFCC] the player touched a save point: the program saves after this tick

    void sync(StateIo& io);
};

// Sounds and music a level asks for when it is loaded; "" = nothing to load.
struct LevelAudio {
    std::string_view sounds;
    std::string_view music;
    bool start_music = false;
};

class LevelSystem : public System {
public:
    explicit LevelSystem(World& world);
    void sync(StateIo& io) override;

    GeometryCache& files() { return files_; }
    Parts& parts() { return parts_; }
    const Parts& parts() const { return parts_; }
    // Null when the reference is no loaded level.
    LevelData* data(EntityRef level);
    const LevelData* data(EntityRef level) const { return const_cast<LevelSystem*>(this)->data(level); }
    const LevelData* data_of(s32 level_id) const;  // null when it is not loaded
    LevelInstance* find_level(std::string_view name);  // [8003A460] a loaded one
    // Is the position inside the bounds of the level plus a margin of 5000?  // [80042DC8]
    bool contains(const LevelInstance& level, const Vec3i& pos) const;

    // --- Course of the game ---
    // Loads a level and places the players at one of its start points. The program calls it once for the first level;
    // after that GameState::next_level does it.  // [80038E14, part B]
    void begin_level(s32 level_id, s32 start = 0);
    // For the other parts of the game. The numbers are those of the lists in docs/NAMES.md.
    enum class Moment {
        NewGame,  // once, before the first level: creates the players [80038ADC]
        Clear,    // the level exists, but nothing of it is loaded [B 6..8]
        Loaded,   // the level is there, the players stand at the start [B 11..15]
        Leave,    // the level was left; its actors are gone [D]
        Count
    };
    void on_moment(Moment moment, std::function<void(World&)> callback) {
        moments_[static_cast<std::size_t>(moment)].push_back(std::move(callback));
    }
    void on_audio(std::function<void(World&, const LevelInstance&, const LevelAudio&)> callback) {
        audio_ = std::move(callback);
    }
    // 0 the game runs, else GameState::next_level that ended it, kNextLevelMenu or kNextLevelWon, or kLevelUnreadable.
    s32 finished() const { return finished_; }

    // --- Levels ---
    // Adds a level and makes it ready. entry: line of LEVELS.LK where it touches the first level, -1 = none.
    // [8003AA70, 80067FC4]
    LevelInstance* load_level(s32 level_id, s32 entry = -1);
    void finish_loading(LevelInstance& level, s32 entry, bool first);
    // The first call starts it, a call 10 frames later ends it.  // [8003A018]
    void unload_level(LevelInstance& level);
    void set_players_to(const Vec3i& pos, s32 yaw);
    // The cells around the players come and go by themselves.
    void load_cell(LevelInstance& level, LevelData& data, s32 x, s32 z);  // [8006A110]
    void make_cell_parts(LevelInstance& level, LevelData& data, s32 x, s32 z);
    void unload_cell(LevelData& data, s32 x, s32 z);  // [80069CD8]

    // --- Placements ---
    PlacementState* placement(const Actor& actor);
    // GameState::game_time from which the thing the actor stands for may appear again; kNeverRespawns.
    void set_respawn_time(Actor& actor, s32 time);
    // [80055CFC] frames < 0: never.
    void remove_with_respawn(Actor& actor, s32 frames);
    // Raises the event model_loaded on the object: at once for a model in use, else before the scripts of the next
    // tick. The scripts count on the pause that the disc made: a new actor knows its distances only then. [800576DC]
    void request_model(EntityRef object, std::string_view name);
    // Asks for a model. false: it was not in use before and is there from the next tick on.
    bool model_is_ready(std::string_view name);
    // Models and cells come when the plan says, not at once: for comparisons with the original (load_plan.h). Not part
    // of a stored state; to be given before the first level begins.
    void follow(LoadPlan plan);
    struct Objectives {
        s16 babes_saved = 0, babes_remaining = 0, enemies_killed = 0, enemies_remaining = 0;
    };
    Objectives objectives() const;  // [80056410] of the levels that are played
    void count_objectives();        // the same into the game's counters

    // --- Places ---
    // By its number, 0..255; of the first level when `level` is null. Null when it has no waypoints.  // [80055978]
    const fmt::Waypoint* waypoint(EntityRef level, s32 number) const;
    // The surface of the water in the cell under a point, 0xFFFFFF = there is none.  // [8006F2F4]
    s32 water_height(s32 x, s32 z) const;

    // --- State of levels that are not loaded ---
    std::array<SavedLevel, 32>& saved_levels() { return saved_; }
    void store_level(const LevelInstance& level);  // [800A5778]
    StoryState& story() { return story_; }
    const StoryState& story() const { return story_; }

    // --- Map ---
    // The cell under a point of the map (512 x 240, below 3 x 2 sections). false: outside.  // [800927F8]
    bool map_point_to_cell(s32 x, s32 y, const LevelInstance& level, s32& cell_x, s32& cell_z);
    void reveal_map_section(LevelInstance& level, s32 section);  // [80092B98]

private:
    friend void register_level(World& world);

    // A player who was set back waits for what is loaded and for the last words.
    void wait_for_loading();
    void update_atmosphere();                                           // [8003A5F0]
    void apply_start_info(const LevelInstance& level);                  // [8003A4E0]
    void update_portals();                                              // [8003AE68]
    void update_cells();                                                // [8006ADDC, 8006B390, parts of 8006B7A0]
    void add_model_parts(Actor& actor, const fmt::StaticModel& model);  // [part of 8003F728]
    void mark_seen_cells(const LevelInstance& level, LevelData& data);
    void place_level(LevelInstance& level, s32 entry);                                        // [8006788C]
    void apply_placement_file(LevelInstance& level, LevelData& data);                         // [80056738]
    void add_placement(LevelInstance& level, LevelData& data, const fmt::Placement& source);  // [80055E20]
    void add_level_objects(LevelInstance& level, LevelData& data);                            // [80055234]
    void stream_placements(LevelInstance& level, LevelData& data);                            // [80058024]
    bool wants_to_appear(const LevelInstance& level, const LevelData& data, std::size_t index);
    bool box_below_is_missing(const LevelData& data, std::size_t index) const;                   // [80055698]
    void set_activation_distance(PlacementState& placement);                                     // [80053E98]
    void try_spawn(LevelInstance& level, LevelData& data, std::size_t index);                    // [80054390]
    void spawn(LevelInstance& level, PlacementState& placement, std::size_t index, bool rigid);  // [80053F34]
    void remove_placements(LevelInstance& level, LevelData& data);                               // [800578C8]
    void placement_actor_freed(Actor& actor);                                                    // [800539B8]
    void remove_everything();                                                                    // [80039E48]
    void update_level_change();  // [80038A18] and part C 41, 42, D
    void start_game();           // [part of 80038ADC]
    void create_default_player();
    void enter_level();   // part B: GameState::next_level becomes the level that is played
    void finish_level();  // part D
    void deliver_models();
    void run_plan(Phase phase);
    void lock_controls_when_leaving();
    void run_moment(Moment moment);
    s32 asset_kind(std::string_view name);  // [80054B18] 0 with bones, 1 rigid, -1 unknown

    World& world_;
    GeometryCache files_;
    Parts parts_;
    std::vector<LevelData> levels_;
    std::array<SavedLevel, 32> saved_{};
    StoryState story_;
    std::vector<Name8> loading_;      // models that were asked for in this tick
    std::vector<EntityRef> arrived_;  // actors whose scripts wait for one of them
    struct Plan {
        LoadPlan load;
        std::size_t next = 0;
        s32 tick = 0;
        std::vector<Name8> usable;
        std::vector<Name8> made;  // in the original's memory
        std::vector<std::pair<EntityRef, Name8>> asked;
        std::pair<s32, Name8> answered;             // tick and model of an answer that came before the question
        std::vector<std::pair<s32, s32>> arriving;  // level, entry
    };
    std::unique_ptr<Plan> plan_;
    s32 next_serial_ = 0;
    s32 last_unload_frame_ = 0;  // [800CDD2C]
    s32 exit_frames_ = 0;        // counts to 18 while a level is left
    s32 start_index_ = 0;        // [800CCE88]
    s32 finished_ = 0;
    s32 started_ = 0;
    std::array<std::vector<std::function<void(World&)>>, static_cast<std::size_t>(Moment::Count)> moments_;
    std::function<void(World&, const LevelInstance&, const LevelAudio&)> audio_;
};

inline LevelSystem& levels(World& world) { return world.system<LevelSystem>(); }

// Phases, commands and systems of the level part.
void register_level(World& world);
void register_level_commands(World& world);

// Fills the ring of safe positions with the place the player stands on.  // [80040CE8]
void reset_safe_positions(PlayerState& player, const Actor& actor);

}  // namespace blasto
