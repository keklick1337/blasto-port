// The mixer: decoded sounds with the console's envelope, pitch and reverb, streams from files, and streams pushed by
// a movie, in one 44.1 kHz stereo mix.
//
//   auto shot = load_sound(bytes);                         a WAV, loop points from its smpl chunk
//   VoiceId v = mixer.play(shot, {.volume = 0.8f, .pan = -0.3f, .pitch = 1.f, .group = Group::Effects});
//   mixer.set_gains(v, left, right);  mixer.set_pitch(v, 1.2f);  mixer.stop(v);
//   StreamId music = mixer.play_stream(open_wav_stream(source), {.group = Group::Music, .loop = true});
//
// Every call may come from any thread; the output device renders on its own. Nothing the simulation decides may depend
// on what is read back here (playing, position): that follows the device's clock.
#pragma once

#include "audio/envelope.h"
#include "audio/reverb.h"
#include "formats/common/byte_source.h"
#include "formats/common/status.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <thread>
#include <vector>

namespace sh::audio {

inline constexpr int kRate = 44100;
inline constexpr int kMaxVoices = 64;

enum class Group : std::uint8_t { Effects, Music, Speech, Interface, Movie };
inline constexpr int kGroups = 5;

// Samples in memory, mono or stereo (interleaved).
struct Sound {
    std::vector<std::int16_t> pcm;
    int channels = 1;
    int rate = kRate;
    std::optional<std::uint32_t> loop_start;  // frame; plays on from there after the last one (or `loop_end`)
    std::uint32_t loop_end = 0;               // one past the last frame of the loop; 0 = the end
    std::uint32_t frames() const { return static_cast<std::uint32_t>(pcm.size() / static_cast<std::size_t>(channels)); }
};
using SoundPtr = std::shared_ptr<const Sound>;
Result<SoundPtr> load_sound(std::span<const std::uint8_t> wav);

// 0 = none. Never reused, so a stale id is harmless.
struct VoiceId {
    std::uint64_t value = 0;
    explicit operator bool() const { return value != 0; }
    bool operator==(const VoiceId&) const = default;
};
using StreamId = VoiceId;

struct PlayParams {
    float volume = 1.f;
    float pan = 0.f;           // -1 left .. 1 right (constant power)
    float pitch = 1.f;         // times the sound's own rate
    Group group = Group::Effects;
    std::optional<bool> loop;  // unset: as the file says; true without loop points: the whole sound
    int priority = 0;          // a full mixer gives up the lowest, then the quietest
    float reverb = 0.f;        // 0..1 into the reverb unit
    Adsr adsr = Adsr::flat();
    std::uint32_t start_frame = 0;
    std::optional<std::array<float, 2>> gains;  // left and right, instead of volume and pan
};

struct StreamParams {
    float volume = 1.f;
    Group group = Group::Music;
    bool loop = false;
    float fade_in = 0.f;     // seconds
    double start_seconds = 0.0;
};

// Where a stream's samples come from; read on the mixer's reading thread.
class StreamSource {
public:
    virtual ~StreamSource() = default;
    virtual int channels() const = 0;
    virtual int rate() const = 0;
    virtual std::uint64_t frames() const = 0;
    // Up to `count` interleaved frames from `frame` on; fewer at the end, 0 on a read error.
    virtual std::size_t read(std::uint64_t frame, std::int16_t* out, std::size_t count) = 0;
    virtual std::uint64_t loop_start() const { return 0; }
    virtual std::uint64_t loop_end() const { return frames(); }
};
// A PCM16 WAV, read in pieces.
Result<std::unique_ptr<StreamSource>> open_wav_stream(std::unique_ptr<ByteSource> file);
std::unique_ptr<StreamSource> sound_stream(SoundPtr sound);

class Mixer {
public:
    Mixer();
    ~Mixer();
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    // --- Sounds ---
    VoiceId play(SoundPtr sound, const PlayParams& params = {});
    void stop(VoiceId id);                     // the envelope's release, then silence
    void cut(VoiceId id);                      // at once (a few samples of fade)
    void set_volume(VoiceId id, float volume, float pan = 0.f);
    void set_gains(VoiceId id, float left, float right);  // for sounds in space
    void set_pitch(VoiceId id, float pitch);
    void set_rate(VoiceId id, float frames_per_second);  // of the sound's own frames, whatever its rate
    void pause(VoiceId id, bool paused);
    void set_reverb(VoiceId id, float amount);
    bool playing(VoiceId id) const;
    int voices() const;

