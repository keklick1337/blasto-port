#include "audio/mixer.h"

#include "formats/audio/wav.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace sh::audio {

namespace {

// Gains move to a new value over this many frames, so that a change makes no click.
constexpr std::size_t kBlock = 64;
// A stream keeps this much decoded ahead; the reader tops it up when half is gone.
constexpr std::size_t kStreamFrames = kRate;
constexpr std::size_t kReadFrames = 4096;
constexpr float kHalfPi = 1.57079633f;

void pan_gains(float volume, float pan, float& left, float& right) {
    const float a = (std::clamp(pan, -1.f, 1.f) + 1.f) * 0.5f * kHalfPi;
    // Constant power, with the middle at full volume in both.
    constexpr float kMiddle = 1.41421356f;
    left = volume * std::min(1.f, std::cos(a) * kMiddle);
    right = volume * std::min(1.f, std::sin(a) * kMiddle);
}

std::uint32_t u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | static_cast<std::uint32_t>(p[1]) << 8 | static_cast<std::uint32_t>(p[2]) << 16 |
           static_cast<std::uint32_t>(p[3]) << 24;
}

class WavStream final : public StreamSource {
public:
    std::unique_ptr<ByteSource> file;
    std::uint64_t data = 0, count = 0, from = 0, to = 0;
    int channel_count = 1, sample_rate = kRate;
    int channels() const override { return channel_count; }
    int rate() const override { return sample_rate; }
    std::uint64_t frames() const override { return count; }
    std::uint64_t loop_start() const override { return from; }
    std::uint64_t loop_end() const override { return to; }
    std::size_t read(std::uint64_t frame, std::int16_t* out, std::size_t n) override {
        if (frame >= count) return 0;
        n = static_cast<std::size_t>(std::min<std::uint64_t>(n, count - frame));
        const std::size_t bytes = static_cast<std::size_t>(channel_count) * 2;
        return file->read_at(data + frame * bytes, out, n * bytes) ? n : 0;
    }
};

class SoundStream final : public StreamSource {
public:
    explicit SoundStream(SoundPtr s) : sound(std::move(s)) {}
    SoundPtr sound;
    int channels() const override { return sound->channels; }
    int rate() const override { return sound->rate; }
    std::uint64_t frames() const override { return sound->frames(); }
    std::uint64_t loop_start() const override { return sound->loop_start.value_or(0); }
    std::uint64_t loop_end() const override { return sound->loop_end ? sound->loop_end : sound->frames(); }
    std::size_t read(std::uint64_t frame, std::int16_t* out, std::size_t n) override {
        if (frame >= frames()) return 0;
        n = static_cast<std::size_t>(std::min<std::uint64_t>(n, frames() - frame));
        const auto ch = static_cast<std::size_t>(sound->channels);
        std::copy_n(sound->pcm.data() + frame * ch, n * ch, out);
        return n;
    }
};

}  // namespace

Result<SoundPtr> load_sound(std::span<const std::uint8_t> bytes) {
    auto wav = formats::audio::read_wav(bytes);
    if (!wav) return Result<SoundPtr>::fail(wav.error());
    if (wav.value().frames() == 0) return Result<SoundPtr>::fail("the WAV has no samples");
    auto s = std::make_shared<Sound>();
    s->channels = wav.value().channels;
    s->rate = static_cast<int>(wav.value().sample_rate);
    s->pcm = std::move(wav.value().samples);
    if (wav.value().sampler && wav.value().sampler->loop) {
        const auto& loop = *wav.value().sampler->loop;
        if (loop.start < s->frames() && loop.end >= loop.start) {
            s->loop_start = loop.start;
            s->loop_end = std::min(loop.end + 1, s->frames());
        }
    }
    return Result<SoundPtr>::ok(std::move(s));
}

