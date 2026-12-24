#include "game/world.h"

#include "game/script/script_system.h"

#include <limits>

namespace blasto {
namespace {

constexpr u32 kStateMagic = id4("BLWS");

// Changes when a structure of src/game/state/ does: a stored state fits only the same structures. The systems have
// structures of their own that nothing lists: count this up when one of them changes.
constexpr u32 kSystemsRevision = 2;

u64 layout_hash() {
    u64 hash = 0xCBF29CE484222325ull;
    StateIo io = StateIo::hashing(hash);
    u32 revision = kSystemsRevision;
    io.sync(revision);
    for (const FieldInfo& field : fields()) {
        std::string name(field.name);
        u8 owner = static_cast<u8>(field.owner);
        u8 type = static_cast<u8>(field.type);
        io.sync(name);
        io.sync(owner);
        io.sync(type);
    }
    return hash;
}

}  // namespace

World::World(DataSource data)
    : data_(std::move(data)), level_table_(data_), scripts_(std::make_unique<ScriptSystem>(*this)) {
    game_.self = EntityRef::make(EntityKind::Game, 0, 0);
    register_systems(*this);
    scripts_->load_library();
}

World::~World() = default;

void World::tick(const TickInput& input) {
    input_ = input;
    events_.clear();
    // The map of the original has a loop of its own, inside of the last phase: meanwhile the world is not even drawn.
    const bool map_shown = game_.map_level != 0 && game_.paused != 0;
    if (!map_shown) run_phase(Phase::Atmosphere);
    run_phase(Phase::Portals);
    run_phase(Phase::Input);
    run_phase(Phase::Status);
    if (!map_shown) run_world();
    run_phase(Phase::LevelChange);
    if (!map_shown) ++game_.frame;
}

void World::run_world() {
    run_phase(Phase::Placements);
    run_phase(Phase::Scripts);
    if (game_.paused == 0 && game_.reloading == 0) scripts_->run();
    if (game_.reloading == 0) {
        run_phase(Phase::Animation);
        run_phase(Phase::Effects);
    }
    run_phase(Phase::Picture);
    if (game_.paused == 0 && game_.reloading == 0) {
        run_phase(Phase::Contacts);
        run_phase(Phase::Actors);
        run_phase(Phase::Moved);
    }
}

void World::run_phase(Phase phase) {
    for (const auto& function : phases_[static_cast<std::size_t>(phase)]) function(*this);
}

int World::nearest_player(const Vec3i& pos) const {
    int best = -1;
    s64 best_distance = std::numeric_limits<s64>::max();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const PlayerState& state = player(slot);
        if (state.connected == 0) continue;
        const Actor* body = actor(state.actor);
        if (body == nullptr) {
            if (best < 0) best = slot;
            continue;
        }
        const s64 x = static_cast<s64>(body->pos.x) - pos.x;
        const s64 y = static_cast<s64>(body->pos.y) - pos.y;
        const s64 z = static_cast<s64>(body->pos.z) - pos.z;
        const s64 distance = x * x / 4 + y * y / 4 + z * z / 4;  // the quarter keeps the sum inside 64 bits
        if (distance < best_distance) {
            best = slot;
            best_distance = distance;
        }
    }
    return best < 0 ? 0 : best;
}

int World::player_slot_of(EntityRef ref) const {
    if (!ref) return -1;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (player(slot).connected != 0 && player(slot).actor == ref) return slot;
    }
    return -1;
}

bool World::exists(EntityRef ref) const { return static_cast<bool>(const_cast<World*>(this)->record(ref)); }

World::Record World::record(EntityRef ref) {
    switch (ref.kind()) {
        case EntityKind::Actor:
            return {StructId::Actor, actor(ref)};
        case EntityKind::Game:
            return {StructId::GameState, ref == game_.self ? &game_ : nullptr};
        case EntityKind::Level:
            return {StructId::LevelInstance, level(ref)};
        case EntityKind::Group:
            return {StructId::Group, group(ref)};
        case EntityKind::Model:
            return {StructId::Model, model(ref)};
        case EntityKind::TaggedObject:
            return {StructId::TaggedObject, tagged_object(ref)};
        case EntityKind::None:
            break;
    }
    return {};
}

std::optional<World::ScriptLists> World::script_lists(EntityRef ref) {
    const auto lists = [](auto* object) -> std::optional<ScriptLists> {
        if (object == nullptr) return std::nullopt;
        return ScriptLists{object->first_script, object->first_trigger, object->first_message};
    };
    switch (ref.kind()) {
        case EntityKind::Actor:
            return lists(actor(ref));
        case EntityKind::Game:
            return lists(ref == game_.self ? &game_ : nullptr);
        case EntityKind::Level:
            return lists(level(ref));
        case EntityKind::Group:
            return lists(group(ref));
        case EntityKind::TaggedObject:
            return lists(tagged_object(ref));
        default:
            return std::nullopt;
    }
}

