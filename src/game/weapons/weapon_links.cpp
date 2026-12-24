#include "game/weapons/weapon_links.h"

#include "game/actors/actors.h"
#include "game/actors/skeleton.h"
#include "game/effects/effects.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/player/free_view.h"
#include "game/player/player_links.h"
#include "game/player/player_system.h"
#include "game/weapons/weapon_sound_links.h"

namespace blasto {
namespace {

// Forwards to the parts of the game. A world without one of them (tests, tools) goes on without its answer.
class GameLinks final : public WeaponSoundLinks {
public:
    explicit GameLinks(World& world) : WeaponSoundLinks(world), world_(world) {}

    // --- Effects ---
    s32 billboard(s32 type, const Vec3i& pos, Actor* holder) override {
        Effects* e = effects();
        return e != nullptr ? e->create_billboard(type, pos, holder != nullptr ? holder->self : EntityRef{}) : 0;
    }
    void billboard_size(s32 billboard, s32 size) override {
        if (Effects* e = effects()) e->set_billboard_size(billboard, size);
    }
    s32 billboard_get_size(s32 billboard) override {
        Effects* e = effects();
        return e != nullptr ? e->billboard_size(billboard) : 0;
    }
    void billboard_color(s32 billboard, s32 r, s32 g, s32 b) override {
        if (Effects* e = effects()) e->set_billboard_color(billboard, r, g, b);
    }
    bool billboard_get_color(s32 billboard, s32& r, s32& g, s32& b) override {
        Effects* e = effects();
        return e != nullptr && e->billboard_color(billboard, r, g, b);
    }
    void billboard_pos(s32 billboard, const Vec3i& pos) override {
        if (Effects* e = effects()) e->set_billboard_pos(billboard, pos);
    }
    void billboard_depth_bias(s32 billboard, s32 bias) override {
        if (Effects* e = effects()) e->set_billboard_depth_bias(billboard, bias);
    }
    void billboard_hidden(s32 billboard, bool hidden) override {
        if (Effects* e = effects()) e->set_billboard_hidden(billboard, hidden);
    }
    void billboards_destroy(s32 four_billboards) override {
        if (Effects* e = effects()) e->destroy_billboards(four_billboards);
    }
    s32 emitter(s32 type, const Vec3i& pos, s32 count, s32 scale) override {
        Effects* e = effects();
        return e != nullptr ? e->create_emitter(type, pos, count, scale) : 0;
    }
    void emitter_color(s32 emitter, s32 r, s32 g, s32 b) override {
        if (Effects* e = effects()) e->set_emitter_color(emitter, r, g, b);
    }
    void ribbon_to_player(Actor& from) override {
        if (Effects* e = effects()) e->draw_ribbon_to_player(from);
    }
    void show_player_health(int slot) override {
        if (Effects* e = effects()) e->show_player_health(slot);
    }

    // --- Level ---
    bool level_blocks(Actor&, const Vec3i& from, const Vec3i& direction) override {
        touched_ = {};
        CollisionSystem* c = world_.find_system<CollisionSystem>();
        if (c == nullptr) return false;
        Vec3i way = direction;
        CastOptions options = told(*c);
        if (!c->player_moved_last()) options.touched = nullptr;
        return static_cast<bool>(c->cast_level(from, way, query::kShot, options));
    }
    bool actors_block(Actor& shot, const Vec3i& from, const Vec3i& direction) override {
        CollisionSystem* c = world_.find_system<CollisionSystem>();
        if (c == nullptr) return false;
        Vec3i way = direction;
        bool blocked = false;
        for (const EntityRef near : c->objects_near(shot)) {
            Actor* object = world_.actor(near);
            if (object != nullptr && c->cast_actor(*object, from, way, query::kShot, told(*c))) blocked = true;
        }
        return blocked;
    }
    EntityRef tagged_wall(const Actor& actor, s32& argument) override {
        CollisionSystem* c = world_.find_system<CollisionSystem>();
        LevelSystem* l = world_.find_system<LevelSystem>();
        if (c == nullptr || l == nullptr) return {};
        const TriangleRef wall = c->contact_triangle(actor, CollisionSystem::Contact::Wall);
        if (!wall || wall.triangle->tag() == 0 || (wall.triangle->flags & 0x100) != 0) return {};
        const TaggedObject* object = l->parts().find(wall.triangle->tag(), wall.triangle->id, actor.wall_actor, {});
        argument = wall.triangle->part;
        return object != nullptr ? object->self : EntityRef{};
    }