Result<std::unique_ptr<StreamSource>> open_wav_stream(std::unique_ptr<ByteSource> file) {
    using R = Result<std::unique_ptr<StreamSource>>;
    if (!file) return R::fail("no such file");
    std::uint8_t head[12];
    if (!file->read_at(0, head, sizeof head) || std::memcmp(head, "RIFF", 4) != 0 || std::memcmp(head + 8, "WAVE", 4) != 0)
        return R::fail("not a WAV file");
    auto s = std::make_unique<WavStream>();
    bool format = false;
    std::uint64_t loop_from = 0, loop_to = 0;
    for (std::uint64_t at = 12; at + 8 <= file->size();) {
        std::uint8_t chunk[8];
        if (!file->read_at(at, chunk, 8)) break;
        const std::uint64_t size = u32(chunk + 4), body = at + 8;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            std::uint8_t f[16];
            if (!file->read_at(body, f, 16)) return R::fail("a damaged WAV");
            if ((f[0] != 1 && !(f[0] == 0xFE && f[1] == 0xFF)) || f[14] != 16 || (f[2] != 1 && f[2] != 2))
                return R::fail("only 16-bit PCM, mono or stereo");
            s->channel_count = f[2];
            s->sample_rate = static_cast<int>(u32(f + 4));
            format = true;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            s->data = body;
            s->count = std::min(size, file->size() - body) / (static_cast<std::uint64_t>(s->channel_count) * 2);
        } else if (std::memcmp(chunk, "smpl", 4) == 0 && size >= 60) {
            std::uint8_t p[60];
            if (file->read_at(body, p, 60) && u32(p + 28) > 0) {
                loop_from = u32(p + 44);
                loop_to = std::uint64_t{u32(p + 48)} + 1;
            }
        }
        at = body + size + (size & 1);
    }
    if (!format || s->count == 0 || s->sample_rate < 1000 || s->sample_rate > 192000) return R::fail("a WAV without sound");
    s->from = loop_to > loop_from && loop_to <= s->count ? loop_from : 0;
    s->to = loop_to > loop_from && loop_to <= s->count ? loop_to : s->count;
    s->file = std::move(file);
    return R::ok(std::move(s));
}

std::unique_ptr<StreamSource> sound_stream(SoundPtr sound) { return std::make_unique<SoundStream>(std::move(sound)); }

struct Mixer::Voice {
    std::uint64_t id = 0;
    SoundPtr sound;
    Group group = Group::Effects;
    int priority = 0;
    Envelope envelope;
    float left = 0.f, right = 0.f;      // wanted
    float now_left = 0.f, now_right = 0.f;
    float reverb = 0.f;
    std::uint32_t step = 0x1000;        // 12-bit fraction, as the chip's pitch counter
    std::uint32_t fraction = 0;
    std::uint32_t position = 0;
    bool loop = false, ended = false, fresh = true, cutting = false, paused = false;
    std::uint32_t loop_start = 0, loop_end = 0;
    std::array<std::array<std::int16_t, 4>, 2> history{};

    void set_pitch(float pitch) {
        const double s = static_cast<double>(pitch) * sound->rate / kRate * 4096.0;
        step = static_cast<std::uint32_t>(std::clamp(s, 1.0, 16.0 * 4096.0));
    }
    void advance() {
        if (loop && position >= loop_end) position = loop_start;
        const auto channels = static_cast<std::size_t>(sound->channels);
        const bool past = position >= sound->frames();
        if (past) ended = true;
        for (std::size_t c = 0; c < channels; ++c) {
            auto& h = history[c];
            h = {h[1], h[2], h[3], past ? std::int16_t{0} : sound->pcm[position * channels + c]};
        }
        ++position;
    }
    float interpolate(std::size_t c) const {
        static const auto gauss = gauss_table();
        const std::uint32_t i = fraction >> 4 & 0xFF;
        const auto& h = history[c];
        const std::int32_t v = gauss[0x0FF - i] * h[0] + gauss[0x1FF - i] * h[1] + gauss[0x100 + i] * h[2] + gauss[i] * h[3];
        return static_cast<float>(v) * (1.f / 32768.f);
    }
};

struct Mixer::Stream {
    std::uint64_t id = 0;
    std::unique_ptr<StreamSource> source;  // null: pushed
    std::mutex reading;                    // held while the source is read
    Group group = Group::Music;
    int channels = 2, rate = kRate;
    bool loop = false, paused = false, closing = false, finished = false, exhausted = false, stop_at_zero = false;
    float volume = 1.f, target = 1.f, slope = 0.f;  // slope per output frame
    float left = 1.f, right = 1.f, now_left = 1.f, now_right = 1.f;
    // Interleaved stereo frames waiting to be played.
    std::vector<std::int16_t> queue;
    std::size_t head = 0;                  // frames of the queue already played
    std::uint64_t read_frame = 0;          // next of the source
    std::uint64_t start_frame = 0;
    std::uint64_t played = 0;              // frames of the source's rate consumed
    double fraction = 0.0;

