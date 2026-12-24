#include "game/player/player_links.h"

#include "game/actors/actors.h"
#include "game/actors/anim.h"
#include "game/actors/skeleton.h"
#include "game/effects/effects.h"
#include "game/level/collision.h"
#include "game/level/level_system.h"
#include "game/level/water.h"
#include "game/player/player_controller.h"
#include "game/sound/sound_system.h"
#include "game/weapons/movement.h"
#include "game/weapons/weapons.h"

namespace blasto {
namespace {

bool touch_as_player(World& world, Actor& mover, Actor& other, bool asking) {
    auto& weapons = world.system<Weapons>();
    const int slot = world.player_slot_of(mover.self);
    if (asking) return weapons.player_blocks(slot, mover, other);
    weapons.player_touched(slot, mover, other);
    return false;
}

class GameLinks final : public PlayerLinks {
public:
    explicit GameLinks(World& world) : world_(world) {}

    // --- Level and collision ---
    void move(Actor& actor, s32 mask, Contact contact) override {
        collision(world_).move(actor, mask, contact == Contact::Player ? touch_as_player : nullptr);
    }
    bool contact_surface(const Actor& actor, ContactSlot slot, Surface& out) override {
        return describe(collision(world_).contact_triangle(actor, static_cast<CollisionSystem::Contact>(slot)), out);
    }
    RayHit cast_ray(const Vec3i& from, const Vec3i& direction, s32 kind) override {
        Vec3i way = direction;
        const CastHit hit = collision(world_).cast_level(from, way, kind);
        return {hit.triangle, hit.level, hit.cell_x, hit.cell_z};
    }
    bool surface_of(const RayHit& hit, Surface& out) override {
        return describe(collision(world_).triangle(hit.triangle, hit.level), out);
    }
    void store_ground_normal(int slot, const Vec3i& normal) override {
        collision(world_).motion(slot).floor_normal = normal;
    }
    s32 water_height(s32 x, s32 z) override { return blasto::water_height(world_, x, z); }
    bool level_contains(const LevelInstance& level, const Actor& player, const Vec3i& pos) override {
        // With an empty jetpack he may fall out of the world.
        const Actor* pack = world_.actor(player.jetpack);
        if (pack != nullptr && pack->script_short_b <= 0) return true;
        return levels(world_).contains(level, pos);
    }
    EntityRef find_tagged(s32 tag, s32 id) override {
        const TaggedObject* object = levels(world_).parts().find(tag, id, {}, {});
        return object != nullptr ? object->self : EntityRef{};
    }
    void apply_floor_force(Actor& player) override { blasto::apply_floor_force(world_, player); }
    void begin_loading() override { world_.game().reloading = 1; }
    bool is_loading() override { return world_.game().reloading != 0; }

    // --- Animation ---
    void anim_bank_select(Actor& actor, s32 set, s32 variant) override {
        anim_set_request(world_, slot_of(actor), set, variant);
    }
    s32 anim_bank_use(Actor& actor, s32 set, s32 variant) override { return anim_set_use(world_, actor, set, variant); }
    void anim_restart(Actor& actor, s32 anim) override { blasto::anim_restart(world_, actor, anim); }
    void anim_set(Actor& actor, s32 anim) override { blasto::anim_set(world_, actor, anim); }
    void anim_set_now(Actor& actor, s32 anim) override { blasto::anim_set_now(world_, actor, anim); }
    s32 anim_loop(Actor& actor, s32 anim, s32 speed, s32 blend) override {
        blasto::anim_loop(world_, actor, anim, speed, blend);
        return actor.anim_status;
    }
    s32 anim_once(Actor& actor, s32 anim, s32 speed, s32 blend) override {
        blasto::anim_once(world_, actor, anim, speed, blend);
        return actor.anim_status;
    }
    void upper_anim_set(Actor& actor, s32 anim) override { blasto::upper_anim_set(world_, actor, anim); }
    void upper_anim_set_now(Actor& actor, s32 anim) override { blasto::upper_anim_set_now(world_, actor, anim); }
    void upper_anim_restart_now(Actor& actor, s32 anim) override {
        blasto::upper_anim_restart_now(world_, actor, anim);
    }
    s32 upper_anim_advance(Actor& actor, s32 anim, s32 speed, s32 blend) override {
        return upper_anim_once(world_, actor, anim, speed, blend);
    }
    s32 anim_speed(const Actor& actor) override { return blasto::anim_speed(world_, actor); }
    s32 anim_blend_speed(const Actor& actor) override { return blasto::anim_blend_speed(world_, actor); }
    s32 anim_first_frame(const Actor& actor, s32 anim) override {
        return blasto::anim_first_frame(world_, actor, anim);
    }
    s32 anim_last_frame(const Actor& actor, s32 anim) override { return blasto::anim_last_frame(world_, actor, anim); }
    void anim_sound(Actor& player, bool once, s32 before, s32 now, s32 frame, s32 bank, s32 number) override {
        if (reaches(player, once, before, now, frame, number)) sound(bank, number);
    }
    void anim_step(Actor& player, bool once, s32 before, s32 now, s32 frame, s32 step) override {
        if (!reaches(player, once, before, now, frame, step)) return;
        footstep(player, step | surface_below(player));
        if (step == kStepFallDead) return;
        Surface ground;
        if (contact_surface(player, ContactSlot::Ground, ground) && ground.kind() == kSurfaceFire) {
            Effects& effects = world_.system<Effects>();
            effects.create_emitter(5, player.pos, 10);
            effects.create_emitter(10, player.pos, 10);
        }
    }
    s32 surface_below(const Actor& actor) override {
        Surface floor;
        s32& last = actors(world_).last_floor_surface;
        if (contact_surface(actor, ContactSlot::Floor, floor)) last = floor.kind();
        return last;
    }
    Vec3s body_size(const Actor& actor) override {
        const CharacterDef* character = actors(world_).character(actor);
        return character != nullptr ? character->size : Vec3s{actor.width, actor.height, actor.depth};
    }
    void apply_character_defaults(Actor& actor) override { actors(world_).apply_character_defaults(actor); }
    void attach_shadow(Actor& actor) override { world_.system<Effects>().attach_shadow(actor); }

