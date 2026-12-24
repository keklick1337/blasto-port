// Where the mix goes: the system's playback device through SDL, or nowhere (headless runs, no sound card), where the
// caller's clock pulls it so that everything goes on as if it were heard. A capture writes what was rendered to a WAV.
#pragma once

#include "audio/mixer.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

struct SDL_AudioStream;

namespace sh::audio {

class Output {
public:
    explicit Output(Mixer& mixer) : mixer_(mixer) {}
    ~Output() { close(); }
    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;

    // Opens the default device. False (logged) when there is none: the output is then silent and advance() runs the mix.
    bool open_device(int latency_ms = 40);
    // No device on purpose: tests and scripted runs. Every advance() renders exactly that much.
    void open_silent();
    void close();
    bool has_device() const { return stream_ != nullptr; }
    const std::string& device_name() const { return name_; }

    // Once per frame with the time that passed; does nothing while a device plays.
    void advance(double seconds);

    // Everything rendered from now on, into a WAV; the header is completed by stop_capture() or close().
    bool start_capture(const std::filesystem::path& file);
    void stop_capture();

private:
    static void on_need(void* self, SDL_AudioStream* stream, int needed, int total);
    Mixer& mixer_;
    SDL_AudioStream* stream_ = nullptr;
    bool subsystem_ = false;
    std::string name_;
    double owed_ = 0.0;
    std::vector<std::int16_t> buffer_, silent_;
    std::ofstream capture_;
    std::uint32_t captured_ = 0;
};

}  // namespace sh::audio