    // --- Actors ---
    Actor& create_actor(std::string_view model) override {
        ActorSystem* a = actor_system();
        return a != nullptr ? a->create(model) : world_.create_actor();
    }
    bool model_is_loaded(std::string_view model) override {
        ActorSystem* a = actor_system();
        return a != nullptr && a->find_model(model) != nullptr;
    }
    Matrix bone_matrix(Actor& actor, s32 bone) override {
        Matrix m = rot_matrix_yxz(actor.rot);
        m.t = actor.pos;
        if (actor_system() != nullptr && !actor_bone_matrix(world_, actor, bone, m))
            actor_bone_matrix(world_, actor, 0, m);
        return m;
    }
    Vec3i transform_point(Actor& actor, const Vec3s& offset, bool add_position, s32 bone) override {
        Matrix m = bone_matrix(actor, bone);
        if (!add_position) m.t = {};
        return transform(m, offset);
    }
    std::string_view model_name(const Actor& actor) override {
        const Model* model = world_.model(actor.model);
        return model != nullptr ? model->name.view() : std::string_view{};
    }
    s32 model_name_number(const Actor& actor) override {
        ActorSystem* a = actor_system();
        return a != nullptr ? a->model_name_number(actor) : 0;
    }
    s32 aim_spread(const Actor& actor) override {
        const CharacterDef* c = character(actor);
        return c != nullptr ? c->shot_spread : 0;
    }
    s32 shot_damage(const Actor& actor) override {
        const CharacterDef* c = character(actor);
        return c != nullptr ? c->shot_damage : 0;
    }
    WeakSpot weak_spot(const Actor& actor, s32 level) override {
        const CharacterDef* c = character(actor);
        if (c == nullptr || level < 0 || level >= static_cast<s32>(c->body_parts.size())) return {};
        const BodyPart& part = c->body_parts[static_cast<std::size_t>(level)];
        return {part.height, part.parameter, part.bone, part.color};
    }
    s32 launch_sound(const Actor& actor) override {
        const CharacterDef* c = character(actor);
        return c != nullptr && !c->sounds.empty() && c->sounds[0].frame == -1 ? c->sounds[0].sound : -1;
    }
    void renew_shadow(Actor& actor) override { world_.system<Effects>().attach_shadow(actor); }

    // --- Player ---
    void player_die(int slot, s32 animation_set, s32 animation) override {
        if (players() != nullptr) kill_player(world_, slot, animation_set, animation);
    }
    bool player_is_leaving(int slot) override {
        PlayerSystem* p = players();
        return p != nullptr && p->body(slot).death != 0;
    }
    void set_hazard(int slot, s32 hazard) override {
        if (PlayerSystem* p = players()) p->body(slot).hazard = hazard;
    }
    bool carry_animations_ready(Actor& body) override {
        PlayerSystem* p = players();
        if (p == nullptr) return true;
        p->links().anim_bank_select(body, 1, 0);
        return p->links().anim_bank_use(body, 1, 0) == 1;
    }
    bool mirror_controls(int slot) override {
        s32& mirrored = world_.player(slot).controls_mirrored;
        mirrored = mirrored == 0 ? 1 : 0;
        return mirrored != 0;
    }
    u32 held_buttons(int slot) override {
        PlayerSystem* p = players();
        return static_cast<u32>(p != nullptr ? p->body(slot).held : world_.player(slot).buttons);
    }
    u32 previous_buttons(int slot) override {
        PlayerSystem* p = players();
        return static_cast<u32>(p != nullptr ? p->body(slot).held_before : world_.player(slot).prev_buttons);
    }
    s32 cheat_flags() override { return world_.game().cheat_flags; }
    std::optional<Vec3i> view_direction(int slot, const Vec3i& from, s32 speed) override {
        return players() != nullptr ? view_shot_direction(world_, slot, from, speed) : std::nullopt;
    }
    bool aims_exactly(int slot) override {
        const PlayerSystem* const all = players();
        return all != nullptr && all->body(slot).view_active != 0 && all->body(slot).view_exact_aim != 0;
    }

private:
    Effects* effects() { return world_.find_system<Effects>(); }
    ActorSystem* actor_system() { return world_.find_system<ActorSystem>(); }
    PlayerSystem* players() { return world_.find_system<PlayerSystem>(); }
    const CharacterDef* character(const Actor& actor) {
        ActorSystem* a = actor_system();
        return a != nullptr && actor.character_id >= 0 ? a->character(actor) : nullptr;
    }
    // The nearest tagged polygon on the way hears of it, from whoever is being updated: a player who fires into a force
    // field touches it. The objects go on from what the level found.
    CastOptions told(const CollisionSystem& collisions) {
        CastOptions options;
        options.asker = world_.actor(collisions.updating_actor());
        options.touched = &touched_;
        options.raise = true;
        return options;
    }

    TouchedPart touched_;  // [801F43A0..801F43BC] of one check of a muzzle
    World& world_;
};

}  // namespace

std::unique_ptr<WeaponLinks> make_weapon_links(World& world) { return std::make_unique<GameLinks>(world); }

}  // namespace blasto
