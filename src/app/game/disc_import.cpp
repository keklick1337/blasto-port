#include "app/game/disc_import.h"

#include <cstdio>
#include <fstream>

namespace blasto::app {

namespace fs = std::filesystem;

bool data_installed(const fs::path& gamedata) {
    return import::installed_version(gamedata / "convert") == import::kImportVersion;
}

bool writable(const fs::path& directory) {
    // An application bundle of macOS is signed and replaced as a whole: nothing is kept in it, though it may be
    // allowed.
    if (directory.generic_string().find(".app/Contents/") != std::string::npos) return false;
    const fs::path probe = directory / ".write_test";
    std::ofstream out(probe);
    const bool ok = static_cast<bool>(out);
    out.close();
    std::error_code ec;
    fs::remove(probe, ec);
    return ok;
}

fs::path data_directory(const fs::path& program_dir, const fs::path& user_dir) {
    const fs::path here = program_dir / "gamedata";
    std::error_code ec;
    return fs::exists(here / "convert", ec) || writable(program_dir) ? here : user_dir / "gamedata";
}

std::optional<fs::path> find_image(const fs::path& given, const fs::path& last,
                                   const std::vector<fs::path>& directories) {
    std::error_code ec;
    if (!given.empty()) return fs::is_directory(given, ec) ? import::find_game_disc({given}) : std::optional(given);
    if (!last.empty() && import::is_game_disc(last)) return last;
    return import::find_game_disc(directories);
}

import::Request import_request(const fs::path& image, const fs::path& gamedata) {
    import::Request request;
    request.image = image;
    request.output = gamedata / "convert";
    return request;
}

int import_from_command_line(const fs::path& image, const fs::path& program_dir, const fs::path& user_dir) {
    const auto found = find_image(image, {}, {program_dir, program_dir / "data", fs::current_path()});
    std::string why;
    if (!found) {
        std::fputs("No disc image of Blasto (USA) found: give one with --image\n", stderr);
        return 1;
    }
    if (!import::is_game_disc(*found, &why)) {
        std::fprintf(stderr, "%s\n", why.c_str());
        return 1;
    }
    int shown = -1;
    const auto report = import::import_disc(
        import_request(*found, data_directory(program_dir, user_dir)), [&](std::string_view stage, double done) {
            const int percent = static_cast<int>(done * 100.0);
            if (percent == shown) return;
            shown = percent;
            std::printf("%3d%%  %.*s\n", percent, static_cast<int>(stage.size()), stage.data());
            std::fflush(stdout);
        });
    if (!report) {
        std::fprintf(stderr, "%s\n", report.error().c_str());
        return 1;
    }
    std::printf("%llu files, %.1f MB\n", static_cast<unsigned long long>(report.value().files),
                static_cast<double>(report.value().bytes) / 1e6);
    return 0;
}

}  // namespace blasto::app
