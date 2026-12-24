#include "sound/sound_world.h"

#include <algorithm>

using namespace blasto;
using namespace blasto::test;

namespace {

constexpr u32 kAmfx = id4("amfx");
constexpr u32 kBl01 = id4("bl01");

void run(World& world, int ticks) {
    for (int i = 0; i < ticks; ++i) world.tick({});
}

// The first sound of a bank with this kind.
s32 first_of(const SoundSystem& sounds, u32 bank, SoundKind kind) {
    for (const LoadedBank& loaded : sounds.banks()) {
        if (loaded.id != bank) continue;
        for (std::size_t i = 0; i < loaded.sounds.size(); ++i) {
            if (loaded.sounds[i].kind == static_cast<u8>(kind) && loaded.sounds[i].alias == 0)
                return static_cast<s32>(i);
        }
    }
    return -1;
}

}  // namespace

SH_TEST(banks_follow_the_level) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    SH_CHECK(sounds.play(kAmfx, 0) == -1);
    sounds.load_level_sounds("SPORT1");
    SH_CHECK(sounds.main_bank() == kAmfx);
    SH_CHECK(sounds.enemy_bank() == id4("en01"));
    SH_CHECK(sounds.ambient_bank() == id4("am01"));
    SH_CHECK(sounds.reverb().on == 1 && sounds.reverb().type == 1 && sounds.reverb().depth == 25);
    SH_CHECK(sounds.play(kAmfx, 0) == 0);
    SH_CHECK(sounds.play(kAmfx, 1000) == -1);
    sounds.load_level_sounds("DESERT1");
    SH_CHECK(sounds.enemy_bank() == id4("en03"));
    SH_CHECK(sounds.play(id4("en01"), 9) == -1);
    sounds.load_level_sounds("NOWHERE");
    SH_CHECK(sounds.enemy_bank() == id4("en03"));
    // Every alias found its target.
    for (const LevelSounds& level : sounds.levels()) {
        sounds.load_level_sounds(level.level);
        for (int slot = 0; slot < SoundSystem::kBankSlots; ++slot) {
            const LoadedBank& bank = sounds.banks()[static_cast<std::size_t>(slot)];
            for (std::size_t i = 0; i < bank.sounds.size(); ++i) {
                if (bank.sounds[i].alias == 0 || bank.sounds[i].kind != bank.sounds[i].alias) continue;
                // Five levels have banks that are too short for an alias of another one: such a sound stays silent.
                const BankSound& alias = sounds.bank_data(slot)->sounds[i];
                const auto target = static_cast<std::size_t>(alias.alias_target);
                SH_CHECK(alias.alias_index >= sounds.banks()[target].sounds.size());
            }
        }
    }
}

SH_TEST(tracked_sound_plays_until_it_is_stopped) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    const s32 number = first_of(sounds, kBl01, SoundKind::Tracked);
    SH_CHECK(number >= 0);
    SH_CHECK(sounds.play(kBl01, number, 100, 90) == number);
    SH_CHECK(sounds.play(kBl01, number, 50) == -1);  // only takes the volume
    SH_CHECK(sounds.volume(kBl01, number) == 50);
    sounds.fade_volume(kBl01, number, 110, 30);
    run(world, 31);
    SH_CHECK(sounds.volume(kBl01, number) == 110);
    sounds.slide_note(kBl01, number, 70, 0);
    sounds.slide_note(kBl01, number, 60, 20);
    run(world, 40);
    SH_CHECK(sounds.note(kBl01, number) == 60);
    sounds.fade_volume(kBl01, number, kSoundFadeAndStop, 10);
    run(world, 12);
    SH_CHECK(sounds.play(kBl01, number, kSoundDefault) == number);
}

