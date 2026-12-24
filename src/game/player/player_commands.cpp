// The script commands of the players and their cameras.

#include "game/camera/camera.h"
#include "game/level/level_system.h"
#include "game/player/player_controller.h"
#include "game/script/script_system.h"

namespace blasto {
namespace {

constexpr s32 kBabes = 64;

Actor* camera_of(Call& call) { return call.world.actor(call.player().camera); }

s32 camera_mode_of(Call& call) {
    const Actor* camera = camera_of(call);
    return camera != nullptr ? camera->script_short_a : 0;
}

}  // namespace

void register_player_commands(World& world) {
    CommandTable& commands = world.scripts().commands();
    commands.bind("damage_self", [](Call& call, Actor& self) {
        damage_actor(call.world, self, call.count() >= 2 ? call.ref(1) : self.self, call.arg(0));
    });
    commands.bind("release_camera", [](Call& call) {
        call.result(camera_mode_of(call));
        release_camera(call.world, call.player_slot());
    });
    commands.bind("take_over_camera", [](Call& call, Actor& self) {
        call.result(camera_mode_of(call));
        if (Actor* camera = camera_of(call)) {
            camera->script_short_a = static_cast<s16>(CameraMode::Scripted);
            camera->object_a = self.self;
        }
    });
    commands.bind("clear_safe_positions",
                  [](Call& call) { PlayerController(call.world, call.player_slot()).clear_safe_positions(); });
    commands.bind("reset_safe_positions", [](Call& call) {
        PlayerController(call.world, call.player_slot()).reset_safe_positions();
        call.result(1);
    });
    commands.bind("get_self", [](Call& call) { call.result(call.subject); });
    commands.bind("reset_camera_speeds", [](Call& call) { reset_camera_speeds(call.world, call.player_slot()); });
    commands.bind("set_camera_speeds", [](Call& call) {
        set_camera_speeds(call.world, call.player_slot(), call.arg(0), call.arg(1), call.arg(2), call.arg(3));
    });
    commands.bind("reset_camera_offsets", [](Call& call) { reset_camera_offsets(call.world, call.player_slot()); });
    commands.bind("set_camera_offsets", [](Call& call) {
        call.result(call.player().camera_pitch);
        set_camera_offsets(call.world, call.player_slot(), call.arg(0), call.arg(1), call.arg(2), call.arg(4));
    });
    commands.bind("get_babe_saved", [](Call& call) {
        const s32 babe = call.arg(0);
        call.result(babe >= 0 && babe < kBabes ? call.world.game().babe_states[babe] : 0);
    });
    commands.bind("set_babe_saved", [](Call& call) {
        const s32 babe = call.arg(0);
        if (babe >= 0 && babe < kBabes) call.world.game().babe_states[babe] = static_cast<u8>(call.arg(1));
        levels(call.world).count_objectives();
        call.result(call.arg(1));
    });
    commands.bind("request_game_exit",
                  [](Call& call) { request_game_exit(call.world, call.player_slot(), call.arg(0)); });
    commands.bind("end_game_over", [](Call& call) {
        const int slot = call.player_slot();
        s32& reason = call.world.system<PlayerSystem>().body(slot).exit_reason;
        respawn_player(call.world, slot, reason);
        reason = 0;
    });
    commands.bind("shake_camera", [](Call& call) {
        // The earth shakes for everybody.
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            call.world.system<PlayerSystem>().body(slot).camera_shake = call.arg(0);
        }
        call.world.emit(EventType::ShakeCamera).args[0] = call.arg(0);
    });
}

}  // namespace blasto
