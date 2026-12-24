#include "import/tasks.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>

namespace blasto::import {
namespace {

constexpr auto kProgressInterval = std::chrono::milliseconds(50);

struct Shared {
    std::mutex mutex;
    std::condition_variable changed;
    std::size_t next = 0;
    std::size_t running = 0;
    std::uint64_t done_weight = 0;
    std::string current;
    std::string error;
};

sh::Result<void> run_guarded(const Task& task) {
    try {
        return task.run();
    } catch (const std::exception& e) {  // out of memory, a file system error
        return sh::Result<void>::fail(task.name + ": " + e.what());
    }
}

void work(const std::vector<Task>& tasks, const std::atomic<bool>* cancel, Shared& shared) {
    std::unique_lock lock(shared.mutex);
    while (shared.next < tasks.size() && shared.error.empty()) {
        if (cancel != nullptr && *cancel) {
            shared.error = "cancelled";
            break;
        }
        const Task& task = tasks[shared.next++];
        shared.current = task.name;
        ++shared.running;
        lock.unlock();
        const auto result = run_guarded(task);
        lock.lock();
        --shared.running;
        shared.done_weight += task.weight;
        if (!result && shared.error.empty()) {
            shared.error = result.error();
        }
        shared.changed.notify_one();
    }
}

}  // namespace

sh::Result<void> run_tasks(std::vector<Task> tasks, unsigned threads, const std::atomic<bool>* cancel,
                           const ProgressFn& progress) {
    std::stable_sort(tasks.begin(), tasks.end(), [](const Task& a, const Task& b) { return a.weight > b.weight; });
    std::uint64_t total = 0;
    for (const Task& task : tasks) {
        total += task.weight;
    }
    if (threads == 0) {
        threads = std::max(1u, std::thread::hardware_concurrency());
    }
    threads = std::min<unsigned>(threads, static_cast<unsigned>(std::max<std::size_t>(1, tasks.size())));

    Shared shared;
    std::vector<std::thread> workers;
    for (unsigned i = 0; i < threads; ++i) {
        workers.emplace_back([&] { work(tasks, cancel, shared); });
    }
    {
        std::unique_lock lock(shared.mutex);
        while (shared.running > 0 || (shared.next < tasks.size() && shared.error.empty())) {
            shared.changed.wait_for(lock, kProgressInterval);
            if (progress) {
                const std::string current = shared.current;
                const double fraction =
                    static_cast<double>(shared.done_weight) / static_cast<double>(std::max<std::uint64_t>(1, total));
                lock.unlock();
                progress(current, fraction);
                lock.lock();
            }
        }
    }
    for (std::thread& worker : workers) {
        worker.join();
    }
    return shared.error.empty() ? sh::Result<void>::ok() : sh::Result<void>::fail(shared.error);
}

}  // namespace blasto::import
