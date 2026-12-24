// How far a picture moves on. With vsync pictures appear in steps of the display's period, but the time between two of
// them as the program measures it is early or late by the scheduler's whim: motion drawn by the measured time shakes
// although no picture was late. This gives whole periods while the measured times are near them, and pays back slowly
// what the two clocks differ by. Pure: the caller brings the times.
#pragma once

#include <algorithm>
#include <cmath>

namespace sh::loop {

class FramePacer {
public:
    // Of the display while vsync holds the program to it; 0 = there is no rhythm to keep.
    void set_period(double seconds) {
        if (std::abs(seconds - period_) < 1e-9) return;
        period_ = seconds;
        behind_ = 0.0;
    }
    double step(double measured) {
        if (period_ <= 0.0) return measured;
        const double periods = std::max(1.0, std::round((measured + behind_) / period_));
        const double off = measured + behind_ - periods * period_;
        // Something else sets the pace: a display with a rate of its own, a cap, a stall.
        if (periods > 4.0 || std::abs(off) > kNear * period_) {
            const double all = std::max(measured + behind_, 0.0);
            behind_ = 0.0;
            return all;
        }
        const double back = off * kPayBack;
        behind_ = off - back;
        return periods * period_ + back;
    }

private:
    static constexpr double kNear = 0.4, kPayBack = 0.05;
    double period_ = 0.0;
    double behind_ = 0.0;  // measured time not yet given
};

}  // namespace sh::loop
