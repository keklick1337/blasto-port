// Turns real time into fixed ticks and the share of the next one, for a simulation of constant rate under a picture of
// any rate. Pure: the caller brings the time.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sh::loop {

class TickClock {
public:
    explicit TickClock(double ticks_per_second, int max_ticks_per_frame = 5)
        : tick_(1.0 / ticks_per_second), max_ticks_(max_ticks_per_frame) {}

    // Adds the time since the last call; returns how many ticks to run now. After a stall (a loading, a breakpoint) at
    // most max_ticks_per_frame are run and the rest is dropped, so the game does not race to catch up.
    int advance(double seconds) {
        if (paused_ || !(seconds > 0.0)) return 0;
        behind_ += seconds * speed_;
        int ticks = static_cast<int>(std::floor(behind_ / tick_ + 1e-9));
        if (ticks > max_ticks_) {
            dropped_ += static_cast<std::uint64_t>(ticks - max_ticks_);
            behind_ = tick_ * max_ticks_ + std::fmod(behind_, tick_);
            ticks = max_ticks_;
        }
        behind_ = std::max(0.0, behind_ - ticks * tick_);
        count_ += static_cast<std::uint64_t>(ticks);
        return ticks;
    }
    // Where the picture is between the last two ticks: 0 = the one before, 1 = the last.
    float alpha() const { return static_cast<float>(std::clamp(behind_ / tick_, 0.0, 1.0)); }

    double tick_seconds() const { return tick_; }
    std::uint64_t count() const { return count_; }
    std::uint64_t dropped() const { return dropped_; }
    void set_paused(bool paused) { paused_ = paused; }
    bool paused() const { return paused_; }
    void set_speed(double factor) { speed_ = std::clamp(factor, 0.05, 20.0); }  // slow motion, fast forward
    double speed() const { return speed_; }
    void reset() { behind_ = 0.0; }  // after a loading screen

private:
    double tick_;
    int max_ticks_;
    double behind_ = 0.0;
    double speed_ = 1.0;
    std::uint64_t count_ = 0, dropped_ = 0;
    bool paused_ = false;
};

}  // namespace sh::loop