    // --- Weapons ---
    s32 weapon_update(Actor& player) override { return weapons().fire_control(slot_of(player)); }
    void shoot(Actor& player, s32 shot) override { weapons().shoot(slot_of(player), shot); }
    void drop_egg(Actor& player) override { weapons().drop_egg(slot_of(player)); }
    void reset_weapons(Actor& player) override { weapons().reset_for_new_game(slot_of(player)); }
    void update_weapon_effects(Actor& player) override { weapons().update_gun(slot_of(player)); }

    // --- Effects ---
    void jetpack_breaks(Actor& player) override {
        Effects& effects = world_.system<Effects>();
        const Vec3i pos = actor_point_to_world(world_, player, {0, -0x1EF, -0x41}, true);
        effects.set_emitter_color(effects.create_emitter(8, pos, 8), 0x8C, 0x8C, 0x8C);
        effects.set_billboard_size(effects.create_billboard(1, pos), 0x2F);
        sound(kBankEffects, 3);
    }
    void jetpack_explodes(Actor& player) override {
        Effects& effects = world_.system<Effects>();
        Vec3i pos = player.pos;
        pos.y -= 200;
        effects.set_emitter_color(effects.create_emitter(8, pos, 12), 0x32, 0x32, 0x96);
        pos.y -= 200;
        effects.set_emitter_color(effects.create_emitter(8, pos, 12), 0x96, 0x32, 0x32);
        effects.create_emitter(2, pos, 16);
        effects.set_billboard_size(effects.create_billboard(0x1C, pos), 0x5A);
    }
    void body_effects(Actor& player, s32 kind) override { world_.system<Effects>().body_effects(player, kind); }

    // --- Sound ---
    void sound(s32 bank, s32 number) override { sounds().play(bank_of(bank), number); }
    void sound_default_volume(s32 bank, s32 number) override { sounds().play(bank_of(bank), number, kSoundDefault); }
    void sound_on_actor(Actor& actor, s32 bank, s32 number) override {
        sounds().play_on_actor(&actor, bank_of(bank), number);
    }
    void footstep(Actor& player, s32 step) override {
        sounds().play_footstep(nullptr, sounds().main_bank(), step, slot_of(player));
    }
    void voice_hurt(Actor& player, s32 kind, s32 health) override {
        sounds().voice_hurt(slot_of(player), kind, health);
    }
    void voice_long_fall(Actor& player) override { sounds().voice_long_fall(slot_of(player)); }
    void voice_climb(Actor& player) override { sounds().voice_ledge(slot_of(player)); }
    void voice_event(Actor& player, s32 line, s32 yaw) override {
        sounds().voice_event_line(slot_of(player), line, yaw);
    }
    void voice_stop_centred() override { sounds().stop_centred_speech(); }

private:
    SoundSystem& sounds() { return world_.system<SoundSystem>(); }
    Weapons& weapons() { return world_.system<Weapons>(); }
    int slot_of(const Actor& actor) const { return std::max(world_.player_slot_of(actor.self), 0); }
    u32 bank_of(s32 bank) {
        if (bank == kMainBank) return sounds().main_bank();
        if (bank == kEnemyBank) return sounds().enemy_bank();
        return static_cast<u32>(bank);
    }
    static bool describe(const TriangleRef& found, Surface& out) {
        if (!found) return false;
        const CollisionTriangle& triangle = *found.triangle;
        out.normal = triangle.normal;
        out.flags = triangle.flags;
        out.tag_id = triangle.id;
        out.tag_value = triangle.part;
        for (std::size_t i = 0; i < 3; ++i) out.vertex_y[i] = triangle.vertices[i].y;
        return true;
    }
    // Did the animation arrive at the frame? `once`: not when the same was asked for at this frame before.
    bool reaches(const Actor& player, bool once, s32 before, s32 now, s32 frame, s32 what) {
        PlayerBody& body = world_.system<PlayerSystem>().body(slot_of(player));
        if (once && body.last_step_frame == now && body.last_step == what) return false;
        body.last_step_frame = now;
        body.last_step = what;
        return anim_passed_frame(before, now, frame << 8);
    }

    World& world_;
};

}  // namespace

std::unique_ptr<PlayerLinks> make_player_links(World& world) { return std::make_unique<GameLinks>(world); }

}  // namespace blasto
