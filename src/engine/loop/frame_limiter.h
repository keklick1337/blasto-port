// Holds the frame rate at a cap without vsync: sleeps most of the wait and spins the rest.
#pragma once

#include <cstdint>

namespace sh::loop {

std::uint64_t now_ns();  // monotonic

class FrameLimiter {
public:
    void set_cap(int frames_per_second) { cap_ = frames_per_second; }  // 0 = none
    int cap() const { return cap_; }
    void wait();  // until the next frame is due

private:
    int cap_ = 0;
    std::uint64_t next_ = 0;
};

}  // namespace sh::loop
