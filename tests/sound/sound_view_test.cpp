#include "sound/sound_world.h"
#include "view/sound/sound_view.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

using namespace blasto;
using namespace blasto::test;
using view::Stereo;

namespace {

constexpr u32 kAmfx = id4("amfx");
constexpr std::size_t kFramesPerTick = 1470;

struct Listener {
    explicit Listener(const DataSource& files) : view(mixer, files.read) {
        mixer.set_group_volume(sh::audio::Group::Effects, 0.87f);  // as the program begins
        mixer.set_group_volume(sh::audio::Group::Music, 0.87f * 0.87f);
    }
    sh::audio::Mixer mixer;
    view::SoundView view;
    std::vector<std::int16_t> heard;

    void after_tick(const World& world) {
        view.after_tick(world);
        render();
    }
    void render() {
        mixer.prefetch();
        const std::size_t at = heard.size();
        heard.resize(at + kFramesPerTick * 2);
        mixer.render(heard.data() + at, kFramesPerTick);
    }
    // Loudness of the ticks from .. to.
    double rms(int from, int to) const {
        double sum = 0.0;
        const std::size_t first = static_cast<std::size_t>(from) * kFramesPerTick * 2;
        const std::size_t last = std::min(static_cast<std::size_t>(to) * kFramesPerTick * 2, heard.size());
        for (std::size_t i = first; i < last; ++i) sum += static_cast<double>(heard[i]) * heard[i];
        return last > first ? std::sqrt(sum / static_cast<double>(last - first)) : 0.0;
    }
};

// A sound that the simulation follows and that goes on until it is stopped.
s32 endless_sound(const World& world, view::SoundPlayer& player) {
    const auto& sounds = *world.find_system<SoundSystem>();
    for (int slot = 0; slot < SoundSystem::kBankSlots; ++slot) {
        const LoadedBank& bank = sounds.banks()[static_cast<std::size_t>(slot)];
        if (bank.id != kAmfx) continue;
        for (std::size_t i = 0; i < bank.sounds.size(); ++i) {
            const SoundState& sound = bank.sounds[i];
            if (sound.kind == static_cast<u8>(SoundKind::Tracked) && sound.alias == 0 && sound.volume > 40 &&
                player.loops(*sounds.bank_data(slot), sound.program, sound.note)) {
                return static_cast<s32>(i);
            }
        }
    }
    return -1;
}

s32 endless_sound(const World& world, const DataSource& files) {
    sh::audio::Mixer mixer;
    view::SoundPlayer player(mixer, files.read);
    return endless_sound(world, player);
}

class NoteList final : public view::VoiceOutput {
public:
    struct Note {
        int step, sample, note, pitch;
        Stereo volume;
        bool operator==(const Note&) const = default;
    };
    int step = 0;
    std::vector<Note> notes;
    u64 start(const view::VoiceStart& v) override {
        notes.push_back({step, v.tone->sample, v.note, v.pitch, v.volume});
        return notes.size();
    }
    void set_volume(u64, const Stereo&) override {}
    void set_pitch(u64, s32) override {}
    void release(u64) override {}
};

}  // namespace

// The numbers are those of the original's function at the same arguments.
SH_TEST(place_as_the_console) {
    SH_CHECK(view::place(0, 90, 127, false) == (Stereo{0, 0}));
    SH_CHECK(view::place(100, 0, 127, false) == (Stereo{100, 100}));
    SH_CHECK(view::place(100, 90, 127, false).right == 100);
    SH_CHECK(view::place(100, 90, 127, false).left == 1);  // never quite silent
    SH_CHECK(view::place(100, 270, 127, false).left == 100);
    SH_CHECK(view::place(100, 180, 127, false) == (Stereo{75, 75}));
    SH_CHECK(view::place(100, 180, 127, true) == (Stereo{95, 95}));
    SH_CHECK(view::place(127, 0, 110, false) == (Stereo{110, 110}));
}

