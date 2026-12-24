#include "engine/loop/exit_watch.h"

#include "engine/log/sh_log.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#endif

namespace sh::loop {

namespace {

using std::chrono::milliseconds;

constexpr milliseconds kSlice{100};
constexpr milliseconds kLogTime{2000};

// Atomics without a destructor: the watching thread may still look at them after the static objects are gone.
std::atomic<bool> g_armed{false};
std::atomic<int> g_code{0};
std::atomic<const char*> g_step{"the end"};
std::atomic<unsigned> g_steps{0};
std::atomic<bool> g_held{false};
std::atomic<bool> g_after_main{false};  // the log is being destroyed
std::atomic<bool> g_reported{false};

[[noreturn]] void end_process(int code) {
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(code));  // ExitProcess would wait for the DLLs
#endif
    std::_Exit(code);
}

// The stuck thread may hold the lock of the log or of stderr: whoever writes there is not waited for without a limit.
void report(const char* step, milliseconds limit) {
    const auto write = [step, limit] {
        char text[256];
        std::snprintf(
            text, sizeof text,
            "the program did not end: stuck in \"%s\" for more than %.1f s. It is closed now; settings and saved "
            "games were written before.",
            step, static_cast<double>(limit.count()) / 1000.0);
        if (g_after_main) {
            std::fprintf(stderr, "%s\n", text);
        } else {
            SH_LOG_ERROR(GAME, "%s", text);
            ShLog_Flush();
        }
        g_reported = true;
    };
    try {
        std::thread(write).detach();
    } catch (const std::system_error&) {
        return;
    }
    for (milliseconds waited{0}; !g_reported && waited < kLogTime; waited += kSlice)
        std::this_thread::sleep_for(kSlice);
}

void watch(milliseconds limit) {
    unsigned seen = g_steps;
    milliseconds waited{0};
    // Slices are counted and not the clock: a process that was stopped or a machine that slept did not hang.
    for (;;) {
        std::this_thread::sleep_for(kSlice);
        const unsigned steps = g_steps;
        waited = steps != seen || g_held ? milliseconds{0} : waited + kSlice;
        seen = steps;
        if (waited < limit) continue;
        report(g_step, limit);
        end_process(g_code);
    }
}

}  // namespace

milliseconds default_exit_limit() {
    if (const char* text = std::getenv("SH_EXIT_LIMIT_MS"))
        if (const int ms = std::atoi(text); ms > 0) return milliseconds{ms};
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
    return milliseconds{120'000};  // the search for leaks at the end is one long step
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer) || __has_feature(memory_sanitizer)
    return milliseconds{120'000};
#endif
#endif
    return milliseconds{10'000};
}

void ExitWatch::arm(int exit_code, milliseconds limit) {
    g_code = exit_code;
    if (g_armed.exchange(true)) return;
    std::atexit([] {  // the last one registered is the first to run
        g_after_main = true;
        step("the end of the program");
    });
    try {
        std::thread(watch, limit).detach();
    } catch (const std::system_error&) {
        // No thread left: the program ends without a watch.
    }
}

bool ExitWatch::armed() { return g_armed; }

void ExitWatch::step(const char* name) {
    if (!g_armed) return;
    g_step = name;
    g_held = false;
    ++g_steps;
    const char* hang = std::getenv("SH_HANG_AT_EXIT");
    if (hang == nullptr) return;
    if (std::strncmp(hang, "*:", 2) == 0) std::this_thread::sleep_for(milliseconds{std::atoi(hang + 2)});
    while (std::strcmp(hang, name) == 0) std::this_thread::sleep_for(std::chrono::hours(1));
}

void ExitWatch::hold() { g_held = true; }

}  // namespace sh::loop