    // --- Streams from files ---
    StreamId play_stream(std::unique_ptr<StreamSource> source, const StreamParams& params = {});
    void stop_stream(StreamId id, float fade_seconds = 0.05f);
    void fade_stream(StreamId id, float volume, float seconds);
    void set_stream_gains(StreamId id, float left, float right);  // times its volume: a voice in space
    void pause_stream(StreamId id, bool paused);
    bool stream_playing(StreamId id) const;
    double stream_seconds(StreamId id) const;   // position heard so far, loops counted on

    // --- Samples pushed by a producer (movies) ---
    StreamId open_push(int channels, int rate, Group group = Group::Movie, float volume = 1.f);
    void push(StreamId id, std::span<const std::int16_t> interleaved);
    void close_push(StreamId id);               // plays what is left, then ends
    std::uint64_t pushed_frames_played(StreamId id) const;  // of the source's rate: the movie's clock
    std::uint64_t pushed_frames_waiting(StreamId id) const;

    // --- Everything ---
    void set_group_volume(Group group, float volume);
    float group_volume(Group group) const;
    void set_master_volume(float volume);
    void pause_group(Group group, bool paused);  // voices and streams stand still
    bool group_paused(Group group) const;
    void stop_all();                             // cuts every sound and stream
    void set_mono(bool mono);
    bool mono() const;
    // The console's reverb: a mode (Reverb::set_mode) and its depth 0..1; per voice by PlayParams::reverb.
    void set_reverb(int mode, float depth);

    // Calls `step` so many times a second of rendered sound, on the rendering thread: a music sequencer, exact to the
    // frame. It may use every function of the mixer but render() and these two. Once remove_step returns, the step
    // does not run any more.
    int add_step(int per_second, std::function<void()> step);
    void remove_step(int id);

    // --- Output ---
    // Mixes the next frames: interleaved 16-bit stereo at 44.1 kHz. For the device and for offline rendering.
    void render(std::int16_t* out, std::size_t frames);
    std::uint64_t clock() const { return clock_.load(std::memory_order_relaxed); }  // frames mixed since the start
    // A copy of everything rendered (a WAV capture, a level meter); called on the rendering thread.
    void set_tap(std::function<void(std::span<const std::int16_t>)> tap);
    float peak() const { return peak_.load(std::memory_order_relaxed); }  // 0..1 of the last block
    // Lets the reading thread fill every stream before it returns: offline rendering without gaps.
    void prefetch();

private:
    struct Voice;
    struct Stream;
    Voice* find(VoiceId id);
    const Voice* find(VoiceId id) const;
    std::shared_ptr<Stream> find_stream(StreamId id) const;
    void mix_voice(Voice& v, float* left, float* right, float* wet_left, float* wet_right, std::size_t frames);
    void mix_stream(Stream& s, float* left, float* right, std::size_t frames);
    bool fill(Stream& s);
    void reader();

    mutable std::mutex mutex_;
    std::vector<std::unique_ptr<Voice>> voices_;
    std::vector<std::shared_ptr<Stream>> streams_;
    std::uint64_t next_ = 1;
    std::array<float, kGroups> group_volume_{1.f, 1.f, 1.f, 1.f, 1.f};
    std::array<bool, kGroups> group_paused_{};
    float master_ = 1.f, master_now_ = 1.f;
    bool mono_ = false;
    Reverb reverb_;
    float reverb_depth_ = 0.f;
    std::vector<float> left_, right_, wet_left_, wet_right_;
    std::function<void(std::span<const std::int16_t>)> tap_;
    std::mutex step_mutex_;  // held while the step runs; taken before mutex_
    struct Step {
        int id = 0, rate = 0;
        int time = 0;  // since the last call, in 1 / (kRate * rate) seconds
        std::function<void()> call;
    };
    std::vector<Step> steps_;
    int next_step_ = 1;
    std::atomic<std::uint64_t> clock_{0};
    std::atomic<float> peak_{0.f};

    std::condition_variable wake_;
    bool quit_ = false;
    std::thread reader_;
};

}  // namespace sh::audio