// The first notes of a level's music as the original's chip got them: the pitches and both volumes.
SH_TEST(music_plays_the_notes_of_the_original) {
    const DataSource files = sound_files();
    const auto levels = read_level_sounds(files.read);
    const auto row = std::ranges::find(levels, "SPORT1", &LevelSounds::level);
    SH_CHECK(row != levels.end());
    if (row == levels.end()) return;
    const auto bank = read_sound_bank(files.read, row->music_bank);
    const auto track = read_music(files.read, row->music);
    SH_CHECK(bank != nullptr && track != nullptr);
    if (bank == nullptr || track == nullptr) return;
    const BankSound& entry = bank->sounds.at(static_cast<std::size_t>(row->first_sound));
    NoteList list;
    view::MusicPlayer music(list);
    music.set_volume(view::place(entry.volume, entry.pan, 110, false), false);
    music.play(bank, track, std::max(entry.sequence, 0), entry.program);
    for (; list.step < 590; ++list.step) music.step();
    const std::vector<NoteList::Note> original = {
        {96, 34, 36, 341, {1423, 2011}},  {96, 34, 48, 683, {1423, 2011}}, {135, 31, 55, 2048, {2206, 3118}},
        {504, 2, 61, 562, {562, 2052}},   {566, 5, 48, 1975, {971, 971}},  {571, 6, 60, 512, {3069, 3069}},
        {586, 41, 72, 742, {2120, 2120}},
    };
    SH_CHECK(list.notes == original);
    music.stop();
    SH_CHECK(!music.playing());
}

SH_TEST(tracked_sound_is_heard_until_it_stops) {
    const DataSource files = sound_files();
    World world(files);
    connect_player(world);
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    const s32 number = endless_sound(world, files);
    SH_CHECK(number >= 0);
    Listener listener(files);
    for (int tick = 0; tick < 150; ++tick) {
        if (tick == 10) sounds.play(kAmfx, number);
        if (tick == 60) sounds.stop(kAmfx, number);
        world.tick({});
        listener.after_tick(world);
        if (tick == 5) SH_CHECK(listener.mixer.voices() == 0);
        if (tick == 59) SH_CHECK(listener.mixer.voices() > 0);
    }
    SH_CHECK(listener.rms(0, 10) == 0.0);
    SH_CHECK(listener.rms(20, 60) > 50.0);
    SH_CHECK(listener.mixer.voices() == 0);
    SH_CHECK(listener.rms(140, 150) < 2.0);  // the last of the reverb
}

SH_TEST(speech_is_heard_as_long_as_the_simulation_says) {
    const DataSource files = sound_files();
    World world(files);
    connect_player(world);
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    Listener listener(files);
    sounds.play_speech(kSpeechDialog, 142);
    int said = 0, heard = 0;
    for (int tick = 0; tick < 300; ++tick) {
        world.tick({});
        listener.after_tick(world);
        if (sounds.speech().playing != 0) ++said;
        if (listener.view.player().speech_playing()) heard = tick + 1;
    }
    SH_CHECK(said > 20);
    // The game counts in steps of 32 sectors and notices the end one step later, 337 .. 381 in the original.
    SH_CHECK(said == 44);
    SH_CHECK(heard <= said && heard >= said - 13);
    SH_CHECK(listener.rms(0, said) > 100.0);
}

