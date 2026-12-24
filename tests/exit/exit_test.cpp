#include "sh_test.h"

#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iterator>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;

struct Run {
    int code = -1;
    double seconds = 0.0;
    std::string output, log;
};

// The program with its test picture, which needs nothing of the disc.
Run run(const std::string& name, const std::string& environment, const std::string& options) {
    const fs::path dir = fs::temp_directory_path() / ("blasto-exit-" + std::to_string(getpid()) + "-" + name);
    fs::create_directories(dir);
    const std::string command = "SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ASAN_OPTIONS=detect_leaks=0 " +
                                environment + " timeout -s KILL 100 '" + BL_PROGRAM + "' --user-dir '" + dir.string() +
                                "' --log-file '" + (dir / "log").string() + "' " + options + " >'" +
                                (dir / "output").string() + "' 2>&1";
    const auto from = std::chrono::steady_clock::now();
    const int status = std::system(command.c_str());
    Run out;
    out.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
    out.code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    const auto read = [](const fs::path& file) {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    };
    out.output = read(dir / "output");
    out.log = read(dir / "log");
    std::error_code ec;
    fs::remove_all(dir, ec);
    return out;
}

const std::string kPicture = "--test-scene --frames 5";
bool has_graphics() {
    static const bool found = run("plain", "", kPicture).code == 0;
    return found;
}

}  // namespace

SH_TEST(exit_is_left_alone_when_it_works) {
    if (!has_graphics()) SH_SKIP("no graphics device here");
    // Slower than the limit as a whole, not in any one step.
    const Run slow = run("slow", "SH_EXIT_LIMIT_MS=1500 SH_HANG_AT_EXIT='*:400'", kPicture);
    SH_CHECK(slow.code == 0 && slow.seconds > 2.0);
    SH_CHECK(slow.output.find("did not end") == std::string::npos);
}

SH_TEST(exit_that_hangs_is_cut_off_in_every_step) {
    if (!has_graphics()) SH_SKIP("no graphics device here");
    const std::vector<std::string> steps = {
        "last picture", "game", "sound", "controllers", "renderer", "graphics device", "SDL", "the end of the program"};
    std::vector<std::future<Run>> runs;
    for (std::size_t i = 0; i < steps.size(); ++i)
        runs.push_back(std::async(std::launch::async, [&steps, i] {
            return run("step" + std::to_string(i), "SH_EXIT_LIMIT_MS=1000 SH_HANG_AT_EXIT='" + steps[i] + "'",
                       kPicture);
        }));
    for (std::size_t i = 0; i < steps.size(); ++i) {
        const Run r = runs[i].get();
        SH_CHECK(r.code == 0 && r.seconds >= 1.0);
        SH_CHECK(r.output.find("stuck in \"" + steps[i] + "\"") != std::string::npos);
        // The log is gone by the time main() has returned.
        if (i + 1 < steps.size()) SH_CHECK(r.log.find("stuck in \"" + steps[i] + "\"") != std::string::npos);
    }
}

SH_TEST(exit_code_of_a_failure_is_kept_when_the_exit_hangs) {
    if (!has_graphics()) SH_SKIP("no graphics device here");
    const std::string bad = "--input /nowhere/at/all";
    SH_CHECK(run("bad", "", bad).code == 1);
    const Run r = run("badhang", "SH_EXIT_LIMIT_MS=1000 SH_HANG_AT_EXIT=SDL", bad);
    SH_CHECK(r.code == 1 && r.output.find("stuck in \"SDL\"") != std::string::npos);
}
