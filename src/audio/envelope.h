// The volume envelope of a voice as the console's sound chip runs it (psx-spx "SPU Volume and ADSR Generator"): attack,
// decay to the sustain level, sustain, release, from the two 16-bit register values a bank's tone carries.
#pragma once

#include <cstdint>
#include <span>

namespace sh::audio {

// The 4-point interpolation table of the chip: what makes its samples sound soft.
std::span<const std::int16_t, 512> gauss_table();

struct Adsr {
    std::uint16_t adsr1 = 0x000F, adsr2 = 0x0000;
    // Full level at once, held until released, gone at once.
    static constexpr Adsr flat() { return {0x000F, 0x1FC0}; }
    bool operator==(const Adsr&) const = default;
};

// Stepped once per output frame at 44.1 kHz.
class Envelope {
public:
    enum class Phase : std::uint8_t { Off, Attack, Decay, Sustain, Release };

    void start(const Adsr& adsr);
    void release();
    void stop();
    void set(const Adsr& adsr);  // takes effect in the current phase
    void tick();

    std::int16_t level() const { return level_; }  // 0..0x7FFF
    Phase phase() const { return phase_; }
    bool active() const { return phase_ != Phase::Off; }

private:
    void reset(std::uint8_t rate, std::uint8_t rate_mask, bool decreasing, bool exponential);
    void step();
    void enter();

    Adsr adsr_;
    Phase phase_ = Phase::Off;
    std::int16_t level_ = 0, target_ = 0;
    std::uint32_t counter_ = 0, increment_ = 0;
    std::int32_t step_ = 0;
    std::uint8_t rate_ = 0;
    bool decreasing_ = false, exponential_ = false;
};

}  // namespace sh::audio