// A minute of a level: music, steps, shots, a machine, enemies that come near, lines, the pause.
SH_TEST(minute_of_a_level) {
    const DataSource files = sound_files();
    constexpr int kPause = 1200, kResume = 1290, kEnd = 1800;
    const auto play = [&](std::vector<std::int16_t>& out, bool look) {
        World world(files);
        Actor& body = connect_player(world);
        SoundSystem& sounds = world.system<SoundSystem>();
        sounds.load_level_sounds("SPORT1");
        sounds.play_music("SPORT1");
        const s32 machine = endless_sound(world, files);
        Listener listener(files);
        for (int tick = 0; tick < kEnd; ++tick) {
            world.game().paused = tick >= kPause && tick < kResume ? 1 : 0;
            if (world.game().paused == 0) {
                if (tick % 11 == 0) sounds.play_footstep(&body, kAmfx, 0);
                if (tick % 40 == 0) sounds.play_at({tick * 3 - 2000, 0, 900}, kAmfx, 3);
                if (tick % 200 == 0) sounds.play_speech(kSpeechDialog, tick / 20);
                if (tick == 300) sounds.play(kAmfx, machine);
                if (tick == 500) sounds.stop(kAmfx, machine);
                if (tick == 900) sounds.fade_out_music();
                if (tick == 1100) sounds.fade_in_music();
            }
            world.tick({});
            listener.after_tick(world);
        }
        out = std::move(listener.heard);
        if (!look) return;
        listener.heard = out;
        for (int second = 1; second < kEnd / 30; ++second) {
            const bool still = second * 30 >= kPause + 30 && second * 30 < kResume;
            const double rms = listener.rms(second * 30, second * 30 + 30);
            if (still) {
                SH_CHECK(rms < 5.0);
            } else if (second < kPause / 30 && second * 30 < 900) {
                SH_CHECK(rms > 20.0);
            }
        }
        const auto clipped = std::ranges::count_if(out, [](std::int16_t s) { return s == 32767 || s == -32768; });
        SH_CHECK(clipped == 0);
    };
    std::vector<std::int16_t> a, b;
    play(a, true);
    play(b, false);
    SH_CHECK(a == b);
}

SH_TEST(stored_state_is_heard_again) {
    const DataSource files = sound_files();
    World a(files);
    connect_player(a);
    SoundSystem& sounds = a.system<SoundSystem>();
    sounds.load_level_sounds("SPORT1");
    sounds.play_music("SPORT1");
    const s32 machine = endless_sound(a, files);
    sounds.play(kAmfx, machine);
    Listener listener(files);
    for (int tick = 0; tick < 100; ++tick) {
        if (tick == 90) sounds.play_speech(kSpeechDialog, 142);
        a.tick({});
        listener.after_tick(a);
    }
    const std::vector<u8> stored = a.save_state();

    // Another level is heard in between; nothing of it stays.
    World b(files);
    connect_player(b);
    b.system<SoundSystem>().load_level_sounds("DESERT1");
    b.system<SoundSystem>().play_music("DESERT1");
    Listener other(files);
    for (int tick = 0; tick < 60; ++tick) {
        b.tick({});
        other.after_tick(b);
    }
    other.view.reset();
    other.render();
    other.render();
    SH_CHECK(other.mixer.voices() == 0);
    SH_CHECK(!other.view.player().speech_playing());
    SH_CHECK(b.load_state(stored));
    b.tick({});
    other.after_tick(b);
    SH_CHECK(other.mixer.voices() > 0);  // the machine
    SH_CHECK(other.view.player().speech_playing());
    SH_CHECK(other.view.player().music_sections() != 0);
}

// The device's thread mixes while the game goes on; for the thread sanitizer.
SH_TEST(mixing_on_another_thread) {
    const DataSource files = sound_files();
    sh::audio::Mixer mixer;
    view::SoundView view(mixer, files.read);
    std::atomic<bool> quit{false};
    std::thread device([&] {
        std::array<std::int16_t, 1024> block{};
        while (!quit) mixer.render(block.data(), 512);
    });
    World world(files);
    connect_player(world);
    SoundSystem& sounds = world.system<SoundSystem>();
    sounds.load_level_sounds("CITY1");
    sounds.play_music("CITY1");
    for (int tick = 0; tick < 600; ++tick) {
        if (tick % 5 == 0) sounds.play_at({tick * 3 - 900, 0, 900}, kAmfx, tick % 60);
        if (tick % 100 == 0) sounds.play_speech(kSpeechDialog, tick / 10);
        if (tick % 37 == 0) sounds.stop_all_voices();
        if (tick == 300) view.reset();
        if (tick == 400) {
            sounds.load_level_sounds("DESERT1");
            sounds.play_music("DESERT1");
        }
        world.game().paused = tick / 50 % 7 == 3 ? 1 : 0;
        world.tick({});
        view.after_tick(world);
    }
    quit = true;
    device.join();
    SH_CHECK(view.player().music_sections() != 0);
}
