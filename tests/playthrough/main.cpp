// bl_playthrough SCRIPT.lua [arguments]: plays by a script; the exit code tells if every step was right. The data is
// that of an import (tests/framework/disc_data.h).
#include "framework/disc_data.h"
#include "pilot.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace {

namespace fs = std::filesystem;

// The tests are skipped without the player's data, as those of tests/level.
constexpr int kSkipped = 77;

blasto::DataSource files_of(const fs::path& converted) {
    const auto place = [converted](const std::string& path) {
        return blasto::test::data_file(converted, path);
    };
    blasto::DataSource source;
    source.read = [place](const std::string& path) -> std::optional<std::string> {
        std::ifstream file(place(path), std::ios::binary);
        if (!file || fs::is_directory(place(path))) return std::nullopt;
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    source.list = [place](const std::string& path) {
        std::vector<std::string> names;
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(place(path), error))
            names.push_back(entry.path().filename().string());
        std::sort(names.begin(), names.end());
        return names;
    };
    return source;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "bl_playthrough SCRIPT.lua [arguments]\n");
        return 2;
    }
    const fs::path data = blasto::test::imported_data(BL_WORK_DIR);
    if (data.empty()) {
        std::printf("skipped: no imported data (BLASTO_DATA)\n");
        return kSkipped;
    }
    const fs::path beside = fs::path(BL_PLAY_SCRIPTS) / argv[1];
    const std::string script = fs::exists(argv[1]) ? argv[1] : beside.string();
    playthrough::Pilot pilot(files_of(data));
    pilot.set_directory(BL_PLAY_SCRIPTS);
    const std::string error = pilot.run(script, std::vector<std::string>(argv + 2, argv + argc));
    if (!error.empty()) std::fprintf(stderr, "%s\n", error.c_str());
    return error.empty() ? 0 : 1;
}