    std::size_t waiting() const { return queue.size() / 2 - head; }
    void append(const std::int16_t* in, std::size_t frames) {
        if (head > kStreamFrames) {
            queue.erase(queue.begin(), queue.begin() + static_cast<std::ptrdiff_t>(head * 2));
            head = 0;
        }
        for (std::size_t i = 0; i < frames; ++i) {
            queue.push_back(in[i * static_cast<std::size_t>(channels)]);
            queue.push_back(in[i * static_cast<std::size_t>(channels) + (channels > 1 ? 1 : 0)]);
        }
    }
    void fade(float to, float seconds) {
        target = to;
        slope = seconds > 0.f ? (to - volume) / (seconds * kRate) : 0.f;
        if (slope == 0.f) volume = to;
    }
};

Mixer::Mixer() : reader_([this] { reader(); }) {}

Mixer::~Mixer() {
    {
        const std::lock_guard lock(mutex_);
        quit_ = true;
    }
    wake_.notify_all();
    reader_.join();
}

Mixer::Voice* Mixer::find(VoiceId id) {
    for (auto& v : voices_)
        if (v->id == id.value) return v.get();
    return nullptr;
}
const Mixer::Voice* Mixer::find(VoiceId id) const { return const_cast<Mixer*>(this)->find(id); }

std::shared_ptr<Mixer::Stream> Mixer::find_stream(StreamId id) const {
    for (const auto& s : streams_)
        if (s->id == id.value) return s;
    return nullptr;
}

VoiceId Mixer::play(SoundPtr sound, const PlayParams& p) {
    if (!sound || sound->pcm.empty() || sound->channels < 1 || sound->channels > 2) return {};
    auto v = std::make_unique<Voice>();
    v->sound = std::move(sound);
    v->group = p.group;
    v->priority = p.priority;
    v->reverb = std::clamp(p.reverb, 0.f, 1.f);
    if (p.gains) v->left = (*p.gains)[0], v->right = (*p.gains)[1];
    else pan_gains(p.volume, p.pan, v->left, v->right);
    v->set_pitch(p.pitch);
    v->loop = p.loop.value_or(v->sound->loop_start.has_value());
    v->loop_start = v->sound->loop_start.value_or(0);
    v->loop_end = v->sound->loop_end ? v->sound->loop_end : v->sound->frames();
    v->position = std::min(p.start_frame, v->sound->frames() - 1);
    v->envelope.start(p.adsr);
    v->advance();
    const std::lock_guard lock(mutex_);
    if (voices_.size() >= static_cast<std::size_t>(kMaxVoices)) {
        const auto weight = [](const Voice& a) {
            return std::pair(a.priority, (a.left + a.right) * static_cast<float>(a.envelope.level()));
        };
        const auto worst = std::min_element(voices_.begin(), voices_.end(), [&](const auto& a, const auto& b) { return weight(*a) < weight(*b); });
        if ((*worst)->priority > p.priority) return {};
        voices_.erase(worst);
    }
    v->id = next_++;
    const VoiceId id{v->id};
    voices_.push_back(std::move(v));
    return id;
}

void Mixer::stop(VoiceId id) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) v->envelope.release();
}
void Mixer::cut(VoiceId id) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) {
        v->left = v->right = 0.f;
        v->cutting = true;
    }
}
void Mixer::set_volume(VoiceId id, float volume, float pan) {
    float l = 0.f, r = 0.f;
    pan_gains(volume, pan, l, r);
    set_gains(id, l, r);
}
void Mixer::set_gains(VoiceId id, float left, float right) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id); v && !v->cutting) {
        v->left = left;
        v->right = right;
    }
}
void Mixer::set_pitch(VoiceId id, float pitch) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) v->set_pitch(pitch);
}
void Mixer::set_rate(VoiceId id, float rate) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) v->set_pitch(rate / static_cast<float>(v->sound->rate));
}
void Mixer::pause(VoiceId id, bool paused) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) v->paused = paused;
}
void Mixer::set_reverb(VoiceId id, float amount) {
    const std::lock_guard lock(mutex_);
    if (Voice* v = find(id)) v->reverb = std::clamp(amount, 0.f, 1.f);
}
bool Mixer::playing(VoiceId id) const {
    const std::lock_guard lock(mutex_);
    return find(id) != nullptr;
}
int Mixer::voices() const {
    const std::lock_guard lock(mutex_);
    return static_cast<int>(voices_.size());
}

