#include "game/actors/actors.h"

#include "game/actors/actor_commands.h"
#include "game/actors/anim.h"
#include "game/actors/skeleton.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <cstdlib>

namespace blasto {
namespace {

constexpr s32 kUnusedTicks = 450;  // a model nobody uses is kept this long
constexpr s32 kFarOff = 30000;     // along one axis from the camera: not drawn

void set_flag(World& world, const Actor& actor, s32 flag) {
    LevelInstance* level = world.level(actor.level);
    if (level != nullptr && flag > 0) level->flags[flag & 0x1FF] = 1;
}

// [part of 8003AC8C]
Matrix view_rotation(const PlayerState& player) {
    Matrix eye = rot_matrix_yxz(player.camera_rot);
    scale_matrix(eye, player.view_scale);
    return transpose(eye);
}

// The bone that carries a gun or a jetpack, with `holder` at `base`; `base` when no bone does.
Matrix holding_bone(World& world, const Actor& holder, const Actor& held, const Matrix& base) {
    const s32 bone = holder.gun == held.self ? holder.gun_bone : holder.jetpack == held.self ? holder.jetpack_bone : 0;
    const fmt::SkinModel* skin = actors(world).data(holder).skin;
    if (bone == 0 || skin == nullptr) return base;
    const std::vector<Matrix> pose = actor_pose(world, holder, base);
    for (std::size_t i = 0; i < pose.size(); ++i) {
        if (bone_number(skin->bones[i]) == bone) return pose[i];
    }
    return base;
}

bool far_from(const Vec3i& a, const Vec3i& b) {
    return std::abs(wrap_sub(a.x, b.x)) > kFarOff || std::abs(wrap_sub(a.y, b.y)) > kFarOff ||
           std::abs(wrap_sub(a.z, b.z)) > kFarOff;
}

}  // namespace

ActorSystem::ActorSystem(World& world) : world_(world), files_(world.data()), links_(make_actor_links(world)) {
    world.on_actor_freed([this](World& w, Actor& actor) {
        own_meshes_.erase(actor.self.id);
        if (Model* skin = w.model(actor.skin_model)) --skin->use_count;
    });
}

void ActorSystem::sync(StateIo& io) {
    io.sync(characters_);
    io.sync(anim_sets_);
    u32 count = static_cast<u32>(own_meshes_.size());
    io.sync(count);
    if (io.is_loading()) {
        own_meshes_.clear();
        for (u32 i = 0; i < count && io.ok(); ++i) {
            s32 id = 0;
            io.sync(id);
            io.sync(own_meshes_[id]);
        }
    } else {
        for (auto& [id, mesh] : own_meshes_) {
            s32 key = id;
            io.sync(key);
            io.sync(mesh);
        }
    }
    io.sync(aim_errors);
    io.sync(last_floor_surface);
}

// --- Models ----------------------------------------------------------------------------------------------------------

Model* ActorSystem::find_model(std::string_view name) {
    const Name8 key = model_key(name);
    if (key.empty()) return nullptr;
    EntityRef found;
    world_.each_model([&](const Model& model) {
        if (!found && model.name == key) found = model.self;
    });
    if (found) return world_.model(found);

    EntityRef level_with_object;
    const fmt::SkinModel* skin = is_rigid_by_name(key.view()) ? nullptr : files_.skin(key);
    if (skin == nullptr) {
        if (level_objects_) {
            for (LevelInstance* level = world_.level(world_.first_level()); level != nullptr && !level_with_object;
                 level = world_.level(level->next)) {
                if (level_objects_(world_, *level, key.view()) != nullptr) level_with_object = level->self;
            }
        }
        if (!level_with_object && files_.rigid(key) == nullptr) return nullptr;
    }
    Model& model = world_.create_model(key);
    model.level = level_with_object;
    model.bone_count = skin != nullptr ? static_cast<s32>(skin->bones.size()) : 0;
    model.last_used_time = world_.game().game_time;
    return &model;
}

ModelData ActorSystem::data(const Model& model) {
    ModelData out;
    if (model.bone_count > 0) {
        out.skin = files_.skin(model.name);
    } else if (model.level) {
        const LevelInstance* level = world_.level(model.level);
        if (level != nullptr && level_objects_) out.object = level_objects_(world_, *level, model.name.view());
        if (out.object != nullptr) out.rigid = &out.object->model;
    } else {
        out.rigid = files_.rigid(model.name);
    }
    return out;
}

ModelData ActorSystem::data(const Actor& actor) {
    const Model* model = world_.model(actor.model);
    return model != nullptr ? data(*model) : ModelData{};
}

void ActorSystem::free_level_models(const LevelInstance& level) {
    std::vector<EntityRef> gone;
    world_.each_model([&](const Model& model) {
        if (model.level == level.self) gone.push_back(model.self);
    });
    for (const EntityRef ref : gone) {
        own_meshes_.erase(ref.id);
        if (Model* model = world_.model(ref)) world_.free_model(*model);
    }
}

void ActorSystem::free_unused_models(s32 ticks) {
    std::vector<EntityRef> gone;
    world_.each_model([&](const Model& model) {
        if (model.use_count == 0 && model.last_used_time < world_.game().game_time - ticks) gone.push_back(model.self);
    });
    for (const EntityRef ref : gone) {
        own_meshes_.erase(ref.id);
        if (Model* model = world_.model(ref)) world_.free_model(*model);
    }
}

std::string_view ActorSystem::model_name(const Actor& actor) {
    const Model* model = world_.model(actor.model);
    return model != nullptr ? model->name.view() : std::string_view{};
}

s32 ActorSystem::model_name_number(const Actor& actor) {
    if (world_.model(actor.model) == nullptr) return 2;
    const std::string name(model_name(actor));
    const std::size_t digits = name.find_first_of("0123456789");
    return digits == std::string::npos ? 0 : static_cast<s32>(std::strtol(name.c_str() + digits, nullptr, 0));
}

// --- Life ------------------------------------------------------------------------------------------------------------

Actor& ActorSystem::create(std::string_view name, Actor* parent) {
    Model* model = find_model(name);
    Actor& actor = world_.create_actor(parent);
    actor.character_id = name.empty() ? -1 : find_character(name);
    if (model == nullptr) return actor;
    actor.model = model->self;
    ++model->use_count;
    const ModelData data = this->data(*model);
    if (data.rigid == nullptr) return actor;

    const Vec3i& size = data.rigid->box_size;
    actor.draw_depth_offset = 0;
    actor.width = static_cast<s16>(size.x);
    actor.height = static_cast<s16>(size.y);
    actor.depth = static_cast<s16>(size.z);
    actor.bottom_offset = static_cast<s16>(size.y / 2);
    if (data.object != nullptr) actor.radius = static_cast<s16>(data.object->activation_distance);
    if (actor.radius == 0) {
        actor.flags = 2;
        actor.radius = static_cast<s16>(std::max({size.x, size.y, size.z}));
    }
    for (const auto& callback : rigid_actor_) callback(world_, actor, *data.rigid);
    return actor;
}

Actor& ActorSystem::spawn(Actor* creator, std::string_view model, Name8 script) {
    Actor& actor = create(model);
    if (creator != nullptr) {
        actor.creator = creator->self;
        actor.pos = actor.home_pos = creator->pos;
        actor.rot = creator->rot;
        actor.water_y = creator->water_y;
    }
    actor.collision_kind = 0;
    actor.update_kind = static_cast<s32>(ActorUpdate::Generic);
    start_script(actor, script);
    return actor;
}

Actor& ActorSystem::spawn_attached(Actor& parent, std::string_view model, Name8 script) {
    Actor& actor = create(model, &parent);
    actor.creator = parent.self;
    actor.home_pos = parent.pos;
    actor.update_kind = static_cast<s32>(ActorUpdate::Generic);
    start_script(actor, script);
    if (parent.being_removed != 0) world_.remove_actor(actor);
    return actor;
}

// The script has the name of the model: other scripts find it by that.
void ActorSystem::start_script(Actor& actor, Name8 script) {
    if (script.empty()) return;
    ScriptSystem& scripts = world_.scripts();
    const s32 number = scripts.start(actor.self, script, "OBJ");
    if (ScriptInstance* running = scripts.scripts().find(number)) {
        if (const Model* model = world_.model(actor.model)) running->name = model->name;
    }
}

void ActorSystem::detach(Actor& actor) {
    Actor* parent = world_.actor(actor.parent);
    if (parent == nullptr) return;
    actor.pos = actor_point_to_world(
        world_, *parent, {static_cast<s16>(actor.pos.x), static_cast<s16>(actor.pos.y), static_cast<s16>(actor.pos.z)},
        true);
    actor.rot.x = static_cast<s16>(actor.rot.x + parent->rot.x);
    actor.rot.y = static_cast<s16>(actor.rot.y + parent->rot.y);
    actor.rot.z = static_cast<s16>(actor.rot.z + parent->rot.z);
    if (Actor* next = world_.actor(actor.next_sibling)) next->prev_sibling = actor.prev_sibling;
    if (Actor* prev = world_.actor(actor.prev_sibling)) {
        prev->next_sibling = actor.next_sibling;
    } else {
        parent->first_child = actor.next_sibling;
    }
    actor.parent = {};
    actor.prev_sibling = {};
    actor.next_sibling = world_.game().root_actors;
    if (Actor* first = world_.actor(actor.next_sibling)) first->prev_sibling = actor.self;
    world_.game().root_actors = actor.self;
}

void ActorSystem::attach_to_bone(Actor& actor, Actor* holder, s32 bone, s32 slot) {
    actor.has_own_matrix = holder != nullptr ? 1 : 0;
    if (holder == nullptr) return;
    (slot == 0 ? holder->gun_bone : holder->jetpack_bone) = bone;
    (slot == 0 ? holder->gun : holder->jetpack) = actor.self;
}

void ActorSystem::set_skin(Actor& actor, std::string_view name) {
    if (Model* old = world_.model(actor.skin_model)) --old->use_count;
    Model* model = find_model(name);
    actor.skin_model = model != nullptr ? model->self : EntityRef{};
    if (model != nullptr) ++model->use_count;
}

void ActorSystem::apply_character_defaults(Actor& actor) {
    const CharacterDef* c = character(actor);
    if (c == nullptr) return;
    actor.width = c->size.x;
    actor.height = c->size.y;
    actor.depth = c->size.z;
    actor.radius = static_cast<s16>((actor.height - actor.bottom_offset) * 2906 / 4096);
    actor.drag = {c->drag.x, c->drag.y, c->drag.z};
    actor.gravity = c->gravity;
    actor.health = c->health;
    actor.damage = c->touch_damage;
}

void ActorSystem::hide_bone(Actor& actor, s32 bone) {
    actor.scaled_bone = bone;
    actor.bone_scale = {};
}

void ActorSystem::remove_for_good(Actor& actor, s32 respawn_ticks) {
    set_flag(world_, actor, actor.removed_flag);
    if (actor.placement != 0) links_->placement_respawns(actor, respawn_ticks);
    world_.remove_actor(actor);
}

// --- Characters ------------------------------------------------------------------------------------------------------

s32 ActorSystem::find_character(std::string_view name) const {
    const Name8 key = model_key(name);
    for (std::size_t i = 0; i < characters_.size(); ++i) {
        if (characters_[i].name == key) return static_cast<s32>(i);
    }
    return -1;
}

s32 ActorSystem::create_character(Name8 name) {
    for (std::size_t i = 0; i < characters_.size(); ++i) {
        if (characters_[i].name == name) return static_cast<s32>(i);
    }
    if (characters_.size() >= static_cast<std::size_t>(kMaxCharacters)) return 0;
    characters_.emplace_back().name = name;
    return static_cast<s32>(characters_.size()) - 1;
}

CharacterDef* ActorSystem::character(s32 index) {
    return index >= 0 && index < static_cast<s32>(characters_.size()) ? &characters_[static_cast<std::size_t>(index)]
                                                                      : nullptr;
}

// --- Animation -------------------------------------------------------------------------------------------------------

fmt::BoneKey ActorSystem::frame_key(const Actor& actor, const fmt::SkinModel& skin, s32 frame, std::size_t bone) {
    if (const int slot = world_.player_slot_of(actor.self); slot >= 0) {
        for (std::size_t i = 0; i < anim_set_areas().size(); ++i) {
            const FrameSpan span = anim_set_areas()[i];
            const FrameArea& area = anim_sets(slot).areas[i];
            if (frame < span.first || frame >= span.first + span.count || area.file.empty()) continue;
            const fmt::SkinModel* file = files_.skin(area.file);
            const s32 there = frame - span.first + area.first_in_file;
            if (file != nullptr && bone < file->bones.size() && there < file->frame_count)
                return file->key(there, bone);
        }
    }
    if (skin.frame_count <= 0) return {};
    return skin.key(std::clamp(frame, 0, skin.frame_count - 1), bone);
}

// --- Drawing order ---------------------------------------------------------------------------------------------------

// The part of the drawing of the actors that is state: who is seen, who may be seen from now on.  // [8003F114]
void ActorSystem::update_visibility(Actor* first, const VisibilityFrame* parent) {
    for (Actor* actor = first; actor != nullptr; actor = world_.actor(actor->next_sibling)) {
        actor->on_screen = 0;
        if (actor->being_removed != 0) continue;

        const Actor* owner = world_.actor(actor->parent);
        const LevelInstance* level = world_.level(actor->level);
        bool hidden = actor->hidden != 0 || actor->new_flags != 0 || (level != nullptr && level->visible == 0);
        if (owner != nullptr) hidden = hidden || owner->hidden != 0 || owner->on_screen == 0;
        actor->new_flags &= ~1;

        // With several players it is enough that one of them sees it.
        const ModelData model = data(*actor);
        s32 reach = actor->height != 0 ? actor->height : 500;
        if (const std::string_view name = model_name(*actor); !name.empty() && name[0] == 'Z') reach = 6500;
        if (model.rigid != nullptr) reach = actor->radius * 2;

        VisibilityFrame frame;
        bool seen = false;
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const PlayerState& player = world_.player(slot);
            if (player.connected == 0) continue;
            auto& own = frame[static_cast<std::size_t>(slot)];
            Matrix turn = actor->rotation_order_xyz != 0 ? rot_matrix(actor->rot) : rot_matrix_yxz(actor->rot);
            if (actor->scale != Vec3s{0x1000, 0x1000, 0x1000}) {
                scale_matrix(turn, {actor->scale.x, actor->scale.y, actor->scale.z});
            }
            const auto low = [](s32 v) { return static_cast<s16>(v); };
            if (actor->screen_space != 0) {
                own = turn;
                own.t = actor->pos;
            } else {
                const Matrix view = view_rotation(player);
                Matrix base = parent != nullptr ? (*parent)[static_cast<std::size_t>(slot)] : view;
                if (actor->has_own_matrix != 0 && owner != nullptr) base = holding_bone(world_, *owner, *actor, base);
                const Vec3i offset = owner != nullptr ? actor->pos
                                                      : Vec3i{wrap_sub(actor->pos.x, player.camera_pos.x),
                                                              wrap_sub(actor->pos.y, player.camera_pos.y),
                                                              wrap_sub(actor->pos.z, player.camera_pos.z)};
                own = mul_matrix(base, turn);
                own.t = transform(base, {low(offset.x), low(offset.y), low(offset.z)});
            }
            const bool near = owner != nullptr || actor->screen_space != 0 || !far_from(actor->pos, player.camera_pos);
            const Vec3i& at = own.t;
            seen = seen || (near && std::abs(at.x) < at.z + reach && std::abs(at.y * 2) < at.z + reach &&
                            at.z > -(reach / 2) && at.z < 20000);
            if (!model) seen = seen || near;
        }
        // Nothing with a model is drawn while the level is being left.
        const GameState& game = world_.game();
        const bool level_ends = model && game.next_level != kNextLevelNone && game.seamless_level_change == 0;
        actor->not_drawn = hidden || level_ends ? 1 : 0;
        if (!hidden && seen && !level_ends) actor->on_screen = model ? -1 : 1;
        if (Actor* child = world_.actor(actor->first_child)) update_visibility(child, &frame);
    }
}

void register_actors(World& world) {
    ActorSystem& system = world.add_system<ActorSystem>(world);
    register_actor_commands(world, system);
    world.on_phase(Phase::Placements, [&system](World& w) {
        if (w.game().paused == 0 && w.game().frame % 128 == 0) system.free_unused_models(kUnusedTicks);
    });
    world.on_phase(Phase::Animation, [&system](World&) { system.tick(); });
}

void ActorSystem::tick() {
    advance_loading();
    if (world_.game().reloading == 0) update_visibility(world_.actor(world_.game().root_actors), nullptr);
}

}  // namespace blasto
