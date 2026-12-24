#pragma once

#include "game/level/level_table.h"
#include "game/entity_pool.h"
#include "game/events.h"
#include "game/input.h"
#include "game/random.h"
#include "game/state/actor.h"
#include "game/state/game_state.h"
#include "game/state/group.h"
#include "game/state/level.h"
#include "game/state_io.h"

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <typeindex>
#include <utility>
#include <vector>

namespace blasto {

class ScriptSystem;
class World;

// Where the world reads its files from: the program gives its layered file tree (converted data, mods), a test a map.
// Paths use '/' and start below gamedata: "scripts/matt/module.lua".
struct DataSource {
    std::function<std::optional<std::string>(const std::string& path)> read;
    // Names of the files directly in a directory, sorted.
    std::function<std::vector<std::string>(const std::string& directory)> list;
    // True when the file `read` gives is one of a mod. May be missing: there are none then.
    std::function<bool(const std::string& path)> from_mod{};
};

// The parts of a tick in the order of the original's main loop (docs/NAMES.md, "Main loop"; the step of the original
// is in brackets). A part of the game registers a function for each phase it works in; functions of one phase run in
// the order they were registered in.
enum class Phase : u8 {
    Atmosphere,   // [1, 2] draw distance, background and sky ease to their targets
    Portals,      // [4, 7] neighbour levels are loaded and unloaded
    Input,        // [11, 12] buttons to PlayerState, pad events, view of the camera
    Status,       // [14] menu requests, messages, screen tint, game_time
    Placements,   // [16, 17] enemies, babes and items near the players are created
    Scripts,      // [18] functions registered here run before the scripts
    Animation,    // [21] poses, root motion, bone matrices
    Effects,      // [23] shots, emitters, billboards, heads-up display timers
    Picture,      // [24..26] nothing changes: the original has drawn this frame now, and the view takes its picture
    Contacts,     // [27a] contact bits cleared, collision lists built
    Actors,       // [27b] movement, collision, update routines, removal
    Moved,        // [27c] moved = pos - prev_pos
    LevelChange,  // [38-42] map, save, change of level
    Count,
};

// A part of the game with state of its own (effects, level grid, sounds that play...): the world owns it, stores it and
// hashes it. State that scripts or other parts need belongs to the structures of src/game/state/ instead.
class System {
public:
    virtual ~System() = default;
    virtual void sync(StateIo& io) = 0;
};

// The whole state of one game and the only way to it. No globals: two worlds do not know of each other.
//
// Pointers and references to entities are good until the entity is freed, so within one phase; state keeps an
// EntityRef.
class World {
public:
    // Registers the systems of the game (systems.cpp) and loads the list of script modules; the scripts of the game
    // itself start with start_script().
    explicit World(DataSource data);
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // Runs one frame of the original, 1/30 s.
    void tick(const TickInput& input);
    // What happened in the last tick; emptied when the next one begins.
    const EventQueue& events() const { return events_; }
    // Appends an event of this type; fill in the rest: world.emit(EventType::ShakeCamera).args[0] = 40;
    Event& emit(EventType type) {
        Event& event = events_.emplace_back();
        event.type = type;
        return event;
    }

    GameState& game() { return game_; }
    const GameState& game() const { return game_; }
    // slot: 0 .. kMaxPlayers - 1. A slot without a player has connected == 0 and a null actor.
    PlayerState& player(int slot) { return players_[static_cast<std::size_t>(slot)]; }
    const PlayerState& player(int slot) const { return players_[static_cast<std::size_t>(slot)]; }
    std::span<PlayerState, kMaxPlayers> players() { return players_; }
    std::span<const PlayerState, kMaxPlayers> players() const { return players_; }
    // The slot of the connected player whose actor is nearest to a position; 0 when there is none.
    int nearest_player(const Vec3i& pos) const;
    // The slot whose actor this is, -1 = none.
    int player_slot_of(EntityRef actor) const;
    const TickInput& input() const { return input_; }

    // Null for a null reference, a reference of another kind and an entity that was freed.
    Actor* actor(EntityRef ref) { return actors_.find(ref); }
    std::size_t actor_count() const { return actors_.count(); }
    const Actor* actor(EntityRef ref) const { return actors_.find(ref); }
    // By EntityRef::index() alone, for numbers with no room for a whole reference.
    Actor* actor_at(u32 index) { return actors_.at(index); }
    LevelInstance* level(EntityRef ref) { return levels_.find(ref); }
    const LevelInstance* level(EntityRef ref) const { return levels_.find(ref); }
    Group* group(EntityRef ref) { return groups_.find(ref); }
    const Group* group(EntityRef ref) const { return groups_.find(ref); }
    Model* model(EntityRef ref) { return models_.find(ref); }
    const Model* model(EntityRef ref) const { return models_.find(ref); }
    TaggedObject* tagged_object(EntityRef ref) { return tagged_objects_.find(ref); }
    const TaggedObject* tagged_object(EntityRef ref) const { return tagged_objects_.find(ref); }
    bool exists(EntityRef ref) const;

    // The structure behind a reference, for access by field name; {Count, nullptr} when there is none.
    struct Record {
        StructId type = StructId::Count;
        void* data = nullptr;
        explicit operator bool() const { return data != nullptr; }
    };
    Record record(EntityRef ref);
    // The lists every object that can have scripts begins with; null for models and missing objects.
    struct ScriptLists {
        s32& first_script;
        s32& first_trigger;
        s32& first_message;
    };
    std::optional<ScriptLists> script_lists(EntityRef ref);

