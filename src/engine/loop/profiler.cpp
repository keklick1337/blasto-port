#include "engine/loop/profiler.h"

#include "engine/loop/frame_limiter.h"

#include <algorithm>

namespace sh::loop {

void Profiler::begin_frame() {
    const std::uint64_t now = now_ns();
    if (last_frame_ != 0) {
        const std::uint64_t took = now - last_frame_;
        worst_ = std::max(worst_, took);
        ++frames_;
        if (history_.size() >= 240) history_.erase(history_.begin());
        history_.push_back(static_cast<float>(static_cast<double>(took) * 1e-6));
    }
    last_frame_ = now;
    if (period_start_ == 0) period_start_ = now;
    if (now - period_start_ < 500'000'000 || frames_ == 0) return;
    const double span = static_cast<double>(now - period_start_);
    fps_ = frames_ * 1e9 / span;
    frame_ms_ = span * 1e-6 / frames_;
    worst_ms_ = static_cast<double>(worst_) * 1e-6;
    shown_.clear();
    for (Work& w : work_) {
        shown_.push_back({w.name, w.depth, static_cast<double>(w.total_ns) * 1e-6 / frames_, static_cast<double>(w.peak_ns) * 1e-6});
        w.total_ns = w.peak_ns = 0;
    }
    period_start_ = now;
    frames_ = 0;
    worst_ = 0;
}

void Profiler::push(std::string_view name) {
    const int depth = static_cast<int>(stack_.size());
    std::size_t i = 0;
    while (i < work_.size() && (work_[i].name != name || work_[i].depth != depth)) ++i;
    if (i == work_.size()) work_.push_back({std::string(name), depth, 0, 0, 0, 0});
    work_[i].started = now_ns();
    stack_.push_back(i);
}

void Profiler::pop() {
    if (stack_.empty()) return;
    Work& w = work_[stack_.back()];
    stack_.pop_back();
    w.frame_ns += now_ns() - w.started;
}

void Profiler::end_frame() {
    for (Work& w : work_) {
        w.total_ns += w.frame_ns;
        w.peak_ns = std::max(w.peak_ns, w.frame_ns);
        w.frame_ns = 0;
    }
}

}  // namespace sh::loop
