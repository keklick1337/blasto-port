// The mixer rendered offline: levels, pitch, pan, envelope, streams, pushed samples, groups.
#include "framework/sh_test.h"

#include "audio/mixer.h"
#include "formats/audio/wav.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>

using namespace sh::audio;

namespace {

SoundPtr sine(double hz, int rate, double seconds, int amplitude = 10000) {
    Sound s;
    s.rate = rate;
    s.pcm.resize(static_cast<std::size_t>(rate * seconds));
    for (std::size_t i = 0; i < s.pcm.size(); ++i)
        s.pcm[i] = static_cast<std::int16_t>(amplitude * std::sin(6.283185307 * hz * static_cast<double>(i) / rate));
    return std::make_shared<const Sound>(std::move(s));
}

struct Levels {
    double left = 0, right = 0;
    int crossings = 0;  // of the left channel, upwards: the frequency times the seconds
};
Levels render(Mixer& m, std::size_t frames) {
    std::vector<std::int16_t> out(frames * 2);
    for (std::size_t at = 0; at < frames; at += 512) m.render(&out[at * 2], std::min<std::size_t>(512, frames - at));
    Levels l;
    for (std::size_t i = 0; i < frames; ++i) {
        l.left += static_cast<double>(out[i * 2]) * out[i * 2];
        l.right += static_cast<double>(out[i * 2 + 1]) * out[i * 2 + 1];
        if (i && out[i * 2 - 2] < 0 && out[i * 2] >= 0) ++l.crossings;
    }
    l.left = std::sqrt(l.left / static_cast<double>(frames));
    l.right = std::sqrt(l.right / static_cast<double>(frames));
    return l;
}

}  // namespace

SH_TEST(mixer_plays_at_the_right_pitch_and_ends) {
    Mixer m;
    const VoiceId v = m.play(sine(441.0, 22050, 1.0));
    SH_CHECK(std::abs(render(m, 22050).crossings - 220) <= 2);
    SH_CHECK(m.playing(v));
    render(m, 23000);
    SH_CHECK(!m.playing(v) && m.voices() == 0);
    m.play(sine(441.0, 22050, 1.0), {.pitch = 2.f});
    SH_CHECK(std::abs(render(m, 11025).crossings - 220) <= 2);
}

SH_TEST(mixer_pan_volume_groups_and_pause) {
    Mixer m;
    m.play(sine(441.0, 44100, 4.0), {.pan = -1.f});
    Levels l = render(m, 4410);
    SH_CHECK(l.left > 1000 && l.right < 10);
    m.set_group_volume(Group::Effects, 0.f);
    render(m, 4410);  // the change is a short ramp
    SH_CHECK(render(m, 4410).left < 5);
    m.set_group_volume(Group::Effects, 1.f);
    render(m, 4410);
    SH_CHECK(render(m, 4410).left > 1000);
    m.pause_group(Group::Effects, true);
    render(m, 4410);
    SH_CHECK(render(m, 4410).left < 5 && m.voices() == 1);
    m.pause_group(Group::Effects, false);
    render(m, 4410);
    SH_CHECK(render(m, 4410).left > 1000);
    m.stop_all();
    render(m, 4410);
    SH_CHECK(m.voices() == 0);
}

SH_TEST(mixer_loops_and_releases) {
    Mixer m;
    const VoiceId v = m.play(sine(441.0, 44100, 0.1), {.loop = true});
    render(m, 44100);
    SH_CHECK(m.playing(v));
    SH_CHECK(render(m, 4410).left > 1000);
    m.stop(v);
    render(m, 44100);
    SH_CHECK(!m.playing(v));
}

SH_TEST(envelope_attack_rises_and_release_falls) {
    Envelope e;
    e.start({0x3F0F, 0x1FCD});  // a slow attack, then hold
    e.tick();
    const int early = e.level();
    for (int i = 0; i < 20000; ++i) e.tick();
    SH_CHECK(e.level() > early && e.active());
    e.release();
    for (int i = 0; i < 2'000'000 && e.active(); ++i) e.tick();
    SH_CHECK(!e.active() && e.level() == 0);
}