    // Creates an actor with the default values of the original and links it as the first child of `parent`, or as the
    // first root actor. The model and the sizes that come from it are up to the caller.  // [8003F728]
    Actor& create_actor(Actor* parent = nullptr);
    // Asks for the removal of an actor and its children: they stay for three more passes of the actors' update and are
    // to be ignored (being_removed). Raises event 2B unless the actor comes back later.  // [8003FBF8, mode 0]
    void remove_actor(Actor& actor);
    // One pass of the removal; true when the actor was freed.  // [8003FBF8, mode 1]
    bool advance_removal(Actor& actor);
    // Called before an actor is freed, for the parts of the game that keep something for it.
    void on_actor_freed(std::function<void(World&, Actor&)> callback) { actor_freed_.push_back(std::move(callback)); }

    // Tells whether an actor that is removed will come back later: then it leaves no trace yet. The level part knows.
    void set_comes_back(std::function<bool(World&, const Actor&)> rule) { comes_back_ = std::move(rule); }

    LevelInstance& create_level(s32 level_id);  // at the end of the list, as the original appends it
    void free_level(LevelInstance& level);
    EntityRef first_level() const { return first_level_; }

    // The group with this name and number, made when it does not exist (`created` tells).  // [8006665C]
    Group& find_or_create_group(Name8 name, s32 number, bool* created = nullptr);
    void join_group(Actor& actor, Group& group);
    void leave_group(Actor& actor);  // [800667A0]
    void free_group(Group& group);

    Model& create_model(Name8 name);
    void free_model(Model& model) { models_.free(model.self); }
    template <class F>
    void each_model(F&& f) const {
        models_.each(f);
    }

    // `actor` null: the polygons belong to the level.
    TaggedObject& create_tagged_object(LevelInstance* level, Actor* actor, s32 tag, s32 id);
    void free_tagged_object(TaggedObject& object);  // [800811A8]
    EntityRef first_tagged_object() const { return first_tagged_object_; }

    Random& random() { return random_; }
    ScriptSystem& scripts() { return *scripts_; }
    const ScriptSystem& scripts() const { return *scripts_; }
    const DataSource& data() const { return data_; }
    const LevelTable& level_table() const { return level_table_; }

    // Registers a function for a phase of the tick.
    void on_phase(Phase phase, std::function<void(World&)> function) {
        phases_[static_cast<std::size_t>(phase)].push_back(std::move(function));
    }
    // The same, before what was registered so far.
    void before_phase(Phase phase, std::function<void(World&)> function) {
        auto& functions = phases_[static_cast<std::size_t>(phase)];
        functions.insert(functions.begin(), std::move(function));
    }
    // Creates a system the world keeps: Effects& effects = world.add_system<Effects>(world);
    template <class T, class... Args>
    T& add_system(Args&&... args) {
        auto system = std::make_unique<T>(std::forward<Args>(args)...);
        T& reference = *system;
        systems_.push_back({typeid(T), std::move(system)});
        return reference;
    }
    template <class T>
    T& system() {
        for (auto& entry : systems_) {
            if (entry.type == typeid(T)) return static_cast<T&>(*entry.system);
        }
        std::abort();  // a system that systems.cpp does not register: a mistake of the program
    }
    template <class T>
    const T& system() const {
        return const_cast<World*>(this)->system<T>();
    }
    // Null when the system is not registered: for parts that can do without it.
    template <class T>
    T* find_system() {
        for (auto& entry : systems_) {
            if (entry.type == typeid(T)) return static_cast<T*>(entry.system.get());
        }
        return nullptr;
    }
    template <class T>
    const T* find_system() const {
        return const_cast<World*>(this)->find_system<T>();
    }

    // The same number after the same inputs, on every machine.
    u64 hash() const;
    // `parts`: where the parts of the data begin, in their order.
    std::vector<u8> save_state(std::vector<StateIo::Part>* parts = nullptr) const;
    // False when the data is damaged or comes from a version with other structures. The world is not usable then:
    // make a new one.
    bool load_state(std::span<const u8> data);

private:
    void sync(StateIo& io);
    void run_phase(Phase phase);
    void run_world();
    void mark_removed(Actor& actor);

    DataSource data_;
    LevelTable level_table_;
    TickInput input_{};
    GameState game_{};
    std::array<PlayerState, kMaxPlayers> players_{};
    EntityPool<Actor, EntityKind::Actor, StructId::Actor> actors_;
    EntityPool<LevelInstance, EntityKind::Level, StructId::LevelInstance> levels_;
    EntityPool<Group, EntityKind::Group, StructId::Group> groups_;
    EntityPool<Model, EntityKind::Model, StructId::Model> models_;
    EntityPool<TaggedObject, EntityKind::TaggedObject, StructId::TaggedObject> tagged_objects_;
    EntityRef first_level_{};
    EntityRef first_tagged_object_{};
    Random random_;
    std::unique_ptr<ScriptSystem> scripts_;

    struct SystemEntry {
        std::type_index type;
        std::unique_ptr<System> system;
    };
    std::vector<SystemEntry> systems_;
    std::array<std::vector<std::function<void(World&)>>, static_cast<std::size_t>(Phase::Count)> phases_;
    std::vector<std::function<void(World&, Actor&)>> actor_freed_;
    std::function<bool(World&, const Actor&)> comes_back_;
    EventQueue events_;
};

// The list of all parts of the game, in systems.cpp: each entry registers its phases, commands and systems.
void register_systems(World& world);

}  // namespace blasto
