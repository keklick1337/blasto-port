// The script commands of the weapons, and the small ones that live in the same file of the original.

#include "game/level/level_system.h"
#include "game/math/angles.h"
#include "game/script/script_system.h"
#include "game/weapons/movement.h"
#include "game/weapons/shot_rules.h"
#include "game/weapons/weapons.h"

namespace blasto {
namespace {

using weapons::kGlobal;

s16 low(s32 value) { return static_cast<s16>(value); }

Vec3s offset_at(const Call& call, int first) {
    return {low(call.arg(first)), low(call.arg(first + 1)), low(call.arg(first + 2))};
}

void result_of(Call& call, const Actor* actor) { call.result(actor != nullptr ? actor->self : EntityRef{}); }

// [80094F70] The corners jump at random: the numbers are taken here, the picture is made by the view.
void draw_energy_ring(Call& call, Weapons& weapons) {
    RingPicture ring;
    ring.radius = call.arg(0);
    ring.spread = call.arg(1);
    ring.outer_color = static_cast<u32>(call.arg(2));
    ring.inner_color = static_cast<u32>(call.arg(3));
    ring.pos = {call.arg(4), call.arg(5), call.arg(6)};
    ring.depth_offset = call.arg(7);
    ring.height = call.arg(8);
    ring.pulse = call.arg(9);
    ring.source = call.world.scripts().number_of(call.script);
    if (ring.height < 0) {
        ring.jagged = true;
        for (s16& jump : ring.jitter) jump = low(call.world.random().next() % -ring.height);
        ring.height = 0;
    }
    weapons.draw().rings.push_back(ring);
}

void draw_glow_disc(Call& call, Weapons& weapons) {
    GlowDisc disc;
    disc.radius = call.arg(0) & 0x7FFFFFFF;
    disc.blue = call.arg(0) < 0;
    disc.pos = {call.arg(1), call.arg(2), call.arg(3)};
    disc.source = call.world.scripts().number_of(call.script);
    weapons.draw().discs.push_back(disc);
}

// [800944B8]
void find_nearest_special_powerup(Call& call, const Actor& self, Weapons& weapons) {
    World& world = call.world;
    EntityRef best{};
    s32 best_distance = 0x27BC86AA;
    for (Actor* a = world.actor(world.game().all_actors); a != nullptr; a = world.actor(a->next_actor)) {
        const std::string_view model = weapons.links().model_name(*a);
        if ((model != "PUZ666" && model != "PUHS666" && model != "PUCS666") || a->shot_code != 0x29A) continue;
        const s32 distance = distance_squared_flat(a->pos, self.pos);
        if (distance < best_distance) {
            best_distance = distance;
            best = a->self;
        }
    }
    call.result(best);
}

void bind_shots(CommandTable& commands, Weapons& weapons) {
    commands.bind("fire_shot",
                  [&weapons](Call& call) { result_of(call, weapons.spawn_shot(call.arg(0), offset_at(call, 1))); });
    commands.bind("fire_shot_from_bone", [&weapons](Call& call, Actor& self) {
        result_of(call, weapons.spawn_shot(self, call.arg(1), call.arg(0)));
    });
    commands.bind("fire_shot_from_bone_offset", [&weapons](Call& call, Actor& self) {
        const Vec3s offset = offset_at(call, 2);
        result_of(call, weapons.spawn_shot(self, call.arg(1), call.arg(0), &offset));
    });
    commands.bind("fire_shot_from_bone_point", [&weapons](Call& call, Actor& self) {
        const Vec3s offset = offset_at(call, 1);
        result_of(call, weapons.spawn_shot(self, call.arg(0), call.arg(4), &offset));
    });
    commands.bind("set_shots_muted", [&weapons](Call& call) { weapons.shared().shots_muted = low(call.arg(0)); });
    commands.bind("update_shot_trail", [&weapons](Call&, Actor& self) { weapons.update_shot(self); });
    commands.bind("explode_shot", [&weapons](Call&, Actor& self) { weapons.explode_shot(self); });
    commands.bind("find_shot_target",
                  [&weapons](Call& call, Actor& self) { call.result(weapons.find_target_again(self) ? 1 : 0); });
    commands.bind("find_nuke_shot",
                  [&weapons](Call& call, Actor& self) { result_of(call, weapons.find_nuke_shot(self.self)); });
    commands.bind("allocate_shot_id", [&weapons](Call& call) { call.result(weapons.allocate_flame_stream()); });
    // The original loads pictures on demand; here they are always there.
    for (const char* name :
         {"claim_shot_textures", "load_powerup_weapon_textures", "load_effect_textures", "load_weapon_textures"}) {
        commands.bind(name, [](Call&) {});
    }
}

void bind_player(CommandTable& commands, Weapons& weapons) {
    commands.bind("remove_special_weapon",
                  [&weapons](Call& call) { weapons.remove_special_weapon(call.player_slot(), call.arg(0)); });
    commands.bind("use_bonus_switch",
                  [&weapons](Call& call) { weapons.use_bonus_switch(call.player_slot(), call.subject, call.arg(0)); });
    commands.bind("find_nearest_special_powerup",
                  [&weapons](Call& call, Actor& self) { find_nearest_special_powerup(call, self, weapons); });
    commands.bind("collect_powerup", [&weapons](Call& call, Actor& self) {
        call.result(weapons.collect_powerup(call.player_slot(), self, call.arg(0)));
    });
    commands.bind("apply_pending_health", [&weapons](Call& call) { weapons.apply_pending_health(call.player_slot()); });
    commands.bind("refill_player", [&weapons](Call& call) { weapons.refill(call.player_slot()); });
    commands.bind("draw_weapon_banner", [&weapons](Call& call) {
        call.result(weapons.draw_banner(call.player_slot(), call.world.actor(call.subject), call.arg(0), call.arg(1)));
    });
    commands.bind("get_buttons", [&weapons](Call& call) {
        call.result(static_cast<s32>(weapons.links().held_buttons(call.player_slot())));
    });
    commands.bind("set_cheat_flags", [](Call& call) { call.world.game().cheat_flags |= call.arg(0); });
    commands.bind("test_cheat_flags", [](Call& call) {
        call.result((call.world.game().cheat_flags & call.arg(0)) == call.arg(0) ? 1 : 0);
    });
}

void bind_movement(CommandTable& commands) {
    commands.bind("move_to_mark_of_model", [](Call& call, Actor& self) {
        call.result(move_to_mark(call.world, self, call.arg(0), call.arg(1)));
    });
    commands.bind("move_to_position", [](Call& call, Actor& self) {
        call.result(move_to(self, {call.arg(0), call.arg(1), call.arg(2)}, call.arg(3)));
    });
    commands.bind("face_velocity", [](Call&, Actor& self) { self.rot.y = low(ratan2(self.vel.x, self.vel.z)); });
    commands.bind("sine", [](Call& call) { call.result(rsin(call.arg(0) & 0xFFF)); });
    commands.bind("distance_squared_to_player", [](Call& call) {
        const Actor* body = call.world.actor(call.player().actor);
        const Vec3i pos = body != nullptr ? body->pos : Vec3i{};
        const s32 x = wrap_sub(call.arg(0), pos.x), y = wrap_sub(call.arg(1), pos.y), z = wrap_sub(call.arg(2), pos.z);
        call.result(wrap_add(wrap_add(wrap_mul(x, x), wrap_mul(y, y)), wrap_mul(z, z)));
    });
    // Numbers of the first loaded level that its scripts share.
    const auto value = [](Call& call) -> s16* {
        LevelInstance* level = call.world.level(call.world.first_level());
        const s32 index = call.arg(0);
        if (level == nullptr || index < 0 || index >= static_cast<s32>(std::size(level->shared_values))) return nullptr;
        return &level->shared_values[static_cast<std::size_t>(index)];
    };
    commands.bind("get_level_value", [value](Call& call) {
        const s16* number = value(call);
        call.result(number != nullptr ? *number : 0);
    });
}

}  // namespace

void register_weapons(World& world) {
    Weapons& weapons = world.add_system<Weapons>(world);
    CommandTable& commands = world.scripts().commands();
    bind_shots(commands, weapons);
    bind_player(commands, weapons);
    bind_movement(commands);
    commands.bind("draw_energy_ring", [&weapons](Call& call) { draw_energy_ring(call, weapons); });
    commands.bind("draw_glow_disc", [&weapons](Call& call) { draw_glow_disc(call, weapons); });
    // The players come with the pistol only; what they had lies before them.
    levels(world).on_moment(LevelSystem::Moment::Loaded, [&weapons](World& w) {
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            if (w.player(slot).connected != 0) weapons.drop_special_weapon(slot);
        }
    });
    world.on_phase(Phase::Atmosphere, [&weapons](World&) { weapons.begin_tick(); });
    world.on_phase(Phase::Effects, [&weapons](World&) { weapons.update_effects(); });
    // Where the actors would move if the game were not paused; that phase does not run then.
    world.on_phase(Phase::LevelChange, [&weapons](World&) { weapons.interrupt_while_paused(); });
}

}  // namespace blasto
