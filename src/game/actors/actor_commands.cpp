#include "game/actors/actor_commands.h"

#include "game/actors/actors.h"
#include "game/actors/anim.h"
#include "game/actors/skeleton.h"
#include "game/effects/effects.h"
#include "game/math/angles.h"
#include "game/script/commands.h"
#include "game/script/script_system.h"

#include <algorithm>
#include <string>

namespace blasto {
namespace {

constexpr s16 low(s32 value) { return static_cast<s16>(value); }
s32 pop_call(ScriptInstance& script) {
    if (script.calls.empty()) return 0;
    const s32 value = script.calls.back();
    script.calls.pop_back();
    return value;
}

Vec3s short_vector(const Vec3i& v) { return {low(v.x), low(v.y), low(v.z)}; }

EntityRef player_of(const Call& call) { return call.player().actor; }

// The original had room for far fewer; only a script that makes them without an end gets here.
bool has_room(Call& call) {
    constexpr std::size_t kMostActors = 4096;
    return !call.world.scripts().full(call.world.actor_count(), kMostActors, "actors");
}

void bind_life(CommandTable& commands, ActorSystem& system) {
    commands.bind("spawn_actor", [&system](Call& call) {
        if (!has_room(call)) return;
        // The number is written behind the name of the model.
        std::string model(call.text(0));
        if (call.count() == 3) model += std::to_string(call.arg(2));
        call.result(system.spawn(call.world.actor(call.subject), model, call.name(1)).self);
    });
    commands.bind("spawn_attached_actor", [&system](Call& call, Actor& self) {
        if (!has_room(call)) return;
        call.result(system.spawn_attached(self, call.text(0), call.name(1)).self);
    });
    commands.bind("remove_self", [](Call& call, Actor& self) { call.world.remove_actor(self); });
    commands.bind("remove_self_with_respawn",
                  [&system](Call& call, Actor& self) { system.remove_for_good(self, call.arg(0)); });
    commands.bind("detach_from_parent", [&system](Call&, Actor& self) { system.detach(self); });
    commands.bind("attach_to_bone", [&system](Call& call, Actor& self) {
        system.attach_to_bone(self, call.world.actor(call.ref(0)), call.arg(1), call.arg(2));
    });
    commands.bind("apply_character_defaults", [&system](Call&, Actor& self) { system.apply_character_defaults(self); });
    commands.bind("attach_shadow",
                  [](Call& call, Actor& self) { call.result(call.world.system<Effects>().attach_shadow(self)); });
    commands.bind("find_actor_by_model_prefix", [&system](Call& call) {
        const std::string_view prefix = call.text(0).substr(0, static_cast<std::size_t>(std::max(call.arg(1), 0)));
        EntityRef found;
        for (const Actor* actor = call.world.actor(call.world.game().all_actors); actor != nullptr;
             actor = call.world.actor(actor->next_actor)) {
            if (!actor->model || actor->being_removed != 0 || !system.model_name(*actor).starts_with(prefix)) continue;
            found = actor->self;
            break;
        }
        call.result(found);
    });
}

void bind_models(CommandTable& commands, ActorSystem& system) {
    commands.bind("set_skin_model", [&system](Call& call, Actor& self) { system.set_skin(self, call.text(0)); });
    commands.bind("get_model_number",
                  [&system](Call& call, Actor& self) { call.result(system.model_name_number(self)); });
    commands.bind("is_model_named", [&system](Call& call, Actor& self) {
        const std::string_view name = system.model_name(self);
        const std::string_view wanted = call.text(0);
        if (call.count() == 2) {
            const auto length = static_cast<std::size_t>(std::max(call.arg(1), 0));
            call.result(name.substr(0, length) == wanted.substr(0, length) ? 1 : 0);
        } else {
            call.result(name == wanted ? 1 : 0);
        }
    });
    commands.bind("get_last_anim_frame", [&system](Call& call, Actor& self) {
        const fmt::SkinModel* skin = system.data(self).skin;
        call.result(skin != nullptr ? skin->frame_count - 1 : 0);
    });
    // The path of a rigid model: points of its level.
    commands.bind("get_mark_count_of_model", [&system](Call& call, Actor& self) {
        const fmt::LevelObject* object = system.data(self).object;
        call.result(object != nullptr ? object->mark_count : 0);
    });
    commands.bind("get_mark_of_model", [&system](Call& call, Actor& self) {
        const fmt::LevelObject* object = system.data(self).object;
        Vec3i mark;
        if (object == nullptr || !system.links().mark(self, object->first_mark + call.arg(0), mark)) {
            call.result(0);
            return;
        }
        call.out(1, mark.x);
        call.out(2, mark.y);
        call.out(3, mark.z);
        call.result(-1);
    });
    // Everything is found again when it is needed; only the memory of the original made these two necessary.
    commands.bind("unload_unused_models", [&system](Call&) { system.free_unused_models(90); });
    commands.bind("hold_texture", [](Call& call, Actor&) { call.result(1); });

    commands.bind("freeze_pose", [&system](Call&, Actor& self) { system.freeze_pose(self); });
    commands.bind("restore_model", [&system](Call&, Actor& self) { system.restore_mesh(self); });
    commands.bind("tint_model", [&system](Call& call, Actor& self) {
        system.tint_mesh(self, call.arg(0), call.arg(1), call.arg(2), call.arg(3));
    });
    commands.bind("shatter_model", [&system](Call& call, Actor& self) {
        if (system.editable_mesh(self) == nullptr) return;  // the accumulator keeps its value
        call.result(system.shatter(self, call.arg(0), call.arg(1), call.arg(2), call.arg(3)) ? 1 : 0);
    });
    commands.bind("set_vertex_tint", [&system](Call& call, Actor& self) {
        if (call.arg(0) != 1) {
            self.tint_active = 0;
        } else if (system.data(self).skin != nullptr) {
            self.tint_active = 1;
            self.vertex_tint_blend = low(call.arg(1) != 0 ? 1 : 0);
            self.vertex_tint = {low(call.arg(2) & 0xFF), low(call.arg(3) & 0xFF), low(call.arg(4) & 0xFF)};
            self.vertex_tint_amount = call.arg(5);
        }
    });
    commands.bind("set_tint", [](Call& call, Actor& self) {
        self.tint_color = (call.arg(0) & 0xFF) | (call.arg(1) & 0xFF) << 8 | (call.arg(2) & 0xFF) << 16;
        if ((call.arg(3) & 0xFF) != 0) self.tint_color |= 0x2000000;
    });
    commands.bind("set_light_color", [](Call& call, Actor& self) {
        for (int i = 0; i < 3; ++i) self.light_color[i] = static_cast<u8>(call.arg(i));
    });
}

void bind_body(CommandTable& commands) {
    commands.bind("set_gravity", [](Call& call, Actor& self) {
        self.gravity = low(call.arg(0));
        call.result(self.gravity);
    });
    commands.bind("set_drag", [](Call& call, Actor& self) {
        self.drag = {call.arg(0), call.arg(1), call.arg(2)};
        call.result(1);
    });
    commands.bind("set_body_size", [](Call& call, Actor& self) {
        self.width = low(call.arg(0));
        self.height = low(call.arg(1));
        self.depth = low(call.arg(2));
        call.result(1);
    });
    commands.bind("get_actor_flags", [](Call& call, Actor& self) { call.result(self.flags); });
    commands.bind("set_actor_flags", [](Call& call, Actor& self) { self.flags = call.arg(0); });

    const auto start_update = [](Actor& self) { self.update_kind = static_cast<s32>(ActorUpdate::Generic); };
    commands.bind("set_sense_flags", [start_update](Call& call, Actor& self) {
        start_update(self);
        self.sense_flags |= call.arg(0);
        call.result(self.sense_flags);
    });
    commands.bind("enable_sense_update", [start_update](Call& call, Actor& self) {
        start_update(self);
        call.result(0);
    });
    commands.bind("clear_sense_flags", [](Call& call, Actor& self) {
        self.sense_flags &= ~call.arg(0);
        call.result(self.sense_flags);
    });
    commands.bind("replace_sense_flags", [](Call& call, Actor& self) {
        self.sense_flags = call.arg(0);
        call.result(self.sense_flags);
    });

    // Points in the space of an actor or a bone.
    commands.bind("local_to_world", [](Call& call, Actor& self) {
        const Vec3i out = actor_point_to_world(call.world, self, {low(call.arg(0)), low(call.arg(1)), low(call.arg(2))},
                                               call.arg(3) != 0);
        call.out(0, out.x);
        call.out(1, out.y);
        call.out(2, out.z);
    });
    commands.bind("transform_bone_point", [](Call& call, Actor& self) {
        const Vec3i out = actor_point_to_world(call.world, self, {low(call.arg(1)), low(call.arg(2)), low(call.arg(3))},
                                               true, call.arg(0));
        call.out(1, out.x);
        call.out(2, out.y);
        call.out(3, out.z);
    });
    commands.bind("rotate_offset", [](Call&, Actor& self) {
        self.vector_a = apply_rotation(rot_matrix_zyx(self.rot), short_vector(self.vector_b));
    });
    commands.bind("add_velocity_along", [](Call& call, Actor& self) {
        add_rotated_forward(self.vel, {low(call.arg(0)), low((call.arg(1) + self.rot.y) & 0xFFF), 0}, call.arg(2));
        call.result(1);
    });
}

void bind_animation(CommandTable& commands, ActorSystem& system) {
    using Start = s32 (*)(World&, Actor&, s32);
    const auto bind_start = [&commands](std::string_view name, Start start) {
        commands.bind(name, [start](Call& call, Actor& self) {
            self.anim_once = low(call.arg(1));
            call.result(start(call.world, self, call.arg(0)));
        });
    };
    bind_start("set_anim", anim_set);
    bind_start("set_anim_now", anim_set_now);
    bind_start("restart_anim", anim_restart);
    commands.bind("play_anim_frames", [](Call& call, Actor& self) {
        call.result(anim_step(call.world, self, call.arg(0), call.arg(1), call.arg(2), call.arg(3), false));
    });
    commands.bind("push_anim", [](Call& call, Actor& self) { call.script.calls.push_back(self.anim_id); });
    commands.bind("pop_anim",
                  [](Call& call, Actor& self) { call.result(anim_restart(call.world, self, pop_call(call.script))); });
    commands.bind("wait_anim_started", [](Call& call, Actor& self) {
        if (self.anim_status == static_cast<s32>(AnimStatus::Blending)) call.wait();
    });
    commands.bind("wait_anim_finished", [&system](Call& call, Actor& self) {
        const bool moves = call.count() == 2;
        if (moves) self.forward_speed = low(call.arg(0));
        if (self.anim_status == static_cast<s32>(AnimStatus::Finished)) return;
        call.wait();
        const CharacterDef* character = system.character(self);
        if (!moves || character == nullptr) return;
        // A step forward at every blow.
        const s32 frame = self.anim_frame >> 8;
        for (const s16 entry : character->attack_frames) {
            const s32 blow = entry % 1000;
            if (blow <= 0) break;
            if (frame >= blow && frame < blow + 5) self.forward_speed = low(call.arg(1));
        }
    });

    commands.bind("wait_use_anim_set", [](Call& call, Actor& self) {
        const s32 result = anim_set_use(call.world, self, call.arg(0), call.arg(1));
        call.result(result);
        if (result == 0) call.wait();
    });
    commands.bind("select_player_anim_set", [](Call& call) {
        anim_set_request(call.world, call.player_slot(), call.arg(0), call.arg(1));
        call.result(1);
    });
    commands.bind("lock_player_anim_set",
                  [](Call& call) { call.result(anim_set_lock(call.world, call.player_slot(), call.arg(0), true)); });
    commands.bind("unlock_player_anim_set",
                  [](Call& call) { call.result(anim_set_lock(call.world, call.player_slot(), call.arg(0), false)); });
    commands.bind("is_player_anim_set_loaded",
                  [](Call& call) { call.result(anim_set_is_loaded(call.world, call.player_slot()) ? 1 : 0); });
}

// What an actor turns to and looks at: Actor::turn_target and its siblings.
void bind_turning(CommandTable& commands) {
    commands.bind("turn_to_player", [](Call& call, Actor& self) { self.turn_target = player_of(call).id; });
    commands.bind("turn_to_actor", [](Call& call, Actor& self) { self.turn_target = call.arg(0); });
    commands.bind("turn_to_point", [](Call& call, Actor& self) {
        self.turn_target = kTargetPoint;
        self.turn_point = {call.arg(0), call.arg(1), call.arg(2)};
    });
    commands.bind("turn_to_yaw", [](Call& call, Actor& self) {
        self.turn_target = kTargetAngles;
        if (call.count() == 1) {
            self.turn_point.y = call.arg(0);
        } else {
            self.turn_point.x = call.arg(0);
            self.turn_point.y = call.arg(1);
        }
    });
    commands.bind("turn_to_home", [](Call&, Actor& self) {
        self.turn_target = kTargetPoint;
        self.turn_point = self.home_pos;
    });
    commands.bind("turn_to_waypoint", [](Call& call, Actor& self) {
        const int step = call.arg(0);
        if (step < 0 || step >= 8) return;
        ActorLinks::Waypoint point;
        if (!actors(call.world).links().waypoint(self, self.waypoint_ids[step], point)) return;
        self.turn_target = kTargetPoint;
        self.turn_point = point.pos;
        // The height becomes the pitch to it.
        self.turn_point.y = (0x1400 - heading_of(self.pos.x - point.pos.x, self.pos.y - point.pos.y)) & 0xFFF;
    });
    commands.bind("push_turn_target", [](Call& call, Actor& self) {
        for (const s32 value : {self.turn_target, self.turn_point.x, self.turn_point.y, self.turn_point.z}) {
            call.script.calls.push_back(value);
        }
    });
    commands.bind("pop_turn_target", [](Call& call, Actor& self) {
        self.turn_point.z = pop_call(call.script);
        self.turn_point.y = pop_call(call.script);
        self.turn_point.x = pop_call(call.script);
        self.turn_target = pop_call(call.script);
    });
    commands.bind("set_turn_divisor", [](Call& call, Actor& self) { self.turn_divisor = call.arg(0); });
    commands.bind("set_look_divisor", [](Call& call, Actor& self) { self.look_divisor = call.arg(0); });
    commands.bind("set_look_bone", [](Call& call, Actor& self) { self.look_bone = call.arg(0); });
    commands.bind("set_second_look_bone", [](Call& call, Actor& self) { self.second_look_bone = call.arg(0); });
    commands.bind("look_at_player", [](Call& call, Actor& self) { self.look_target = player_of(call).id; });
    commands.bind("second_look_at_player",
                  [](Call& call, Actor& self) { self.second_look_target = player_of(call).id; });
    commands.bind("look_at_yaw", [](Call& call, Actor& self) {
        self.look_target = kTargetAngles;
        self.look_point.y = call.arg(0);
    });

    commands.bind("turn_angle_toward", [](Call& call) {
        const s32 step = wrap_mul(angle_difference(call.arg(1), call.arg(0)), call.arg(2)) / 0x1000;
        call.result(step != 0 ? (call.arg(0) + step) & 0xFFF : call.arg(1));
    });
    commands.bind("approach", [](Call& call) {
        const s32 from = call.arg(0), to = call.arg(1);
        const s32 step = call.arg(2) != 0 ? wrap_sub(to, from) / call.arg(2) : 0;
        call.result(step != 0 ? from + step : to);
    });
}

// The commands of CHARDEF work on the character begin_character() has made current.
void bind_characters(CommandTable& commands, ActorSystem& system) {
    const auto define = [&commands, &system](std::string_view name, void (*set)(Call&, CharacterDef&)) {
        commands.bind(name, [&system, set](Call& call) {
            if (CharacterDef* character = system.character(call.world.game().current_character)) set(call, *character);
        });
    };
    commands.bind("begin_character", [&system](Call& call) {
        call.world.game().current_character = system.create_character(call.name(0));
        call.result(call.world.game().current_character);
    });
    define("set_character_health", [](Call& call, CharacterDef& c) { c.health = low(call.arg(0)); });
    define("set_character_touch_damage", [](Call& call, CharacterDef& c) { c.touch_damage = low(call.arg(0)); });
    define("set_character_shot_damage", [](Call& call, CharacterDef& c) { c.shot_damage = low(call.arg(0)); });
    define("set_character_shot_spread",
           [](Call& call, CharacterDef& c) { c.shot_spread = static_cast<u8>(call.arg(0)); });
    define("set_character_anim_speed", [](Call& call, CharacterDef& c) { c.anim_speed = low(call.arg(0)); });
    define("set_character_blend_speed", [](Call& call, CharacterDef& c) { c.blend_speed = low(call.arg(0)); });
    define("set_character_view_angle",
           [](Call& call, CharacterDef& c) { c.view_angle = low(wrap_mul(call.arg(0), 4096) / 360); });
    define("set_character_view_range", [](Call& call, CharacterDef& c) { c.view_range = low(call.arg(0)); });
    define("set_character_touch_range", [](Call& call, CharacterDef& c) { c.touch_range = low(call.arg(0)); });
    define("set_character_active_range", [](Call& call, CharacterDef& c) { c.active_range = low(call.arg(0)); });
    define("set_character_gravity", [](Call& call, CharacterDef& c) { c.gravity = static_cast<u8>(call.arg(0)); });
    define("set_character_size",
           [](Call& call, CharacterDef& c) { c.size = {low(call.arg(0)), low(call.arg(1)), low(call.arg(2))}; });
    define("set_character_drag",
           [](Call& call, CharacterDef& c) { c.drag = {low(call.arg(0)), low(call.arg(1)), low(call.arg(2))}; });
    define("set_character_weapon", [](Call& call, CharacterDef& c) {
        CharacterWeapon& weapon = c.weapons[call.arg(0) >= 1 ? 1 : 0];
        weapon.kind = call.arg(1);
        weapon.muzzle = call.count() == 5 ? Vec3i{call.arg(2), call.arg(3), call.arg(4)} : Vec3i{};
    });
    define("set_character_attack_frames", [](Call& call, CharacterDef& c) {
        for (int i = 0; i < std::min(call.count(), 8); ++i)
            c.attack_frames[static_cast<std::size_t>(i)] = low(call.arg(i));
    });
    define("add_character_animation", [](Call& call, CharacterDef& c) {
        // The files count the frames from 1; the original keeps 12 bits of a number.
        const auto frame = [](s32 value) { return static_cast<s16>(static_cast<u16>(value) << 4) >> 4; };
        c.animations.push_back({call.arg(0) & 0xFF, frame(call.arg(1)) - 1, frame(call.arg(2)) - 1});
    });
    define("add_character_anim_sound", [](Call& call, CharacterDef& c) {
        const AnimSound sound{low(call.arg(0)), low(call.arg(1))};
        // Frame -1 stands first: the sound of the character's shots.
        if (sound.frame == AnimSound::kOfShots && !c.sounds.empty()) {
            c.sounds.front() = sound;
        } else {
            c.sounds.push_back(sound);
        }
    });
    define("add_character_body_part", [](Call& call, CharacterDef& c) {
        c.body_parts.push_back({low(call.arg(1)), low(call.arg(2)), low(call.arg(3)), low(call.arg(4))});
    });
    for (const char* name : {"no_operation_442", "no_operation_443", "no_operation_444"}) {
        commands.bind(name, [](Call&) {});
    }

    // Read by the characters' own scripts.
    commands.bind("exchange_character_anim_speed", [&system](Call& call, Actor& self) {
        CharacterDef* character = system.character(self);
        if (character == nullptr) return;
        s16& speed = call.arg(0) == 0 ? character->anim_speed : character->blend_speed;
        call.result(speed);
        speed = low(call.arg(1));
    });
    commands.bind("get_character_weapon", [&system](Call& call, Actor& self) {
        const CharacterDef* character = system.character(self);
        call.result(character != nullptr ? character->weapons[call.arg(0) >= 1 ? 1 : 0].kind : 0);
    });
    commands.bind("get_character_muzzle", [&system](Call& call, Actor& self) {
        const CharacterDef* character = system.character(self);
        const Vec3i muzzle = character != nullptr ? character->weapons[call.arg(0) >= 1 ? 1 : 0].muzzle : Vec3i{};
        call.out(1, muzzle.x);
        call.out(2, muzzle.y);
        call.out(3, muzzle.z);
    });
    commands.bind("get_body_part_color", [&system](Call& call, Actor& self) {
        const CharacterDef* character = system.character(self);
        const auto part = static_cast<std::size_t>(call.arg(0));
        call.result(character != nullptr && part < character->body_parts.size() ? character->body_parts[part].color
                                                                                : 0);
    });
}

}  // namespace

void register_actor_commands(World& world, ActorSystem& system) {
    CommandTable& commands = world.scripts().commands();
    bind_life(commands, system);
    bind_models(commands, system);
    bind_body(commands);
    bind_animation(commands, system);
    bind_turning(commands);
    bind_characters(commands, system);
}

}  // namespace blasto
