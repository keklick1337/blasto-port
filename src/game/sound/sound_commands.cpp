// The script commands of the sound part.
#include "game/script/commands.h"
#include "game/script/script_system.h"
#include "game/sound/sound_system.h"

namespace blasto {

void register_sound_commands(World& world) {
    SoundSystem& s = world.system<SoundSystem>();
    CommandTable& commands = world.scripts().commands();
    const auto bank = [](const Call& call, int index = 0) { return static_cast<u32>(call.arg(index)); };

    // --- Sounds that belong to an actor (460) or a tagged object (74) ---
    const auto start = [&s, bank](Call& call) {  // [8003CD20, 80080F54]
        const LoopSound* loop = s.start_loop(call.subject, bank(call), call.arg(1), call.arg(2));
        call.result(loop != nullptr ? loop->sound : -1);
    };
    const auto get = [&s](Call& call) {  // [8003CF2C, 80080FB0]
        const LoopSound* loop = s.find_loop(call.subject, call.arg(0));
        call.result(loop != nullptr ? loop->sound : 0);
    };
    const auto stop = [&s](Call& call) { s.stop_loop(call.subject, call.arg(0)); };  // [8003CDE8, 800810AC]
    commands.bind("start_loop_sound", start);
    commands.bind("start_attached_sound", start);
    commands.bind("get_loop_sound", get);
    commands.bind("get_attached_sound", get);
    commands.bind("stop_loop_sound", stop);
    commands.bind("stop_attached_sound", stop);
    commands.bind("stop_all_loop_sounds", [&s](Call& call) { s.stop_loops(call.subject); });  // [8003CDC4]
    commands.bind("set_loop_sound_volume", [&s](Call& call) {                                 // [8003D090]
        if (LoopSound* loop = s.find_loop(call.subject, call.arg(0))) loop->volume_percent = call.arg(1);
    });
    commands.bind("set_loop_sound_pitch", [&s](Call& call) {  // [8003D044]
        if (LoopSound* loop = s.find_loop(call.subject, call.arg(0))) loop->note_offset = call.arg(1);
    });
    commands.bind("move_attached_sound", [&s](Call& call) {  // [800810F4]
        const LoopSound* loop = s.find_loop(call.subject, call.arg(0));
        if (loop != nullptr) s.place_at({call.arg(1), call.arg(2), call.arg(3)}, loop->bank, loop->sound);
    });

    // --- Single sounds ---
    commands.bind("play_sound", [&s, bank](Call& call, Actor& actor) {  // [8003CEC0]
        if (call.world.player_slot_of(actor.self) < 0)
            s.play_on_actor(&actor, bank(call), call.arg(1));
        else
            s.play(bank(call), call.arg(1), kSoundDefault, kSoundKeep);
    });
    commands.bind("play_sound_at", [&s, bank](Call& call) {  // [80080FF8]
        s.play_at({call.arg(2), call.arg(3), call.arg(4)}, bank(call), call.arg(1));
    });
    commands.bind("play_global_sound", [&s, bank](Call& call) {  // [80078C70]
        s.play(bank(call), call.arg(1), kSoundDefault, kSoundKeep);
    });
    commands.bind("play_sound_with_volume", [&s, bank](Call& call) {  // [80078CA4]
        s.play(bank(call), call.arg(1), call.arg(2), kSoundKeep);
    });
    commands.bind("fade_sound_volume", [&s, bank](Call& call) {  // [80078D1C]
        s.fade_volume(bank(call), call.arg(1), call.arg(2), call.arg(3), call.arg(4));
    });
    commands.bind("get_sound_volume", [&s, bank](Call& call) {  // [80078D64]
        call.result(s.volume(bank(call), call.arg(1), static_cast<s16>(call.arg(2))));
    });
    commands.bind("stop_sound", [&s, bank](Call& call) { s.stop(bank(call), call.arg(1)); });  // [80078DA8]
    commands.bind("slide_sound_pitch", [&s, bank](Call& call) {                                // [800791C0]
        s.slide_note(bank(call), call.arg(1), call.arg(2), call.arg(3), call.arg(4));
    });
    commands.bind("get_sound_pitch", [&s, bank](Call& call) {  // [80079208]
        call.result(s.note(bank(call), call.arg(1), static_cast<s16>(call.arg(2))));
    });
    commands.bind("stop_all_sound_voices", [&s](Call&) { s.stop_all_voices(); });  // [8007987C]

    // --- Banks and music ---
    commands.bind("load_level_sounds", [&s](Call& call) { s.load_level_sounds(call.name(0).view()); });  // [80079810]
    commands.bind("get_main_sound_bank", [&s](Call& call) { call.result(static_cast<s32>(s.main_bank())); });
    commands.bind("get_ambient_sound_bank", [&s](Call& call) { call.result(static_cast<s32>(s.ambient_bank())); });
    commands.bind("get_enemy_sound_bank", [&s](Call& call) { call.result(static_cast<s32>(s.enemy_bank())); });
    commands.bind("play_music", [&s](Call& call) { s.play_music(call.name(0).view()); });      // [80079834]
    commands.bind("start_music", [&s](Call&) { s.start_music(); });                            // [80079138]
    commands.bind("fade_out_music", [&s](Call& call) { s.fade_out_music(call.arg(0, -1)); });  // [80077810]
    commands.bind("fade_in_music", [&s](Call& call) { s.fade_in_music(call.arg(0, -1)); });    // [800778C8]
    commands.bind("set_music_variable", [&s](Call& call) {                                     // [80078EB0]
        s.set_music_variable(call.arg(0), call.arg(1) & 0xFF);
    });

    // --- Voices ---
    commands.bind("play_player_hurt_voice", [&s](Call& call) {  // [800991C0]
        const Actor* body = call.world.actor(call.player().actor);
        s.voice_hurt(call.player_slot(), call.arg(0), body != nullptr ? body->health : 0);
    });
    commands.bind("play_first_teleport_line", [&s](Call& call) { s.voice_first_teleport(call.player_slot()); });
    commands.bind("play_enemy_voice", [&s](Call& call, Actor& actor) {  // [80099640]
        s.voice_enemy(call.player_slot(), actor, call.arg(0));
    });
    commands.bind("play_babe_comment", [&s](Call& call) { s.voice_babe_comment(call.player_slot(), call.arg(0)); });
    commands.bind("play_event_line", [&s](Call& call) {  // [8009B274]
        call.result(s.voice_event_line(call.player_slot(), call.arg(0), call.arg(1)));
    });
    commands.bind("play_babe_voice", [&s](Call& call) {  // [80099FAC]
        call.result(s.voice_babe(call.arg(0), {call.arg(1), call.arg(2), call.arg(3)}));
    });
    const auto point = [](const Call& call) { return Vec3i{call.arg(0), call.arg(1), call.arg(2)}; };
    commands.bind("play_beam_grunt", [&s, point](Call& call) { s.voice_beam_grunt(point(call)); });
    commands.bind("play_crystal_boss_voice", [&s, point](Call& call) { s.voice_crystal_boss(point(call)); });
    commands.bind("play_ant_wizard_voice", [&s, point](Call& call) { s.voice_ant_wizard(point(call)); });
    commands.bind("play_tiny_boss_voice", [&s, point](Call& call) {  // [8009A2D4]
        if (call.arg(3) == 0) {
            s.voice_tiny_boss(point(call));
        } else if (call.arg(3) == 1) {
            if (s.speech_playing()) s.stop_speech();
            call.result(-1);
        } else {
            s.play_on_actor(call.world.actor(call.subject), id4("bl01"), 0x3A);
        }
    });

    // --- Cut scenes ---
    commands.bind("play_cutscene",
                  [&s](Call& call) { call.result(s.play_cutscene(call.arg(0)) ? 1 : 0); });  // [8009858C]
    commands.bind("get_cutscene_actor", [&s](Call& call) {                                   // [800987AC]
        const auto slot = static_cast<u32>(call.arg(0));
        call.result(slot < s.cutscene_actors.size() ? s.cutscene_actors[slot] : EntityRef{});
    });
    commands.bind("set_cutscene_actor", [&s](Call& call) {  // [80098784]
        const auto slot = static_cast<u32>(call.arg(0));
        if (slot < s.cutscene_actors.size()) s.cutscene_actors[slot] = call.ref(1);
    });
    commands.bind("begin_cutscene_cues", [&s](Call& call) { s.begin_cutscene_cues(call.arg(0)); });
    commands.bind("add_cutscene_action", [&s](Call& call) {  // [8007C800]
        const s32 value = call.arg(1) | call.arg(2) << 5 | (call.arg(3) & 0x1FF) << 14 | call.arg(4) << 23;
        s.add_cutscene_cue({call.arg(0), 5, value});
    });
    commands.bind("add_cutscene_turn", [&s](Call& call) {  // [8007C968]
        s.add_cutscene_cue({call.arg(0), 5, 10 | (call.arg(1) & 0x1FF) << 5 | (call.arg(2) & 0x1FF) << 14});
    });
    commands.bind("add_cutscene_event", [&s](Call& call) {  // [8007CA34]
        s.add_cutscene_cue({call.arg(0), call.arg(1), call.arg(2)});
    });
    commands.bind("add_cutscene_negative_event", [&s](Call& call) {  // [8007CA90]
        s.add_cutscene_cue({call.arg(0), call.arg(1), -call.arg(2)});
    });
    commands.bind("add_cutscene_end_marker", [&s](Call& call) {  // [8007CAF4]
        s.add_cutscene_cue({call.arg(0), call.arg(1), 0xFFFF});
    });
    commands.bind("end_cutscene_cues", [](Call&) {});  // [8007CB48] the tables know their length
}

}  // namespace blasto
