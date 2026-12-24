#include "audio/output.h"

#include "engine/log/sh_log.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace sh::audio {

namespace {

void put32(std::array<char, 44>& h, std::size_t at, std::uint32_t v) {
    for (std::size_t i = 0; i < 4; ++i) h[at + i] = static_cast<char>(v >> (8 * i) & 255);
}

std::array<char, 44> wav_header(std::uint32_t frames) {
    std::array<char, 44> h{'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0};
    put32(h, 4, 36 + frames * 4);
    put32(h, 24, kRate);
    put32(h, 28, kRate * 4);
    h[32] = 4;
    h[34] = 16;
    h[36] = 'd', h[37] = 'a', h[38] = 't', h[39] = 'a';
    put32(h, 40, frames * 4);
    return h;
}

}  // namespace

bool Output::open_device(int latency_ms) {
    close();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SH_WARN("[AUDIO] no sound: %s", SDL_GetError());
        return false;
    }
    subsystem_ = true;
    int period = 256;
    while (period < kRate * std::clamp(latency_ms, 5, 200) / 1000 / 2) period *= 2;
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, std::to_string(period).c_str());
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, kRate};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &Output::on_need, this);
    if (!stream_) {
        SH_WARN("[AUDIO] no sound: %s", SDL_GetError());
        close();
        return false;
    }
    const char* name = SDL_GetAudioDeviceName(SDL_GetAudioStreamDevice(stream_));
    name_ = name ? name : "default";
    SH_LOG("[AUDIO] %s, %d frames per period (driver %s)", name_.c_str(), period, SDL_GetCurrentAudioDriver());
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void Output::open_silent() {
    close();
    name_ = "silent";
}

void Output::close() {
    if (stream_) SDL_DestroyAudioStream(stream_);  // waits for a running callback
    stream_ = nullptr;
    if (subsystem_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    subsystem_ = false;
    stop_capture();
}

void SDLCALL Output::on_need(void* self, SDL_AudioStream* stream, int needed, int /*total*/) {
    if (needed <= 0) return;
    Output& out = *static_cast<Output*>(self);
    const std::size_t frames = (static_cast<std::size_t>(needed) + 3) / 4;
    out.buffer_.resize(frames * 2);
    out.mixer_.render(out.buffer_.data(), frames);
    SDL_PutAudioStreamData(stream, out.buffer_.data(), static_cast<int>(frames * 4));
}

void Output::advance(double seconds) {
    if (stream_ || !(seconds > 0.0)) return;
    owed_ += std::min(seconds, 1.0) * kRate;
    const auto frames = static_cast<std::size_t>(owed_);
    owed_ -= static_cast<double>(frames);
    if (frames == 0) return;
    mixer_.prefetch();
    silent_.resize(frames * 2);
    mixer_.render(silent_.data(), frames);
}

bool Output::start_capture(const std::filesystem::path& file) {
    stop_capture();
    capture_.open(file, std::ios::binary | std::ios::trunc);
    if (!capture_) {
        SH_WARN("[AUDIO] cannot write %s", file.string().c_str());
        return false;
    }
    captured_ = 0;
    capture_.write(wav_header(0).data(), 44);
    mixer_.set_tap([this](std::span<const std::int16_t> samples) {
        capture_.write(reinterpret_cast<const char*>(samples.data()), static_cast<std::streamsize>(samples.size_bytes()));
        captured_ += static_cast<std::uint32_t>(samples.size() / 2);
    });
    return true;
}

void Output::stop_capture() {
    if (!capture_.is_open()) return;
    mixer_.set_tap({});  // the lock inside waits for a running render
    capture_.seekp(0);
    capture_.write(wav_header(captured_).data(), 44);
    capture_.close();
    SH_LOG("[AUDIO] capture of %.1f s written", static_cast<double>(captured_) / kRate);
}

}  // namespace sh::audio
