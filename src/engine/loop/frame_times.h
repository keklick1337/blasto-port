// How evenly the pictures come: the time from one to the next since the last report.
#pragma once

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace sh::loop {

class FrameTimes {
public:
    void add(double seconds) {
        constexpr std::size_t kMost = 1 << 20;
        if (ms_.size() < kMost) ms_.push_back(static_cast<float>(seconds * 1000.0));
    }

    // Begins anew.
    std::string report() {
        std::vector<float> ms;
        ms.swap(ms_);
        if (ms.empty()) return "no pictures yet";
        double sum = 0.0;
        for (const float t : ms) sum += t;
        std::sort(ms.begin(), ms.end());
        const auto at = [&](double share) { return ms[static_cast<std::size_t>(share * static_cast<double>(ms.size() - 1))]; };
        const auto over = [&](float limit) { return static_cast<long>(ms.end() - std::upper_bound(ms.begin(), ms.end(), limit)); };
        char text[200];
        std::snprintf(text, sizeof text, "%zu pictures in %.1f s: %.1f a second; ms: half %.1f, 95%% %.1f, 99%% %.1f, worst %.1f; over 20 ms %ld, over 34 ms %ld",
                      ms.size(), sum / 1000.0, 1000.0 * static_cast<double>(ms.size()) / sum, static_cast<double>(at(0.5)),
                      static_cast<double>(at(0.95)), static_cast<double>(at(0.99)), static_cast<double>(ms.back()), over(20.f), over(34.f));
        return text;
    }

private:
    std::vector<float> ms_;
};

}  // namespace sh::loop