SH_TEST(place_makes_volume_and_pan) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    connect_player(world);
    run(world, 1);
    SH_CHECK(sounds.bearing(0, {0, 0, 1000}) == 0);
    SH_CHECK(sounds.bearing(0, {1000, 0, 0}) == 90);
    SH_CHECK(sounds.bearing(0, {0, 0, -1000}) == 180);
    SH_CHECK(sounds.bearing(0, {-1000, 0, 0}) == 270);
    SH_CHECK(sounds.attenuate(0, 100) == 100);
    SH_CHECK(sounds.attenuate(8000 * 8000, 100) < sounds.attenuate(6000 * 6000, 100));
    sounds.play_at({6000, 0, 0}, kAmfx, 0);
    const Event& event = world.events().back();
    SH_CHECK(event.type == EventType::PlaySound && event.bank == kAmfx && event.args[0] == 0);
    SH_CHECK(event.args[1] == sounds.attenuate(6000 * 6000, sounds.volume(kAmfx, 0, kSoundDefault)));
    SH_CHECK(event.args[2] == 90);
}

SH_TEST(loop_sounds_end_with_their_owner) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    connect_player(world);
    Actor& machine = world.create_actor();
    const EntityRef owner = machine.self;
    machine.pos = {3000, 0, 0};
    const s32 number = first_of(sounds, kBl01, SoundKind::Tracked);
    const LoopSound* loop = sounds.start_loop(owner, kBl01, number, 7);
    SH_CHECK(loop != nullptr && loop->sound == number);
    SH_CHECK(sounds.start_loop(owner, kBl01, number, 7) == sounds.find_loop(owner, 7));
    SH_CHECK(sounds.start_loop(owner, kBl01, number, 8) == nullptr);  // plays already
    run(world, 2);
    SH_CHECK(sounds.loops().size() == 1);
    world.remove_actor(machine);
    for (int i = 0; i < 10; ++i) {
        Actor* actor = world.actor(owner);
        if (actor == nullptr || world.advance_removal(*actor)) break;
    }
    SH_CHECK(world.actor(owner) == nullptr);
    SH_CHECK(sounds.loops().empty());
    SH_CHECK(sounds.play(kBl01, number) == number);
}

SH_TEST(speech_lasts_as_long_as_the_line) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    connect_player(world);
    for (const s32 line : {0, 50, 200, 341}) {
        SH_CHECK(sounds.play_speech(kSpeechDialog, line));
        int ticks = 0;
        while (sounds.speech_playing() && ticks < 3000) {
            run(world, 1);
            ++ticks;
        }
        const double seconds = sounds.speech_line(kSpeechDialog, line)->sectors / 150.0;
        SH_CHECK(ticks / 30.0 >= seconds && ticks / 30.0 < seconds + 0.5);
    }
    // The line after one that allows it waits; otherwise it is lost.
    sounds.play_speech(kSpeechDialog, 0, 127, 0, true);
    sounds.play_speech(kSpeechDialog, 5);
    SH_CHECK(sounds.speech().line == 0 && sounds.speech().queue.size() == 1);
    run(world, 60);
    SH_CHECK(sounds.speech().line == 5);
    sounds.stop_speech();
    SH_CHECK(!sounds.speech_playing());
}

SH_TEST(hero_does_not_repeat_himself) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    connect_player(world);
    std::vector<s32> said;
    for (int i = 0; i < 7; ++i) {
        SH_CHECK(sounds.voice_event_line(0, 0x32, 0) >= 0);
        said.push_back(sounds.speech().line);
        run(world, 200);
    }
    std::sort(said.begin(), said.end());
    SH_CHECK(std::unique(said.begin(), said.end()) == said.end());
    SH_CHECK(sounds.voice_event_line(0, 0x32, 2048) == -1);  // looks the other way
}

