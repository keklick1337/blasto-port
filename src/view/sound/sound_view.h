// What the player of this machine hears of a World.
#pragma once

#include "view/sound/sound_player.h"
#include "view/view_part.h"

#include <array>
#include <map>
#include <memory>
#include <vector>

namespace blasto {
class SoundSystem;
struct Event;
struct SoundState;
}  // namespace blasto

namespace blasto::view {

// Sounds that start and are forgotten come from the events of a tick. All others, the music and the speech follow the
// state of SoundSystem, so they go on as they should when a stored state was loaded.
class SoundView final : public ViewPart {
public:
    SoundView(sh::audio::Mixer& mixer, ReadFile read) : player_(mixer, std::move(read)) {}

    void reset() override;  // silence
    void after_tick(const World& world) override;

    // The player who sits here. The simulation places the sounds for the player who is nearest to them.
    void set_listener(int slot) { listener_ = slot; }

    const SoundPlayer& player() const { return player_; }

private:
    struct Tracked {
        SoundVoices voices;
        u32 serial = 0;
        s32 note = 0, fine = 0;
        Stereo at;
        bool paused = false;
        bool seen = false;
    };

    void load_banks(const SoundSystem& sounds);
    void play_events(const World& world, const SoundSystem& sounds);
    void start_shot(const World& world, const SoundSystem& sounds, const Event& event);
    void follow_tracked(const World& world, const SoundSystem& sounds);
    void follow_music(const SoundSystem& sounds);
    void follow_speech(const SoundSystem& sounds);
    std::shared_ptr<const SoundBank> bank_in(const SoundSystem& sounds, int slot);
    // Volume and direction for the listener.
    struct Heard {
        s32 volume = 0, pan = 0;
    };
    Heard heard(const World& world, const SoundSystem& sounds, Heard there, s32 full_volume, const Vec3i& pos) const;

    SoundPlayer player_;
    int listener_ = 0;
    bool fresh_ = true;  // nothing of this world was heard yet

    std::array<std::shared_ptr<const SoundBank>, 16> banks_{};
    std::vector<SoundVoices> shots_;
    std::map<u32, Tracked> tracked_;  // by slot << 16 | number
    std::vector<u32> begun_;          // tracked sounds that started in this world's first tick
    u32 music_serial_ = 0;
    s32 music_track_ = -1;
    std::shared_ptr<const MusicTrack> music_;
    std::array<u32, 8> variable_serials_{};
    u32 speech_serial_ = 0;
    s32 speech_ticks_ = -1;
};

}  // namespace blasto::view
