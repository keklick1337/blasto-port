#pragma once

#include "formats/common/status.h"
#include "import/import.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace blasto::import {

struct Task {
    std::string name;                       // shown as progress
    std::uint64_t weight = 1;               // share of the progress bar
    std::function<sh::Result<void>()> run;  // on any thread
};

// Runs the tasks on `threads` threads, the heaviest first, and calls `progress` on this thread. Returns the first
// failure; tasks that have not begun by then are dropped.
sh::Result<void> run_tasks(std::vector<Task> tasks, unsigned threads, const std::atomic<bool>* cancel,
                           const ProgressFn& progress);

}  // namespace blasto::import
