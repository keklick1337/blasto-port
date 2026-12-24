// The import: its worker, and with BLASTO_DISC (a .cue, .bin or .zip of the game) the whole of it.

#include "framework/sh_test.h"

#include "import/import.h"
#include "import/tasks.h"

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace {

namespace fs = std::filesystem;
namespace bi = blasto::import;

// A directory that is empty now and gone afterwards.
class WorkDirectory {
public:
    explicit WorkDirectory(const char* name) : path_(fs::path(BL_BINARY_DIR) / name) {
        fs::remove_all(path_);
        fs::create_directories(path_);
    }
    ~WorkDirectory() {
        std::error_code ignored;
        fs::remove_all(path_, ignored);
    }
    const fs::path& path() const { return path_; }

private:
    fs::path path_;
};

fs::path disc_image() {
    const char* env = std::getenv("BLASTO_DISC");
    if (env == nullptr) {
        SH_SKIP("BLASTO_DISC is not set");
    }
    return env;
}

std::vector<bi::Task> counting_tasks(std::atomic<int>& runs, int count) {
    std::vector<bi::Task> tasks;
    for (int i = 0; i < count; ++i) {
        tasks.push_back({"task", 1, [&runs] {
                             ++runs;
                             return sh::Result<void>::ok();
                         }});
    }
    return tasks;
}

SH_TEST(import_tasks_run_once) {
    std::atomic<int> runs = 0;
    double last = -1;
    bool forward = true;
    const auto done = bi::run_tasks(counting_tasks(runs, 500), 8, nullptr, [&](std::string_view, double fraction) {
        forward = forward && fraction >= last && fraction <= 1;
        last = fraction;
    });
    SH_CHECK(done);
    SH_CHECK(runs == 500);
    SH_CHECK(forward);
    SH_CHECK(bi::run_tasks({}, 0, nullptr, nullptr));
}

SH_TEST(import_tasks_stop_at_a_failure) {
    std::atomic<int> runs = 0;
    auto tasks = counting_tasks(runs, 3);
    tasks.push_back({"bad", 100, []() -> sh::Result<void> { throw std::runtime_error("no memory"); }});
    const auto done = bi::run_tasks(std::move(tasks), 1, nullptr, nullptr);
    SH_CHECK(!done && done.error() == "bad: no memory");
    SH_CHECK(runs == 0);  // the heaviest task runs first
    const std::atomic<bool> cancel = true;
    SH_CHECK(!bi::run_tasks(counting_tasks(runs, 3), 1, &cancel, nullptr));
    SH_CHECK(runs == 0);
}

SH_TEST(import_refuses_what_is_no_disc) {
    const WorkDirectory work("import_refuses");
    std::ofstream(work.path() / "fake.bin") << "not a disc";
    std::string reason;
    SH_CHECK(!bi::is_game_disc(work.path() / "fake.bin", &reason) && !reason.empty());
    SH_CHECK(!bi::find_game_disc({work.path(), work.path() / "missing"}));
    SH_CHECK(!bi::installed_version(work.path()));
    // Other people's files are not replaced.
    const auto report =
        bi::import_disc({.image = work.path() / "fake.bin", .output = work.path()}, nullptr);
    SH_CHECK(!report && fs::exists(work.path() / "fake.bin"));
}

SH_TEST(import_whole_disc) {
    const fs::path image = disc_image();
    const WorkDirectory work("import_whole");
    const fs::path output = work.path() / "convert";
    bi::Request request{.image = image, .output = output};
    const auto report = bi::import_disc(request, nullptr);
    SH_CHECK(report);
    if (!report) {
        return;
    }
    SH_CHECK(report.value().skipped.size() == 6);  // the models of older versions
    SH_CHECK(bi::installed_version(output) == bi::kImportVersion);
    for (const char* file :
         {"levels/SPORT1.glb", "levels/SPORT1.json", "levels.json", "models/COP.glb", "demos/KEY1_1.json",
          "textures/LEVEL1/BLF/SPORT1/pix_tele.png", "textures/LEVEL1/BOF/COP/00.png", "textures/index.json",
          "sounds/AMFX/001.wav", "sounds/AMFX.json", "music/SPORT1.json", "speech/MAINDIAG/341.wav",
          "speech/CANNED.json", "movies/BLASTINT.STR", "tables/songs.json"}) {
        SH_CHECK(fs::exists(output / file));
    }
    SH_CHECK(!fs::exists(work.path() / "convert.partial") && !fs::exists(output / "raw"));

    // A failed import leaves the old data.
    std::ofstream(output / "old.txt") << "old";
    const std::atomic<bool> stop{true};
    request.cancel = &stop;
    SH_CHECK(!bi::import_disc(request, nullptr));
    SH_CHECK(fs::exists(output / "old.txt") && !fs::exists(work.path() / "convert.partial"));
    // The next good one replaces it as a whole.
    request.cancel = nullptr;
    request.keep_raw = true;
    SH_CHECK(bi::import_disc(request, nullptr));
    SH_CHECK(fs::exists(output / "raw/LEVEL1/BLF/SPORT1.BLF"));
    SH_CHECK(!fs::exists(output / "old.txt") && !fs::exists(output / "scripts") && !fs::exists(work.path() / "convert.old"));
}

}  // namespace
