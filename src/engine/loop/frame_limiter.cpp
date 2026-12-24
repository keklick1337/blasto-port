#include "engine/loop/frame_limiter.h"

#include <chrono>
#include <thread>

namespace sh::loop {

std::uint64_t now_ns() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

void FrameLimiter::wait() {
    if (cap_ <= 0) {
        next_ = 0;
        return;
    }
    const std::uint64_t step = 1'000'000'000ull / static_cast<std::uint64_t>(cap_);
    std::uint64_t now = now_ns();
    if (next_ == 0 || now > next_ + step) next_ = now;  // late by more than a frame: start counting anew
    // Schedulers wake a sleeper up to a millisecond late.
    constexpr std::uint64_t kSpin = 1'500'000;
    if (next_ > now + kSpin) std::this_thread::sleep_for(std::chrono::nanoseconds(next_ - now - kSpin));
    while ((now = now_ns()) < next_) std::this_thread::yield();
    next_ += step;
}

}  // namespace sh::loop