StreamId Mixer::play_stream(std::unique_ptr<StreamSource> source, const StreamParams& p) {
    if (!source || source->frames() == 0 || source->channels() < 1 || source->channels() > 2) return {};
    auto s = std::make_shared<Stream>();
    s->channels = source->channels();
    s->rate = source->rate();
    s->group = p.group;
    s->loop = p.loop;
    s->volume = p.fade_in > 0.f ? 0.f : p.volume;
    s->fade(p.volume, p.fade_in);
    s->start_frame = s->read_frame =
        std::min(static_cast<std::uint64_t>(std::max(0.0, p.start_seconds) * s->rate), source->frames() - 1);
    s->source = std::move(source);
    StreamId id;
    {
        const std::lock_guard lock(mutex_);
        s->id = next_++;
        id.value = s->id;
        streams_.push_back(s);
    }
    wake_.notify_all();
    return id;
}

void Mixer::stop_stream(StreamId id, float seconds) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id)) {
        s->fade(0.f, std::max(seconds, 0.005f));
        s->stop_at_zero = true;
    }
}
void Mixer::fade_stream(StreamId id, float volume, float seconds) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id); s && !s->stop_at_zero) s->fade(volume, seconds);
}
void Mixer::set_stream_gains(StreamId id, float left, float right) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id)) {
        s->left = left;
        s->right = right;
        if (s->played == 0 && s->fraction == 0.0) s->now_left = left, s->now_right = right;
    }
}
void Mixer::pause_stream(StreamId id, bool paused) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id)) s->paused = paused;
}
bool Mixer::stream_playing(StreamId id) const {
    const std::lock_guard lock(mutex_);
    const auto s = find_stream(id);
    return s && !s->finished;
}
double Mixer::stream_seconds(StreamId id) const {
    const std::lock_guard lock(mutex_);
    const auto s = find_stream(id);
    return s ? static_cast<double>(s->start_frame + s->played) / s->rate : 0.0;
}

StreamId Mixer::open_push(int channels, int rate, Group group, float volume) {
    if (channels < 1 || channels > 2 || rate < 1000 || rate > 192000) return {};
    auto s = std::make_shared<Stream>();
    s->channels = channels;
    s->rate = rate;
    s->group = group;
    s->volume = s->target = volume;
    const std::lock_guard lock(mutex_);
    s->id = next_++;
    streams_.push_back(s);
    return {s->id};
}
void Mixer::push(StreamId id, std::span<const std::int16_t> samples) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id); s && !s->source) s->append(samples.data(), samples.size() / static_cast<std::size_t>(s->channels));
}
void Mixer::close_push(StreamId id) {
    const std::lock_guard lock(mutex_);
    if (const auto s = find_stream(id)) s->closing = true;
}
std::uint64_t Mixer::pushed_frames_played(StreamId id) const {
    const std::lock_guard lock(mutex_);
    const auto s = find_stream(id);
    return s ? s->played : 0;
}
std::uint64_t Mixer::pushed_frames_waiting(StreamId id) const {
    const std::lock_guard lock(mutex_);
    const auto s = find_stream(id);
    return s ? s->waiting() : 0;
}

void Mixer::set_group_volume(Group g, float v) {
    const std::lock_guard lock(mutex_);
    group_volume_[static_cast<std::size_t>(g)] = std::clamp(v, 0.f, 2.f);
}
float Mixer::group_volume(Group g) const {
    const std::lock_guard lock(mutex_);
    return group_volume_[static_cast<std::size_t>(g)];
}
void Mixer::set_master_volume(float v) {
    const std::lock_guard lock(mutex_);
    master_ = std::clamp(v, 0.f, 2.f);
}
void Mixer::pause_group(Group g, bool paused) {
    const std::lock_guard lock(mutex_);
    group_paused_[static_cast<std::size_t>(g)] = paused;
}
bool Mixer::group_paused(Group g) const {
    const std::lock_guard lock(mutex_);
    return group_paused_[static_cast<std::size_t>(g)];
}
void Mixer::stop_all() {
    const std::lock_guard lock(mutex_);
    voices_.clear();
    streams_.clear();
}
void Mixer::set_mono(bool mono) {
    const std::lock_guard lock(mutex_);
    mono_ = mono;
}
void Mixer::set_reverb(int mode, float depth) {
    const std::lock_guard lock(mutex_);
    if (mode != reverb_.mode()) reverb_.set_mode(mode);
    reverb_depth_ = std::clamp(depth, 0.f, 1.f);
    reverb_.set_depth(reverb_depth_, reverb_depth_);
}
bool Mixer::mono() const {
    const std::lock_guard lock(mutex_);
    return mono_;
}
int Mixer::add_step(int per_second, std::function<void()> step) {
    const std::lock_guard lock(step_mutex_);
    steps_.push_back({next_step_, std::clamp(per_second, 1, kRate), 0, std::move(step)});
    return next_step_++;
}
void Mixer::remove_step(int id) {
    const std::lock_guard lock(step_mutex_);
    std::erase_if(steps_, [&](const Step& s) { return s.id == id; });
}
void Mixer::set_tap(std::function<void(std::span<const std::int16_t>)> tap) {
    const std::lock_guard lock(mutex_);
    tap_ = std::move(tap);
}

