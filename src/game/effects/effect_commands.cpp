#include "game/effects/effects.h"
#include "game/level/level_system.h"
#include "game/script/commands.h"
#include "game/script/script_system.h"

namespace blasto {

namespace {

Vec3i position(const Call& call, int first) { return {call.arg(first), call.arg(first + 1), call.arg(first + 2)}; }

void bind_emitters(CommandTable& commands, Effects& effects) {
    commands.bind("create_emitter", [&effects](Call& call) {
        call.result(effects.create_emitter(call.arg(0), position(call, 1), call.arg(4), call.arg(5)));
    });
    commands.bind("set_emitter_color", [&effects](Call& call) {
        effects.set_emitter_color(call.arg(0), call.arg(1), call.arg(2), call.arg(3));
    });
    commands.bind("set_emitter_pos",
                  [&effects](Call& call) { effects.set_emitter_pos(call.arg(0), position(call, 1)); });
    commands.bind("set_emitter_frames_left",
                  [&effects](Call& call) { effects.set_emitter_frames_left(call.arg(0), call.arg(1)); });
}

void bind_billboards(CommandTable& commands, Effects& effects) {
    commands.bind("create_billboard", [&effects](Call& call) {
        call.result(
            effects.create_billboard(call.arg(0), position(call, 1), call.arg(4) != 0 ? call.subject : EntityRef{}));
    });
    commands.bind("set_billboard_size", [&effects](Call& call) {
        call.result(effects.set_billboard_size(call.arg(0), call.arg(1)) ? 1 : 0);
    });
    commands.bind("get_billboard_size", [&effects](Call& call) { call.result(effects.billboard_size(call.arg(0))); });
    commands.bind("set_billboard_pos", [&effects](Call& call) {
        call.result(effects.set_billboard_pos(call.arg(0), position(call, 1)) ? 1 : 0);
    });
    commands.bind("get_billboard_pos", [&effects](Call& call) {
        const Billboard* billboard = effects.billboard(call.arg(0));
        call.result(billboard != nullptr ? 1 : 0);
        if (billboard == nullptr) return;
        call.out(1, billboard->pos.x);
        call.out(2, billboard->pos.y);
        call.out(3, billboard->pos.z);
    });
    commands.bind("set_billboard_color", [&effects](Call& call) {
        call.result(effects.set_billboard_color(call.arg(0), call.arg(1), call.arg(2), call.arg(3)) ? 1 : 0);
    });
    commands.bind("set_billboard_depth_bias", [&effects](Call& call) {
        call.result(effects.set_billboard_depth_bias(call.arg(0), call.arg(1)) ? 1 : 0);
    });
    commands.bind("set_billboard_hidden", [&effects](Call& call) {
        call.result(effects.set_billboard_hidden(call.arg(1), static_cast<s16>(call.arg(0)) != 0) ? 1 : 0);
    });
    commands.bind("set_billboards_hidden", [&effects](Call& call) {
        call.result(effects.set_billboards_hidden(call.arg(1), static_cast<s16>(call.arg(0)) != 0) ? 1 : 0);
    });
    commands.bind("stop_billboard_animation", [&effects](Call& call) {
        effects.set_billboard_stopped(call.arg(0), static_cast<s16>(call.arg(1)) != 0);
    });
    commands.bind("is_billboard_ended", [&effects](Call& call) { call.result(effects.billboard_ending(call.arg(0))); });
    commands.bind("destroy_billboard", [&effects](Call& call) { effects.destroy_billboard(call.arg(0)); });
    commands.bind("destroy_billboards", [&effects](Call& call) { effects.destroy_billboards(call.arg(0)); });
    commands.bind("blend_light_colors", [&effects](Call& call) {
        effects.blend_light_colors(static_cast<u32>(call.arg(0)), static_cast<u32>(call.arg(1)), call.arg(2),
                                   call.arg(3), call.arg(4));
    });
}

void bind_screen(CommandTable& commands, Effects& effects) {
    commands.bind("create_vortex_sprite", [&effects](Call& call) {
        const s32 handle = effects.create_screen_sprite("VORTEX");
        ScreenSprite& sprite = *effects.screen_sprite(handle);
        sprite.slot = static_cast<s8>(call.player_slot());
        sprite.depth = 0x79B;
        sprite.flags = kSpriteAdd | kSpriteTurned;
        call.result(handle);
    });
    // [8008A2D0]
    commands.bind("place_vortex_sprite", [&effects](Call& call) {
        ScreenSprite* sprite = effects.screen_sprite(call.arg(0));
        if (sprite == nullptr) return;
        const s32 half = call.arg(1) >> 1;
        const u32 color = static_cast<u32>(call.arg(3));
        sprite->angle = static_cast<s16>(call.arg(2));
        sprite->x = static_cast<s16>(256 - half);
        sprite->y = static_cast<s16>(120 - half);
        sprite->width = sprite->height = static_cast<s16>(call.arg(1));
        sprite->pivot_x = sprite->pivot_y = static_cast<s16>(half);
        sprite->color = {static_cast<u8>(color), static_cast<u8>(color >> 8), static_cast<u8>(color >> 16)};
    });
    commands.bind("destroy_screen_sprite", [&effects](Call& call) { effects.destroy_screen_sprite(call.arg(0)); });
    commands.bind("draw_screen_color", [&effects](Call& call) {
        effects.tint_screen(call.player_slot(),
                            {static_cast<u8>(call.arg(0)), static_cast<u8>(call.arg(1)), static_cast<u8>(call.arg(2))},
                            call.arg(3) != 0);
    });
    commands.bind("show_lives", [&effects](Call& call) { effects.show_lives(call.player_slot(), call.arg(0)); });
    commands.bind("show_air_bar", [&effects](Call& call) { effects.show_air(call.player_slot()); });
    commands.bind("show_boss_health", [&effects](Call& call) { effects.show_boss_health(call.arg(0), call.arg(1)); });
}

void bind_actors(CommandTable& commands, Effects& effects) {
    commands.bind("draw_steam_jet", [&effects](Call& call, Actor& actor) {
        call.result(effects.draw_steam_jet(actor, call.arg(0) != 0));
    });
    commands.bind("draw_jetpack_flames", [&effects](Call&, Actor& actor) { effects.draw_jetpack_flames(actor); });
    commands.bind("draw_jet_flame", [&effects](Call& call, Actor& actor) {
        effects.draw_jet_flame(
            actor, call.arg(0),
            {static_cast<s16>(call.arg(1)), static_cast<s16>(call.arg(2)), static_cast<s16>(call.arg(3))});
    });
}

}  // namespace

void Effects::blend_light_colors(u32 from, u32 to, s32 value, s32 range, s32 lights) {
    if (range == 0) return;
    const s32 part = static_cast<s32>(static_cast<u32>(value) << 12) / range;
    const auto channel = [&](int shift) {
        const s32 start = static_cast<s32>((from >> shift) & 0xFF);
        const s32 end = static_cast<s32>((to >> shift) & 0xFF);
        return start + (wrap_mul(end - start, part) >> 12);
    };
    const s32 r = channel(24), g = channel(16), b = channel(8);
    const s32 growth = (part * 15) >> 12;
    const s32 first = lights & 0xFF, second = (lights >> 8) & 0xFF, third = (lights >> 16) & 0xFF;
    set_billboard_size(first, growth + 0x19);
    set_billboard_size(second, growth + 7);
    set_billboard_size(third, growth + 0xA);
    set_billboard_color(first, r, g, b);
    set_billboard_color(second, r >> 1, g >> 1, b >> 1);
    set_billboard_color(third, g, r, b);
}

void register_effects(World& world) {
    Effects& effects = world.add_system<Effects>(world);
    CommandTable& commands = world.scripts().commands();
    bind_emitters(commands, effects);
    bind_billboards(commands, effects);
    bind_screen(commands, effects);
    bind_actors(commands, effects);
    register_fan(world);
    // Contacts and what follows it are left out while the game is paused.
    world.on_phase(Phase::Atmosphere, [&effects](World&) { effects.begin_tick(); });
    world.on_phase(Phase::Picture, [&effects](World&) { effects.end_picture(); });
    world.on_phase(Phase::Contacts, [&effects](World&) { effects.begin_tick(); });
    world.on_phase(Phase::Effects, [&effects](World&) { effects.update(); });
    if (LevelSystem* level = world.find_system<LevelSystem>()) {
        level->on_moment(LevelSystem::Moment::Leave, [&effects](World&) {
            effects.clear_billboards();
            effects.clear_emitters();
        });
    }
    // [part of 8003FBF8]
    world.on_actor_freed([&effects](World&, Actor& actor) {
        effects.destroy_billboards(actor.billboards);
        effects.destroy_billboard(actor.shadow);
    });
}

}  // namespace blasto