SH_TEST(mixer_streams_loop_and_fade) {
    Mixer m;
    const StreamId s = m.play_stream(sound_stream(sine(441.0, 44100, 0.5)), {.loop = true});
    for (int i = 0; i < 20; ++i) {
        m.prefetch();
        SH_CHECK(render(m, 4410).left > 1000);
    }
    SH_CHECK(m.stream_playing(s) && std::fabs(m.stream_seconds(s) - 2.0) < 0.05);
    m.stop_stream(s, 0.05f);
    m.prefetch();
    render(m, 8820);
    SH_CHECK(!m.stream_playing(s));
}

SH_TEST(mixer_pushed_samples_are_a_clock) {
    Mixer m;
    const StreamId s = m.open_push(1, 22050);
    const auto tone = sine(441.0, 22050, 0.5);
    m.push(s, tone->pcm);
    SH_CHECK(render(m, 11025).left > 1000);
    SH_CHECK(std::llabs(static_cast<long long>(m.pushed_frames_played(s)) - 5512) < 20);
    m.close_push(s);
    render(m, 22050);
    SH_CHECK(!m.stream_playing(s));
}

SH_TEST(sounds_come_from_wav_with_their_loop) {
    sh::formats::audio::Wav w;
    w.sample_rate = 11025;
    w.samples.assign(1000, 5000);
    w.sampler = sh::formats::audio::WavSampler{60, sh::formats::audio::WavLoop{100, 899}};
    const auto bytes = sh::formats::audio::write_wav(w);
    SH_CHECK(static_cast<bool>(bytes));
    const auto s = load_sound(bytes.value());
    SH_CHECK(static_cast<bool>(s));
    SH_CHECK(s.value()->rate == 11025 && s.value()->frames() == 1000);
    SH_CHECK(s.value()->loop_start == 100u && s.value()->loop_end == 900u);
}

SH_TEST(mixer_steps_a_sequencer_by_rendered_time) {
    Mixer m;
    const auto tone = sine(441.0, 44100, 1.0);
    std::vector<std::uint64_t> at;
    std::uint64_t rendered = 0;
    const int step = m.add_step(120, [&] {
        at.push_back(rendered);
        if (at.size() == 60) m.play(tone);  // may call the mixer
    });
    for (int i = 0; i < 100; ++i) {
        render(m, 441);
        rendered += 441;
    }
    SH_CHECK(at.size() == 119 || at.size() == 120);
    SH_CHECK(m.playing({1}));
    m.remove_step(step);
    render(m, 44100);
    SH_CHECK(at.size() <= 120);
}

SH_TEST(mixer_stream_with_an_empty_loop_ends) {
    struct Damaged final : StreamSource {
        int channels() const override { return 1; }
        int rate() const override { return 44100; }
        std::uint64_t frames() const override { return 1000; }
        std::size_t read(std::uint64_t, std::int16_t* out, std::size_t count) override {
            std::fill_n(out, count, std::int16_t{1});
            return count;
        }
        std::uint64_t loop_start() const override { return 1000; }
    };
    Mixer m;
    const StreamId s = m.play_stream(std::make_unique<Damaged>(), {.loop = true});
    std::vector<std::int16_t> out(4000);
    m.prefetch();  // did not return
    m.render(out.data(), 2000);
    m.render(out.data(), 2000);
    SH_CHECK(!m.stream_playing(s));
}

SH_TEST(mixer_streams_lean_to_a_side) {
    Mixer m;
    const StreamId s = m.play_stream(sound_stream(sine(441.0, 44100, 1.0)));
    m.set_stream_gains(s, 1.f, 0.25f);
    m.prefetch();
    const auto level = render(m, 11025);
    SH_CHECK(level.left > 3 * level.right && level.right > 0);
}