void Mixer::mix_voice(Voice& v, float* left, float* right, float* wet_left, float* wet_right, std::size_t frames) {
    const float group = group_volume_[static_cast<std::size_t>(v.group)];
    if (v.fresh) {  // starts at its volume; the envelope's attack does the rest
        v.now_left = v.left * group;
        v.now_right = v.right * group;
        v.fresh = false;
    }
    const float dl = (v.left * group - v.now_left) / static_cast<float>(frames);
    const float dr = (v.right * group - v.now_right) / static_cast<float>(frames);
    const bool stereo = v.sound->channels > 1;
    for (std::size_t i = 0; i < frames; ++i) {
        const float level = static_cast<float>(v.envelope.level()) * (1.f / 32767.f);
        const float a = v.interpolate(0) * level;
        const float b = stereo ? v.interpolate(1) * level : a;
        v.now_left += dl;
        v.now_right += dr;
        const float l = a * v.now_left, r = b * v.now_right;
        left[i] += l;
        right[i] += r;
        wet_left[i] += l * v.reverb;
        wet_right[i] += r * v.reverb;
        v.envelope.tick();
        v.fraction += v.step;
        while (v.fraction >= 0x1000) {
            v.fraction -= 0x1000;
            v.advance();
        }
        if (v.ended && v.history[0][3] == 0 && v.history[0][2] == 0 && v.history[0][1] == 0) v.envelope.stop();
        if (!v.envelope.active()) break;
    }
    if (v.cutting) v.envelope.stop();
}

void Mixer::mix_stream(Stream& s, float* left, float* right, std::size_t frames) {
    const float group = group_volume_[static_cast<std::size_t>(s.group)];
    const double step = static_cast<double>(s.rate) / kRate;
    const float dl = (s.left - s.now_left) / static_cast<float>(frames);
    const float dr = (s.right - s.now_right) / static_cast<float>(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        // Linear interpolation needs the next frame too; the last one of a finished stream stands alone.
        const std::size_t have = s.waiting();
        const bool last = s.source ? s.exhausted : s.closing;
        if (have < 2 && !(last && have == 1)) {
            if (last && have == 0) s.finished = true;
            break;  // nothing there: silence, and the position waits
        }
        const std::int16_t* p = &s.queue[s.head * 2];
        const std::int16_t* q = have > 1 ? p + 2 : p;
        const auto f = static_cast<float>(s.fraction);
        const float gain = s.volume * group;
        s.now_left += dl;
        s.now_right += dr;
        left[i] += (static_cast<float>(p[0]) + (static_cast<float>(q[0]) - static_cast<float>(p[0])) * f) * gain * s.now_left;
        right[i] += (static_cast<float>(p[1]) + (static_cast<float>(q[1]) - static_cast<float>(p[1])) * f) * gain * s.now_right;
        if (s.slope != 0.f) {
            s.volume += s.slope;
            if ((s.slope > 0.f) == (s.volume >= s.target)) {
                s.volume = s.target;
                s.slope = 0.f;
            }
        }
        if (s.stop_at_zero && s.slope == 0.f) {
            s.finished = true;
            return;
        }
        s.fraction += step;
        while (s.fraction >= 1.0 && s.waiting() > 0) {
            s.fraction -= 1.0;
            ++s.head;
            ++s.played;
        }
    }
}