SH_TEST(cut_scene_reaches_its_cues) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    connect_player(world);
    sounds.load_level_sounds("SPORT1");
    sounds.play_music("SPORT1");
    const s32 full = sounds.music_sound()->volume;
    sounds.begin_cutscene_cues(1);
    sounds.add_cutscene_cue({100, 5, 1});
    sounds.add_cutscene_cue({100, 5, 2});
    sounds.add_cutscene_cue({1000000, 1, 3});  // after the end: raised when the voice is over
    SH_CHECK(sounds.play_cutscene(1));
    run(world, 12);
    SH_CHECK(sounds.cutscene_playing());
    SH_CHECK(sounds.music_sound()->volume < full);
    int ticks = 0;
    while (sounds.cutscene_playing() && ticks < 20000) run(world, 1), ++ticks;
    SH_CHECK(ticks > 100 && ticks < 20000 && !sounds.speech_playing());
    run(world, 120);
    SH_CHECK(sounds.music_sound()->volume == full);
}

SH_TEST(music_fades_and_starts) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    connect_player(world);
    sounds.load_level_sounds("SPORT1");
    sounds.load_music("SPORT1");
    SH_CHECK(sounds.music().loaded == 1 && sounds.music().playing == 0);
    sounds.start_music();
    SH_CHECK(sounds.music().started == 1 && sounds.music().serial == 1);
    SH_CHECK(sounds.music_sound()->volume == sounds.music_sound()->default_volume);
    sounds.fade_out_music(30);
    run(world, 200);
    SH_CHECK(sounds.music_sound()->volume == 0);
    sounds.play_music("SPORT1");
    run(world, 200);
    SH_CHECK(sounds.music_sound()->volume == sounds.music_sound()->default_volume);
    SH_CHECK(sounds.music().serial == 1);
    sounds.play_music("DESRTANT");
    SH_CHECK(sounds.music().serial == 2 && sounds.music().sound == 1);
    world.game().paused = 1;
    run(world, 1);
    SH_CHECK(sounds.music().paused == 1 && sounds.effects_paused());
    world.game().paused = 0;
    run(world, 1);
    SH_CHECK(sounds.music().paused == 0);
}

SH_TEST(danger_follows_the_enemies) {
    World world(sound_files());
    SoundSystem& sounds = world.system<SoundSystem>();
    connect_player(world);
    world.create_level(0);
    GameState& game = world.game();
    game.danger_distance_min = 1800;
    game.danger_distance_max = 11500;
    game.danger_enemy_count = 4;
    Actor& enemy = world.create_actor();
    const EntityRef ref = enemy.self;
    enemy.collision_kind = 2;
    enemy.health = 100;
    enemy.player_distance_squared = 1000 * 1000;
    run(world, 1);
    SH_CHECK(sounds.near_enemies() == 1 && sounds.music().danger == 25);
    if (Actor* a = world.actor(ref)) a->health = 0;
    run(world, 200);
    SH_CHECK(sounds.near_enemies() == 0 && sounds.music().danger == 0);
}

SH_TEST(stored_sounds_go_on_the_same) {
    const auto play = [](World& world, int from, int to) {
        SoundSystem& sounds = world.system<SoundSystem>();
        for (int i = from; i < to; ++i) {
            if (i % 7 == 0) sounds.play_at({i * 50, 0, 900}, kAmfx, i % 40);
            if (i % 31 == 0) sounds.voice_event_line(0, 0x32, 0);
            if (i % 11 == 0) sounds.voice_hurt(0, 0xC, 100);
            if (i == 40) sounds.fade_out_music();
            if (i == 90) sounds.play_music("CITY1");
            run(world, 1);
        }
    };
    World a(sound_files());
    connect_player(a);
    a.system<SoundSystem>().load_level_sounds("SPORT1");
    a.system<SoundSystem>().play_music("SPORT1");
    play(a, 0, 100);
    const std::vector<u8> stored = a.save_state();
    World b(sound_files());
    SH_CHECK(b.load_state(stored));
    SH_CHECK(a.hash() == b.hash());
    play(a, 100, 400);
    play(b, 100, 400);
    SH_CHECK(a.hash() == b.hash());
    SH_CHECK(b.system<SoundSystem>().play(kAmfx, 0) == 0);
}