// [8003F728]
Actor& World::create_actor(Actor* parent) {
    Actor& actor = actors_.create();
    actor.character_id = -1;
    actor.draw_depth_offset = players_[0].actor && parent == nullptr ? 0x118 : 0;
    actor.new_flags = 3;
    actor.home_pos.y = 1234567890;
    actor.scale = {0x1000, 0x1000, 0x1000};
    actor.light_color[0] = actor.light_color[1] = actor.light_color[2] = 0x80;
    actor.light_dir.z = 0x7D00;
    actor.step_surface = -1;

    EntityRef& first = parent != nullptr ? parent->first_child : game_.root_actors;
    actor.next_sibling = first;
    if (Actor* next = this->actor(first)) next->prev_sibling = actor.self;
    first = actor.self;
    if (parent != nullptr) actor.parent = parent->self;

    actor.next_actor = game_.all_actors;
    if (Actor* next = this->actor(game_.all_actors)) next->prev_actor = actor.self;
    game_.all_actors = actor.self;
    return actor;
}

void World::mark_removed(Actor& actor) {
    actor.being_removed = 1;
    if (comes_back_ && comes_back_(*this, actor)) return;
    scripts_->raise_event(actor.self, 0x2B);
    if (actor.removed_flag > 0) {
        if (LevelInstance* level = this->level(actor.level)) level->flags[actor.removed_flag & 0x1FF] = 1;
    }
}

// [8003FBF8] with mode 0; mode 2, for the children, takes their siblings along.
void World::remove_actor(Actor& actor) {
    mark_removed(actor);
    // The order of the original: a child, its younger siblings, then the children of the child.
    const auto with_siblings = [this](auto&& recurse, Actor* first) -> void {
        if (first == nullptr) return;
        const EntityRef next = first->next_sibling;
        const EntityRef child = first->first_child;
        mark_removed(*first);
        recurse(recurse, this->actor(next));
        recurse(recurse, this->actor(child));
    };
    with_siblings(with_siblings, this->actor(actor.first_child));
}

// [8003FBF8] with mode 1
bool World::advance_removal(Actor& actor) {
    if (actor.removal_counter++ < 2) return false;
    for (const auto& callback : actor_freed_) callback(*this, actor);
    scripts_->remove_object(actor.self);
    leave_group(actor);
    if (Model* model = this->model(actor.model)) {
        model->last_used_time = game_.game_time;
        --model->use_count;
    }
    while (TaggedObject* object = tagged_object(actor.tagged_objects)) free_tagged_object(*object);

    Actor* next = this->actor(actor.next_sibling);
    Actor* prev = this->actor(actor.prev_sibling);
    if (next != nullptr) next->prev_sibling = actor.prev_sibling;
    if (prev != nullptr) {
        prev->next_sibling = actor.next_sibling;
    } else if (Actor* parent = this->actor(actor.parent)) {
        parent->first_child = actor.next_sibling;
    } else if (game_.root_actors == actor.self) {
        game_.root_actors = actor.next_sibling;
    }
    // The original leaves the children with a dangling parent; they are being removed as well, one pass later or
    // earlier.
    for (Actor* child = this->actor(actor.first_child); child != nullptr; child = this->actor(child->next_sibling)) {
        child->parent = {};
    }

    next = this->actor(actor.next_actor);
    prev = this->actor(actor.prev_actor);
    if (next != nullptr) next->prev_actor = actor.prev_actor;
    if (prev != nullptr) {
        prev->next_actor = actor.next_actor;
    } else {
        game_.all_actors = actor.next_actor;
    }
    actors_.free(actor.self);
    return true;
}

// The list part of level_create  // [8003AA70]
LevelInstance& World::create_level(s32 level_id) {
    LevelInstance& level = levels_.create();
    level.level_id = level_id;
    level.unload_frame = -1;
    level.enemy_scan = -2;
    level.enemy_count = -2;
    level.load_frame = game_.frame;
    level.visible = 1;
    LevelInstance* last = this->level(first_level_);
    if (last == nullptr) {
        first_level_ = level.self;
        return level;
    }
    while (LevelInstance* next = this->level(last->next)) last = next;
    last->next = level.self;
    level.prev = last->self;
    return level;
}

void World::free_level(LevelInstance& level) {
    scripts_->remove_object(level.self);
    LevelInstance* next = this->level(level.next);
    LevelInstance* prev = this->level(level.prev);
    if (next != nullptr) next->prev = level.prev;
    if (prev != nullptr) {
        prev->next = level.next;
    } else {
        first_level_ = level.next;
    }
    levels_.free(level.self);
}

Group& World::find_or_create_group(Name8 name, s32 number, bool* created) {
    if (created != nullptr) *created = false;
    for (Group* group = this->group(game_.groups); group != nullptr; group = this->group(group->next)) {
        if (group->number == number && group->name == name) return *group;
    }
    if (created != nullptr) *created = true;
    Group& group = groups_.create();
    group.name = name;
    group.number = number;
    group.next = game_.groups;
    if (Group* next = this->group(group.next)) next->prev = group.self;
    game_.groups = group.self;
    return group;
}