void Mixer::render(std::int16_t* out, std::size_t frames) {
    bool hungry = false;
    float peak = 0.f;
    {
        const std::lock_guard step_lock(step_mutex_);
        std::unique_lock lock(mutex_);
        for (std::size_t done = 0; done < frames;) {
            std::size_t n = std::min(kBlock, frames - done);
            for (Step& s : steps_) {
                if (s.time < kRate) continue;
                s.time -= kRate;
                lock.unlock();
                s.call();
                lock.lock();
            }
            for (const Step& s : steps_) n = std::min(n, static_cast<std::size_t>((kRate - s.time + s.rate - 1) / s.rate));
            for (Step& s : steps_) s.time += static_cast<int>(n) * s.rate;
            for (auto* b : {&left_, &right_, &wet_left_, &wet_right_}) b->assign(n, 0.f);
            for (auto& v : voices_)
                if (!v->paused && !group_paused_[static_cast<std::size_t>(v->group)])
                    mix_voice(*v, left_.data(), right_.data(), wet_left_.data(), wet_right_.data(), n);
            std::erase_if(voices_, [](const auto& v) { return !v->envelope.active(); });
            for (auto& s : streams_)
                if (!s->paused && !group_paused_[static_cast<std::size_t>(s->group)]) mix_stream(*s, left_.data(), right_.data(), n);
            std::erase_if(streams_, [](const auto& s) { return s->finished; });

            if (reverb_.mode() != 0) {
                for (std::size_t i = 0; i < n; ++i) {
                    std::int32_t wl = 0, wr = 0;
                    reverb_.tick(static_cast<std::int32_t>(wet_left_[i]), static_cast<std::int32_t>(wet_right_[i]), wl, wr);
                    left_[i] += static_cast<float>(wl);
                    right_[i] += static_cast<float>(wr);
                }
            }
            const float slope = (master_ - master_now_) / static_cast<float>(n);
            for (std::size_t i = 0; i < n; ++i) {
                master_now_ += slope;
                float l = left_[i] * master_now_, r = right_[i] * master_now_;
                if (mono_) l = r = (l + r) * 0.5f;
                l = std::clamp(l, -32768.f, 32767.f);
                r = std::clamp(r, -32768.f, 32767.f);
                peak = std::max({peak, std::fabs(l), std::fabs(r)});
                out[(done + i) * 2] = static_cast<std::int16_t>(std::lrint(l));
                out[(done + i) * 2 + 1] = static_cast<std::int16_t>(std::lrint(r));
            }
            done += n;
        }
        for (const auto& s : streams_) hungry = hungry || (s->source && !s->exhausted && s->waiting() < kStreamFrames / 2);
        if (tap_) tap_({out, frames * 2});
    }
    peak_.store(peak / 32768.f, std::memory_order_relaxed);
    clock_.fetch_add(frames, std::memory_order_relaxed);
    if (hungry) wake_.notify_one();
}

// One piece of the stream from its source. True when there is more to read right now.
bool Mixer::fill(Stream& s) {
    const std::lock_guard reading(s.reading);
    std::uint64_t at = 0;
    bool loop = false;
    {
        const std::lock_guard lock(mutex_);
        if (s.exhausted || s.finished || s.waiting() >= kStreamFrames) return false;
        at = s.read_frame;
        loop = s.loop;
    }
    const std::uint64_t end = loop ? s.source->loop_end() : s.source->frames();
    std::vector<std::int16_t> piece(kReadFrames * static_cast<std::size_t>(s.channels));
    const std::size_t want = static_cast<std::size_t>(std::min<std::uint64_t>(kReadFrames, end > at ? end - at : 0));
    const std::size_t got = want ? s.source->read(at, piece.data(), want) : 0;
    const std::lock_guard lock(mutex_);
    if (got > 0) s.append(piece.data(), got);
    s.read_frame = at + got;
    const bool empty_loop = loop && s.source->loop_start() >= end;  // of a damaged file: it would be read for ever
    if (got < want || (got == 0 && !loop) || (empty_loop && s.read_frame >= end))
        s.exhausted = true;
    else if (s.read_frame >= end) {
        if (loop) s.read_frame = s.source->loop_start();
        else s.exhausted = true;
    }
    return !s.exhausted && s.waiting() < kStreamFrames;
}

void Mixer::prefetch() {
    std::vector<std::shared_ptr<Stream>> all;
    {
        const std::lock_guard lock(mutex_);
        all = streams_;
    }
    for (const auto& s : all)
        if (s->source)
            while (fill(*s)) {
            }
}

void Mixer::reader() {
    for (;;) {
        std::vector<std::shared_ptr<Stream>> all;
        {
            std::unique_lock lock(mutex_);
            wake_.wait_for(lock, std::chrono::milliseconds(100));
            if (quit_) return;
            for (const auto& s : streams_)
                if (s->source && !s->exhausted && s->waiting() < kStreamFrames) all.push_back(s);
        }
        for (const auto& s : all)
            while (fill(*s)) {
            }
    }
}

}  // namespace sh::audio
