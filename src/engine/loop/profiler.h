// Times of the parts of a frame, for the frame counter and the profiler panel. Scopes nest; the figures are means over
// the last half second.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sh::loop {

class Profiler {
public:
    void begin_frame();
    void push(std::string_view name);
    void pop();
    void end_frame();

    struct Section {
        std::string name;
        int depth = 0;
        double ms = 0.0;    // mean of a frame
        double peak = 0.0;  // worst frame of the period
    };
    const std::vector<Section>& sections() const { return shown_; }
    double fps() const { return fps_; }
    double frame_ms() const { return frame_ms_; }
    double worst_ms() const { return worst_ms_; }
    // The last frames' times in milliseconds, oldest first, for a graph.
    const std::vector<float>& history() const { return history_; }

private:
    struct Work {
        std::string name;
        int depth = 0;
        std::uint64_t started = 0, frame_ns = 0, total_ns = 0, peak_ns = 0;
    };
    std::vector<Work> work_;
    std::vector<std::size_t> stack_;
    std::vector<Section> shown_;
    std::vector<float> history_;
    std::uint64_t period_start_ = 0, last_frame_ = 0, worst_ = 0;
    int frames_ = 0;
    double fps_ = 0.0, frame_ms_ = 0.0, worst_ms_ = 0.0;
};

class ProfileScope {
public:
    ProfileScope(Profiler& p, std::string_view name) : profiler_(p) { p.push(name); }
    ~ProfileScope() { profiler_.pop(); }
    ProfileScope(const ProfileScope&) = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;

private:
    Profiler& profiler_;
};

}  // namespace sh::loop
