// A program that cannot end is worse than one that ends without tidying up: a thread of a driver or of a library that
// never comes back would leave a process behind that holds the window, the sound device and the log.
//
// Armed once everything of the player's is on disk. A step of the way out that takes longer than the limit is named on
// stderr and in the log, and the process ends at once with the exit code it would have had. Every step has the whole
// limit, so an exit that is slow but moves on is left alone; time in which the process is stopped does not count.
#pragma once

#include <chrono>

namespace sh::loop {

// Ten seconds; longer in a build with a sanitizer; what the environment variable SH_EXIT_LIMIT_MS says, for the tests.
std::chrono::milliseconds default_exit_limit();

class ExitWatch {
public:
    // Starts watching. Calling it again changes the exit code only. Nothing ends the watch but the end of the process:
    // what runs after main() is watched too.
    static void arm(int exit_code, std::chrono::milliseconds limit = default_exit_limit());
    static bool armed();
    // The next step begins; `name` lives for ever (a literal). Without arm() it does nothing.
    //
    // For the tests: the step the environment variable SH_HANG_AT_EXIT names never ends; "*:300" makes every step
    // take 300 ms longer.
    static void step(const char* name);
    // A question to the player is open: he may take his time. The next step() goes on.
    static void hold();
};

}  // namespace sh::loop
