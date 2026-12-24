// The reverb unit of the console's sound chip: ten presets (room, studio, hall, space, echo ...), run at 22.05 kHz with
// the chip's own resampling filter, so that the game's caves echo as they did.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace sh::audio {

// The ten modes of the sound library: 0 off, 1 room, 2 studio A, 3 studio B, 4 studio C, 5 hall, 6 space, 7 echo,
// 8 delay, 9 pipe.
struct ReverbPreset {
    const char* name;
    std::uint32_t work_bytes;
    std::array<std::uint16_t, 32> regs;
};
inline constexpr int kReverbModes = 10;
const ReverbPreset& reverb_preset(int mode);

class Reverb {
public:
    Reverb();
    void set_mode(int mode);  // clears the echo of the mode before
    int mode() const { return mode_; }
    void set_depth(float left, float right);  // -1..1
    // One frame at 44.1 kHz, 16-bit range in and out.
    void tick(std::int32_t in_left, std::int32_t in_right, std::int32_t& out_left, std::int32_t& out_right);

private:
    std::int16_t read(std::uint32_t reg, std::int32_t extra) const;
    void write(std::uint32_t reg, std::int16_t value);

    int mode_ = 0;
    bool enabled_ = false;
    std::vector<std::int16_t> memory_;
    std::array<std::uint16_t, 32> regs_{};
    std::int16_t depth_left_ = 0, depth_right_ = 0;
    std::uint32_t base_ = 0, current_ = 0;  // halfword addresses
    std::array<std::array<std::int16_t, 128>, 2> down_{};
    std::array<std::array<std::int16_t, 64>, 2> up_{};
    std::uint32_t phase_ = 0;
};

}  // namespace sh::audio