void World::join_group(Actor& actor, Group& group) {
    actor.group = group.self;
    actor.next_in_group = group.first_member;
    actor.prev_in_group = {};
    if (Actor* next = this->actor(group.first_member)) next->prev_in_group = actor.self;
    group.first_member = actor.self;
}

// [800667A0]
void World::leave_group(Actor& actor) {
    Group* group = this->group(actor.group);
    if (group == nullptr) return;
    Actor* next = this->actor(actor.next_in_group);
    Actor* prev = this->actor(actor.prev_in_group);
    if (next != nullptr) next->prev_in_group = actor.prev_in_group;
    if (prev != nullptr) {
        prev->next_in_group = actor.next_in_group;
    } else {
        group->first_member = actor.next_in_group;
    }
    // The original leaves the two links as they are; nothing reads them without a group.
    actor.group = {};
    actor.next_in_group = {};
    actor.prev_in_group = {};
    if (!group->first_member) free_group(*group);
}

// [8006659C]
void World::free_group(Group& group) {
    if (group.persistent != 0) {
        scripts_->raise_event(group.self, 2);
        return;
    }
    scripts_->remove_object(group.self);
    Group* next = this->group(group.next);
    Group* prev = this->group(group.prev);
    if (next != nullptr) next->prev = group.prev;
    if (prev != nullptr) {
        prev->next = group.next;
    } else {
        game_.groups = group.next;
    }
    groups_.free(group.self);
}

Model& World::create_model(Name8 name) {
    Model& model = models_.create();
    model.name = name;
    return model;
}

// [80080DD0] without the script that the caller starts by the tag's name
TaggedObject& World::create_tagged_object(LevelInstance* level, Actor* actor, s32 tag, s32 id) {
    TaggedObject& object = tagged_objects_.create();
    object.tag = tag;
    object.id = id;
    object.active = 1;
    object.cell = -1;
    if (level != nullptr) object.level = level->self;
    object.next = first_tagged_object_;
    if (TaggedObject* next = tagged_object(object.next)) next->prev = object.self;
    first_tagged_object_ = object.self;
    if (actor != nullptr) {
        object.actor = actor->self;
        object.next_of_owner = actor->tagged_objects;
        if (TaggedObject* next = tagged_object(object.next_of_owner)) next->prev_of_owner = object.self;
        actor->tagged_objects = object.self;
    }
    return object;
}

// [800811A8]
void World::free_tagged_object(TaggedObject& object) {
    scripts_->remove_object(object.self);
    if (TaggedObject* next = tagged_object(object.next_of_owner)) next->prev_of_owner = object.prev_of_owner;
    if (TaggedObject* prev = tagged_object(object.prev_of_owner)) {
        prev->next_of_owner = object.next_of_owner;
    } else if (Actor* owner = actor(object.actor)) {
        owner->tagged_objects = object.next_of_owner;
    }
    if (TaggedObject* next = tagged_object(object.next)) next->prev = object.prev;
    if (TaggedObject* prev = tagged_object(object.prev)) {
        prev->next = object.next;
    } else {
        first_tagged_object_ = object.next;
    }
    tagged_objects_.free(object.self);
}

void World::sync(StateIo& io) {
    io.sync(input_.players);
    io.sync_fields(StructId::GameState, &game_);
    io.section();
    for (u32 slot = 0; slot < kMaxPlayers; ++slot) {
        io.part(slot);
        io.sync_fields(StructId::PlayerState, &players_[slot]);
    }
    actors_.sync(io);
    levels_.sync(io);
    groups_.sync(io);
    models_.sync(io);
    tagged_objects_.sync(io);
    io.section();
    io.sync(first_level_);
    io.sync(first_tagged_object_);
    random_.sync(io);
    scripts_->sync(io);
    // The marks find a state of another version, whose systems have other members, where it begins to differ.
    u32 mark = 0;
    for (SystemEntry& entry : systems_) {
        io.section();
        u32 found = ++mark;
        io.sync(found);
        if (found != mark) io.fail();
        entry.system->sync(io);
    }
}

u64 World::hash() const {
    u64 hash = 0xCBF29CE484222325ull;
    StateIo io = StateIo::hashing(hash);
    const_cast<World*>(this)->sync(io);  // hashing only reads
    return hash;
}

std::vector<u8> World::save_state(std::vector<StateIo::Part>* parts) const {
    std::vector<u8> data;
    StateIo io = StateIo::saving(data, parts);
    u32 magic = kStateMagic;
    u64 layout = layout_hash();
    io.sync(magic);
    io.sync(layout);
    const_cast<World*>(this)->sync(io);  // saving only reads
    return data;
}

bool World::load_state(std::span<const u8> data) {
    StateIo io = StateIo::loading(data);
    u32 magic = 0;
    u64 layout = 0;
    io.sync(magic);
    io.sync(layout);
    if (magic != kStateMagic || layout != layout_hash()) return false;
    sync(io);
    events_.clear();
    return io.complete();
}

}  // namespace blasto
